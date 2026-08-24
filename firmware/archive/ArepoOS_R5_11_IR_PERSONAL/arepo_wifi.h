#pragma once

#include <Arduino.h>
#include <stdint.h>
#include <WiFi.h>

namespace arepo::wifi_service
{

constexpr int MAX_SCAN_RESULTS = 24;

enum class ConnectionState : uint8_t
{
    NoSaved = 0,
    Offline,
    Connecting,
    Connected,
    Failed,
    Reconnecting,
    Forgotten
};

struct AccessPoint
{
    String ssid;
    int32_t rssi = 0;
    uint8_t channel = 0;
    wifi_auth_mode_t auth = WIFI_AUTH_OPEN;
    String bssid;
};

struct State
{
    ConnectionState connection = ConnectionState::Offline;

    bool has_saved_network = false;
    bool connected = false;

    String saved_ssid;
    String connected_ssid;
    String connecting_ssid;
    String ip;

    bool scan_running = false;
    bool scan_ready = false;
    uint32_t scan_generation = 0;
    int scan_count = 0;

    bool ntp_configured = false;
    bool ntp_synchronized = false;
    String ntp_status = "WAIT";

    uint32_t last_state_change_ms = 0;
};

void begin();
void update();

const State& state();

void save_credentials(
    const String& ssid,
    const String& password
);

bool start_saved_connection();
bool start_connection(
    const String& ssid,
    const String& password,
    bool persist_on_success = true
);

void forget();

bool request_scan();

const AccessPoint& scan_result(int index);

const char* auth_short_name(
    wifi_auth_mode_t auth
);

bool time_synchronized();

} // namespace arepo::wifi_service
