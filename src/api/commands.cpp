#include "commands.h"

#include <Arduino.h>

#include "api/api_client.h"
#include "network/network_manager.h"
#include "ota/ota_manager.h"
#include "utils/logger.h"
#include "utils/runtime_config.h"

namespace {

unsigned long rebootAt = 0;

void scheduleReboot() {
    rebootAt = millis() + 1500;
    if (rebootAt == 0) rebootAt = 1;
}

void ack(const char* id, const char* status, const char* detail = nullptr, int progress = 0) {
    ApiClient::getInstance().ack(id, status, progress, detail);
}

void otaProgress(int percent, void* ctx) {
    ack(static_cast<const char*>(ctx), "in_progress", nullptr, percent);
}

void runStatus(const char* id) {
    ApiClient::getInstance().requestStatus();
    ack(id, "completed");
}

void runConfig(const char* id, JsonObject params) {
    if (params.isNull() || params.size() == 0) {
        ack(id, "failed", "params must be a non-empty object of numbers");
        return;
    }
    RuntimeConfig::getInstance().setParametersFromJson(params);
    ApiClient::getInstance().requestStatus();  // report the new parameters
    ack(id, "completed");
}

void runGeohash(const char* id, JsonObject params) {
    const char* geohash = params["geohash"] | "";
    size_t len = strlen(geohash);
    if (len == 0 || len > 12) {
        ack(id, "failed", "params.geohash must be 1-12 characters");
        return;
    }
    RuntimeConfig::getInstance().setGeohash(geohash);
    LOG_I("geohash set to %s", geohash);
    ack(id, "completed");
}

void runRestart(const char* id) {
    ack(id, "completed", "rebooting");
    scheduleReboot();
}

void runOta(const char* id, JsonObject params) {
    const char* url = params["url"] | "";
    const char* sigUrl = params["signature_url"] | "";
    const char* version = params["version"] | "";
    if (!*url || !*sigUrl) {
        ack(id, "failed", "params.url and params.signature_url are required");
        return;
    }
    LOG_I("OTA to %s from %s", *version ? version : "?", url);
    ack(id, "in_progress", "downloading", 0);

    // Free the API's TLS session first: two at once is tight on heap.
    ApiClient::getInstance().releaseConnection();
    String error;
    // id lives in the response document, which outlives this call.
    bool ok = OTAManager::getInstance().install(url, sigUrl, error, otaProgress,
                                                const_cast<char*>(id));
    if (!ok) {
        LOG_E("OTA failed: %s", error.c_str());
        ack(id, "failed", error.c_str());
        return;
    }
    ack(id, "completed", "verified; rebooting into new image", 100);
    scheduleReboot();
}

// {"reset": true} | {"forget": "ssid"}
// | {"ssid", "password", "save_only"?} | {"ssid", "eap_username", "eap_password", "eap_identity"?, "save_only"?}
void runWifi(const char* id, JsonObject params) {
    RuntimeConfig& rc = RuntimeConfig::getInstance();
    const char* forget = params["forget"] | "";
    if (*forget) {
        if (!rc.forgetWifi(forget)) {
            ack(id, "failed", (String(forget) + " is not saved").c_str());
            return;
        }
        LOG_I("forgot Wi-Fi network %s", forget);
        String detail = String("forgot ") + forget;
        if (WiFi.SSID() == forget) detail += "; still connected to it until the next reconnection";
        ack(id, "completed", detail.c_str());
        ApiClient::getInstance().requestStatus();  // report the new list
        return;
    }

    bool reset = params["reset"] | false;
    bool saveOnly = params["save_only"] | false;
    WifiCreds creds;
    if (!reset) {
        creds.ssid = params["ssid"] | "";
        creds.password = params["password"] | "";
        creds.eapUser = params["eap_username"] | "";
        creds.eapPassword = params["eap_password"] | "";
        creds.eapIdentity = params["eap_identity"] | "";
        if (creds.ssid.length() == 0 || creds.ssid.length() > 32) {
            ack(id, "failed", "params.ssid must be 1-32 characters");
            return;
        }
        if (creds.isEnterprise() && creds.eapPassword.length() == 0) {
            ack(id, "failed", "params.eap_password is required with eap_username");
            return;
        }
    }

    if (saveOnly && !reset) {
        // For a network out of range now (the next place the board goes):
        // stored without trying it, it is tried at the next (re)connection.
        rc.rememberWifi(creds);
        LOG_I("saved Wi-Fi network %s without joining it", creds.ssid.c_str());
        ack(id, "completed", (String("saved ") + creds.ssid + " (not tried)").c_str());
        ApiClient::getInstance().requestStatus();
        return;
    }

    // Tell the server before dropping the link; the outcome is acked once
    // the board is back online, on the new network or on the previous one.
    ack(id, "in_progress", reset ? "forgetting saved networks, back to the .env one" : "joining new network", 0);
    ApiClient::getInstance().releaseConnection();

    String error;
    bool ok = NetworkManager::getInstance().switchNetwork(reset ? nullptr : &creds, error);
    if (ok) {
        String detail = String("connected to ") + WiFi.SSID() + " (" + WiFi.RSSI() + " dBm)";
        ack(id, "completed", detail.c_str(), 100);
        ApiClient::getInstance().requestStatus();
    } else {
        ack(id, "failed", error.c_str());
    }
}

void runRollback(const char* id) {
    String error;
    if (!OTAManager::getInstance().rollback(error)) {
        ack(id, "failed", error.c_str());
        return;
    }
    ack(id, "completed", "rebooting into previous image");
    scheduleReboot();
}

}  // namespace

void Commands::execute(JsonObject command) {
    const char* id = command["id"] | "";
    const char* type = command["type"] | "";
    JsonObject params = command["params"].as<JsonObject>();
    if (!*id || !*type) {
        LOG_W("command without id or type ignored");
        return;
    }
    LOG_I("command %s: %s", id, type);

    RuntimeConfig& rc = RuntimeConfig::getInstance();
    if (rc.getLastCommandId() == id) {
        ack(id, "completed", "already executed");
        return;
    }
    // Record before running: a restart must not run again if its ack is lost.
    rc.setLastCommandId(id);

    if (strcmp(type, "status") == 0)        runStatus(id);
    else if (strcmp(type, "config") == 0)   runConfig(id, params);
    else if (strcmp(type, "geohash") == 0)  runGeohash(id, params);
    else if (strcmp(type, "restart") == 0)  runRestart(id);
    else if (strcmp(type, "ota") == 0)      runOta(id, params);
    else if (strcmp(type, "rollback") == 0) runRollback(id);
    else if (strcmp(type, "wifi") == 0)     runWifi(id, params);
    else ack(id, "failed", "unknown command type");
}

void Commands::loop() {
    if (rebootAt != 0 && (long)(millis() - rebootAt) >= 0) {
        LOG_I("rebooting");
        delay(100);
        ESP.restart();
    }
}
