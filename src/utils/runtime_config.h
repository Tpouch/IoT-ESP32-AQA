#pragma once

#include <Arduino.h>
#include <ArduinoJson.h>

struct WifiCreds;

class RuntimeConfig {
public:
    static RuntimeConfig& getInstance() {
        static RuntimeConfig instance;
        return instance;
    }

    void begin();

    // Geohash of the node's location, sent with every frame batch.
    String getGeohash() const;
    void setGeohash(const char* geohash);

    // Last command id executed, persisted so a command the server delivers
    // twice (e.g. "restart", whose ack may be lost in the reboot) runs once.
    String getLastCommandId() const;
    void setLastCommandId(const char* id);

    // Saved Wi-Fi networks (the "wifi" command and the captive portal), most
    // recently used first. They are tried in that order before the .env one.
    static const int MAX_WIFI_NETWORKS = 5;
    int getWifiNetworks(WifiCreds* out, int max) const;  // returns the count
    // Puts the network first (replacing a saved one with the same SSID);
    // past MAX_WIFI_NETWORKS the least recently used is dropped.
    void rememberWifi(const WifiCreds& creds);
    bool forgetWifi(const String& ssid);  // false if it was not saved
    void clearWifiNetworks();

    // Credentials provisioned by a build with .env (API URL, DEVICE_TOKEN,
    // CA certificates, Wi-Fi), kept so that an image built without them (the
    // CI release) keeps working after an OTA. Keys: api_url, token, api_ca,
    // eap_ca. Writes only when the value changed: this runs at every boot.
    String getStored(const char* key) const;
    bool setStored(const char* key, const String& value);
    bool getStoredWifi(WifiCreds& out) const;
    void setStoredWifi(const WifiCreds& creds);

    // Parameters (float key-values from the "config" command)
    bool getParameter(const char* key, float* out) const;
    void setParameter(const char* key, float value);
    void setParametersFromJson(JsonObject params);
    void getParametersJson(JsonObject out) const;

    // Boot count (for rollback logic and status payload)
    int getBootCount() const;
    void incrementBootCount();

private:
    RuntimeConfig() = default;
    RuntimeConfig(const RuntimeConfig&) = delete;
    RuntimeConfig& operator=(const RuntimeConfig&) = delete;

    static const size_t GEOHASH_MAX_LEN = 32;
    static const char* NVS_DEVICE;
    static const char* NVS_PARAMS;
    static const char* KEY_GEOHASH;
    static const char* KEY_BOOT_COUNT;
    static const char* KEY_PARAMS_JSON;
    static const char* KEY_LAST_COMMAND;
    static const char* NVS_WIFI;
    static const char* NVS_STORED;

    void saveWifiNetworks(const WifiCreds* list, int count);
};
