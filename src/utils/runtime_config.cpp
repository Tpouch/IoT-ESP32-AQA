#include "runtime_config.h"
#include "secrets.h"
#include "network/network_manager.h"
#include <Preferences.h>

const char* RuntimeConfig::NVS_DEVICE = "device";
const char* RuntimeConfig::NVS_PARAMS = "params";
const char* RuntimeConfig::KEY_GEOHASH = "geohash";
const char* RuntimeConfig::KEY_BOOT_COUNT = "boot_count";
const char* RuntimeConfig::KEY_PARAMS_JSON = "p";
const char* RuntimeConfig::KEY_LAST_COMMAND = "last_cmd";
const char* RuntimeConfig::NVS_WIFI = "wifi";
const char* RuntimeConfig::NVS_STORED = "prov";

void RuntimeConfig::begin() {
    incrementBootCount();
}

String RuntimeConfig::getGeohash() const {
    Preferences prefs;
    if (!prefs.begin(NVS_DEVICE, true)) return String(GEOHASH_DEFAULT);
    String g;
    if (prefs.isKey(KEY_GEOHASH)) g = prefs.getString(KEY_GEOHASH, "");
    prefs.end();
    if (g.length() > 0) return g;
    return String(GEOHASH_DEFAULT);
}

void RuntimeConfig::setGeohash(const char* geohash) {
    if (!geohash) return;
    Preferences prefs;
    if (!prefs.begin(NVS_DEVICE, false)) return;
    prefs.putString(KEY_GEOHASH, geohash);
    prefs.end();
}

String RuntimeConfig::getLastCommandId() const {
    Preferences prefs;
    if (!prefs.begin(NVS_DEVICE, true)) return String();
    String id = prefs.isKey(KEY_LAST_COMMAND) ? prefs.getString(KEY_LAST_COMMAND, "") : String();
    prefs.end();
    return id;
}

void RuntimeConfig::setLastCommandId(const char* id) {
    if (!id) return;
    Preferences prefs;
    if (!prefs.begin(NVS_DEVICE, false)) return;
    prefs.putString(KEY_LAST_COMMAND, id);
    prefs.end();
}

// NVS layout of namespace "wifi": "n" = count, then per slot i the keys
// s<i> (ssid), p<i> (password), u<i> / e<i> / d<i> (EAP user, password,
// identity). Firmware 2.1-2.3 kept a single network under ssid/pass/eap_*:
// it is read as a one-entry list and rewritten in the new layout on the
// next change.
int RuntimeConfig::getWifiNetworks(WifiCreds* out, int max) const {
    Preferences prefs;
    if (!prefs.begin(NVS_WIFI, true)) return 0;
    int count = 0;
    if (prefs.isKey("n")) {
        int n = prefs.getUChar("n", 0);
        char key[6];
        for (int i = 0; i < n && count < max; i++) {
            snprintf(key, sizeof(key), "s%d", i);
            WifiCreds c;
            c.ssid = prefs.getString(key, "");
            if (c.ssid.length() == 0) continue;
            snprintf(key, sizeof(key), "p%d", i); c.password = prefs.getString(key, "");
            snprintf(key, sizeof(key), "u%d", i); c.eapUser = prefs.getString(key, "");
            snprintf(key, sizeof(key), "e%d", i); c.eapPassword = prefs.getString(key, "");
            snprintf(key, sizeof(key), "d%d", i); c.eapIdentity = prefs.getString(key, "");
            out[count++] = c;
        }
    } else if (prefs.isKey("ssid") && max > 0) {
        WifiCreds c;
        c.ssid = prefs.getString("ssid", "");
        c.password = prefs.getString("pass", "");
        c.eapUser = prefs.getString("eap_user", "");
        c.eapPassword = prefs.getString("eap_pass", "");
        c.eapIdentity = prefs.getString("eap_id", "");
        if (c.ssid.length() > 0) out[count++] = c;
    }
    prefs.end();
    return count;
}

void RuntimeConfig::saveWifiNetworks(const WifiCreds* list, int count) {
    Preferences prefs;
    if (!prefs.begin(NVS_WIFI, false)) return;
    prefs.clear();  // also drops the 2.1-2.3 single-network keys
    char key[6];
    for (int i = 0; i < count; i++) {
        snprintf(key, sizeof(key), "s%d", i); prefs.putString(key, list[i].ssid);
        snprintf(key, sizeof(key), "p%d", i); prefs.putString(key, list[i].password);
        snprintf(key, sizeof(key), "u%d", i); prefs.putString(key, list[i].eapUser);
        snprintf(key, sizeof(key), "e%d", i); prefs.putString(key, list[i].eapPassword);
        snprintf(key, sizeof(key), "d%d", i); prefs.putString(key, list[i].eapIdentity);
    }
    prefs.putUChar("n", count);
    prefs.end();
}

void RuntimeConfig::rememberWifi(const WifiCreds& c) {
    if (c.ssid.length() == 0) return;
    WifiCreds saved[MAX_WIFI_NETWORKS];
    int n = getWifiNetworks(saved, MAX_WIFI_NETWORKS);

    WifiCreds list[MAX_WIFI_NETWORKS];
    int count = 0;
    list[count++] = c;
    for (int i = 0; i < n && count < MAX_WIFI_NETWORKS; i++) {
        if (saved[i].ssid != c.ssid) list[count++] = saved[i];
    }
    saveWifiNetworks(list, count);
}

