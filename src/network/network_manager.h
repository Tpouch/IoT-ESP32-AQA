#pragma once

#include <Arduino.h>
#include <WiFi.h>
#include <WiFiManager.h>
#include <time.h>

#include <memory>

#include "utils/logger.h"
#include "utils/runtime_config.h"

// One set of Wi-Fi credentials: WPA2-Personal, or WPA2-Enterprise (PEAP)
// when eapUser is set.
struct WifiCreds {
    String ssid;
    String password;
    String eapUser;
    String eapPassword;
    String eapIdentity;
    bool isEnterprise() const { return eapUser.length() > 0; }
};

// Wi-Fi association (saved networks, most recently used first, then .env or
// the .env network stored by an earlier build, then captive portal),
// reconnection and NTP. The HTTPS API client lives in src/api/.
class NetworkManager {
public:
    static NetworkManager& getInstance() {
        static NetworkManager instance;
        return instance;
    }

    // Starts joining in the background and returns at once: sampling must not
    // wait for Wi-Fi. If no configured network answers, loop() opens the
    // captive portal (non-blocking too), then keeps retrying every 30 s.
    void initWiFi(int portalTimeoutSeconds = 180);

    // Never blocks: drives the join / portal / retry state machine.
    void loop();

    bool isWifiConnected() { return WiFi.status() == WL_CONNECTED; }
    int32_t rssi() { return WiFi.RSSI(); }
    String ip() { return WiFi.localIP().toString(); }

    // Moves to another network (the "wifi" command). Saves it (first in the
    // list, the others kept) only if the join succeeds; otherwise rejoins the
    // previous network and returns false. candidate == nullptr forgets every
    // saved network and goes back to the .env one.
    bool switchNetwork(const WifiCreds* candidate, String& error);

    // True once NTP has answered: time(nullptr) is then real epoch seconds.
    static bool timeSynced();

    // MAC-derived, stable across reboots, unique per board.
    String generateDeviceID();

private:
    NetworkManager() = default;
    NetworkManager(const NetworkManager&) = delete;
    NetworkManager& operator=(const NetworkManager&) = delete;

    enum class State { JOINING, PORTAL, CONNECTED, OFFLINE };

    // The .env network when the image has one, else the one an earlier build
    // with .env stored on the board (a CI release image has none).
    static WifiCreds compiledCreds();
    static WifiCreds envCreds();
    void storeProvisioned();
    static bool usable(const WifiCreds& c);
    void beginJoin(const WifiCreds& creds);           // returns at once
    bool tryJoin(const WifiCreds& creds, unsigned long timeoutMs);  // blocking, for switchNetwork
    void loadCandidates();
    bool joinNextCandidate();
    void startPortal();
    void closePortal();
    void enter(State next);
    void startNtp();
    void reportDisconnectReason();
    static const char* reasonHint(uint8_t reason);

    // Last STA_DISCONNECTED reason, written by the Wi-Fi event task and
    // logged from loop() (logging from the event task would race the logger).
    static volatile uint8_t lastReason;
    uint8_t reportedReason = 0;
    bool eventHooked = false;

    State state = State::OFFLINE;
    unsigned long stateSince = 0;

    // Networks to try, in order: the saved ones, then the .env one.
    WifiCreds candidates[RuntimeConfig::MAX_WIFI_NETWORKS + 1];
    int candidateCount = 0;
    int candidateIndex = 0;
    int savedCount = 0;  // candidates[0..savedCount) come from NVS

    // Network of the last successful join: where switchNetwork falls back.
    WifiCreds current;

    std::unique_ptr<WiFiManager> portal;
    int portalTimeoutSeconds = 180;
    bool portalOpened = false;  // once per boot

    bool ntpStarted = false;

    // WPA2-Enterprise CA (PEM) from .env or stored; empty = not verified.
    String eapCaPem;

    static const unsigned long JOIN_TIMEOUT_MS = 15000;
    // A saved network that the driver reports as not in range is skipped
    // without waiting the full JOIN_TIMEOUT_MS.
    static const unsigned long NOT_FOUND_SKIP_MS = 2000;
    static const unsigned long RETRY_INTERVAL_MS = 30000;
    static const unsigned long SWITCH_TIMEOUT_MS = 20000;
};
