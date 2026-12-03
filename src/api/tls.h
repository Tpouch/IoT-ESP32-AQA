#pragma once

#include <WiFiClientSecure.h>

#include "api/ca_roots.h"
#include "utils/config_manager.h"

// Trust anchors for every HTTPS request the node makes: the API CA from .env
// (API_CA_FILE) or stored on the board by an earlier build with it, else the
// public roots Cloudflare issues from.
inline void configureTls(WiFiClientSecure& client) {
    const char* ca = Config().getApiCaPem();
    client.setCACert(ca[0] ? ca : API_CA_ROOTS);
    client.setHandshakeTimeout(10);  // seconds; see the budget in api_client.cpp
}