bool RuntimeConfig::forgetWifi(const String& ssid) {
    WifiCreds saved[MAX_WIFI_NETWORKS];
    int n = getWifiNetworks(saved, MAX_WIFI_NETWORKS);

    WifiCreds list[MAX_WIFI_NETWORKS];
    int count = 0;
    for (int i = 0; i < n; i++) {
        if (saved[i].ssid != ssid) list[count++] = saved[i];
    }
    if (count == n) return false;
    saveWifiNetworks(list, count);
    return true;
}

void RuntimeConfig::clearWifiNetworks() {
    Preferences prefs;
    if (!prefs.begin(NVS_WIFI, false)) return;
    prefs.clear();
    prefs.end();
}

String RuntimeConfig::getStored(const char* key) const {
    Preferences prefs;
    if (!prefs.begin(NVS_STORED, true)) return String();
    String v = prefs.isKey(key) ? prefs.getString(key, "") : String();
    prefs.end();
    return v;
}

bool RuntimeConfig::setStored(const char* key, const String& value) {
    if (getStored(key) == value) return true;
    Preferences prefs;
    if (!prefs.begin(NVS_STORED, false)) return false;
    // putString returns 0 on failure (e.g. a value over the NVS 4000-byte limit).
    bool ok = value.length() == 0 ? prefs.remove(key) || !prefs.isKey(key)
                                  : prefs.putString(key, value) > 0;
    prefs.end();
    return ok;
}

bool RuntimeConfig::getStoredWifi(WifiCreds& out) const {
    out.ssid = getStored("ssid");
    out.password = getStored("pass");
    out.eapUser = getStored("eap_user");
    out.eapPassword = getStored("eap_pass");
    out.eapIdentity = getStored("eap_id");
    return out.ssid.length() > 0;
}

void RuntimeConfig::setStoredWifi(const WifiCreds& c) {
    setStored("ssid", c.ssid);
    setStored("pass", c.password);
    setStored("eap_user", c.eapUser);
    setStored("eap_pass", c.eapPassword);
    setStored("eap_id", c.eapIdentity);
}

bool RuntimeConfig::getParameter(const char* key, float* out) const {
    if (!out) return false;
    Preferences prefs;
    if (!prefs.begin(NVS_PARAMS, false)) return false;
    if (!prefs.isKey(KEY_PARAMS_JSON)) { prefs.end(); return false; }
    String json = prefs.getString(KEY_PARAMS_JSON, "{}");
    prefs.end();
    JsonDocument doc;
    if (deserializeJson(doc, json) != DeserializationError::Ok) return false;
    JsonObject o = doc.as<JsonObject>();
    if (!o[key].is<float>()) return false;
    *out = o[key].as<float>();
    return true;
}

void RuntimeConfig::setParameter(const char* key, float value) {
    Preferences prefs;
    if (!prefs.begin(NVS_PARAMS, false)) return;
    String json = prefs.isKey(KEY_PARAMS_JSON) ? prefs.getString(KEY_PARAMS_JSON, "{}") : String("{}");
    JsonDocument doc;
    deserializeJson(doc, json);
    doc[key] = value;
    String out;
    serializeJson(doc.as<JsonObject>(), out);
    prefs.putString(KEY_PARAMS_JSON, out);
    prefs.end();
}

void RuntimeConfig::setParametersFromJson(JsonObject params) {
    Preferences prefs;
    if (!prefs.begin(NVS_PARAMS, false)) return;
    String json = prefs.isKey(KEY_PARAMS_JSON) ? prefs.getString(KEY_PARAMS_JSON, "{}") : String("{}");
    JsonDocument doc;
    deserializeJson(doc, json);
    JsonObject o = doc.as<JsonObject>();
    for (JsonPair kv : params) {
        if (kv.value().is<float>()) o[kv.key()] = kv.value().as<float>();
        else if (kv.value().is<double>()) o[kv.key()] = (float)kv.value().as<double>();
        else if (kv.value().is<int>()) o[kv.key()] = (float)kv.value().as<int>();
    }
    String out;
    serializeJson(o, out);
    prefs.putString(KEY_PARAMS_JSON, out);
    prefs.end();
}

void RuntimeConfig::getParametersJson(JsonObject out) const {
    Preferences prefs;
    if (!prefs.begin(NVS_PARAMS, false)) return;
    if (!prefs.isKey(KEY_PARAMS_JSON)) { prefs.end(); return; }
    String json = prefs.getString(KEY_PARAMS_JSON, "{}");
    prefs.end();
    JsonDocument doc;
    if (deserializeJson(doc, json) != DeserializationError::Ok) return;
    for (JsonPair kv : doc.as<JsonObject>())
        out[kv.key()] = kv.value().as<float>();
}

int RuntimeConfig::getBootCount() const {
    Preferences prefs;
    if (!prefs.begin(NVS_DEVICE, true)) return 0;
    int c = prefs.getInt(KEY_BOOT_COUNT, 0);
    prefs.end();
    return c;
}

void RuntimeConfig::incrementBootCount() {
    Preferences prefs;
    if (!prefs.begin(NVS_DEVICE, false)) return;
    int c = prefs.getInt(KEY_BOOT_COUNT, 0);
    prefs.putInt(KEY_BOOT_COUNT, c + 1);
    prefs.end();
}
