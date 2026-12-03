#include "config_manager.h"

#include "logger.h"
#include "runtime_config.h"
#include "secrets.h"

// Marker the server looks for in an uploaded firmware.bin (aqa-app,
// server/src/firmware.ts): a "generic" image carries no DEVICE_TOKEN and can
// go to any board that reports stored_credentials: true. Logged at boot,
// which also keeps the linker from dropping it.
#ifdef DEVICE_TOKEN_FROM_ENV
static const char IMAGE_KIND[] = "AQA_IMAGE_KIND:provisioned";
#else
static const char IMAGE_KIND[] = "AQA_IMAGE_KIND:generic";
#endif
static const size_t IMAGE_KIND_PREFIX = sizeof("AQA_IMAGE_KIND:") - 1;

ConfigManager::ConfigManager() :
    hardwareVersion(HARDWARE_VERSION),
    firmwareVersion(FIRMWARE_VERSION)
{
}

const char* ConfigManager::getImageKind() const {
    return IMAGE_KIND + IMAGE_KIND_PREFIX;
}

static bool realToken(const char* token) {
    return token[0] != '\0' && strcmp(token, "CHANGE_ME") != 0;
}

void ConfigManager::init(const String& deviceID) {
    sensorId = String(SENSOR_PREFIX) + deviceID;
    RuntimeConfig& rc = RuntimeConfig::getInstance();

    // DEVICE_TOKEN: the one from .env wins and is stored; otherwise the stored one.
    if (realToken(DEVICE_TOKEN)) {
        deviceToken = DEVICE_TOKEN;
        if (!rc.setStored("token", deviceToken)) LOG_E("could not store DEVICE_TOKEN in NVS");
    } else {
        deviceToken = rc.getStored("token");
    }
    storedToken = rc.getStored("token").length() > 0;

    // API_URL: same rule, with the secrets.h default as the last resort.
#ifdef API_URL_FROM_ENV
    apiUrl = API_URL;
    rc.setStored("api_url", apiUrl);
#else
    apiUrl = rc.getStored("api_url");
    if (apiUrl.length() == 0) apiUrl = API_URL;
#endif

    // API CA: a .env that names the server also decides its trust anchor, so
    // one without API_CA_FILE goes back to the built-in roots.
#if defined(API_CA_PEM)
    apiCaPem = API_CA_PEM;
    if (!rc.setStored("api_ca", apiCaPem)) LOG_E("could not store API_CA_PEM in NVS (too large?)");
#elif defined(API_URL_FROM_ENV)
    rc.setStored("api_ca", "");
#else
    apiCaPem = rc.getStored("api_ca");
#endif

    LOG_I("image %s | token %s | api %s%s", getImageKind(),
          realToken(DEVICE_TOKEN) ? "from .env" : (storedToken ? "stored" : "none"),
          apiUrl.c_str(), apiCaPem.length() ? " (custom CA)" : "");
}

ConfigManager& Config() {
    static ConfigManager instance;
    return instance;
}
