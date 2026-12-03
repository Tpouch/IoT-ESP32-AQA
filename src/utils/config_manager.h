#pragma once

#include <Arduino.h>

class ConfigManager;

extern ConfigManager& Config();

// Build-time configuration (secrets.h / .env) plus the MAC-derived identity.
// Values changed at runtime by commands live in RuntimeConfig (NVS).
//
// The API URL, DEVICE_TOKEN and API CA come from .env when the image was built
// with one, and are then stored on the board; an image built without them
// (the CI release, which carries no secret) uses the stored values instead.
class ConfigManager {
public:
    // Call once at boot, before the network and the API client.
    void init(const String& deviceID);

    const char* getSensorId() const { return sensorId.c_str(); }

    const char* getApiUrl() const { return apiUrl.c_str(); }
    const char* getDeviceToken() const { return deviceToken.c_str(); }
    // PEM trust anchor for the API; empty means the built-in roots (ca_roots.h).
    const char* getApiCaPem() const { return apiCaPem.c_str(); }

    // True when a DEVICE_TOKEN is stored in NVS, i.e. this board can boot an
    // image built without one and still authenticate. Reported in /status.
    bool hasStoredToken() const { return storedToken; }
    // "generic" (no DEVICE_TOKEN in the image) or "provisioned".
    const char* getImageKind() const;

    int getHardwareVersion() const { return hardwareVersion; }
    const char* getFirmwareVersion() const { return firmwareVersion; }

private:
    ConfigManager();
    friend ConfigManager& Config();

    String sensorId;
    String apiUrl;
    String deviceToken;
    String apiCaPem;
    bool storedToken = false;
    int hardwareVersion;
    const char* firmwareVersion;
};
