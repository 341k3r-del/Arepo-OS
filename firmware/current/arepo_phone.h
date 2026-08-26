#pragma once

#include <Arduino.h>
#include <stdint.h>

class BLEServer;

namespace arepo::phone
{

constexpr int MAX_NOTIFICATIONS = 8;

struct Notification
{
    String app;
    String sender;
    String message;
    String received_time;
    bool unread = true;
};

struct State
{
    bool ble_initialized = false;
    bool advertising = false;
    bool link_connected = false;
    bool app_active = false;

    String device_name = "";
    int battery = 0;
    String charging_state = "";

    String time = "";
    String date = "";

    String artist = "";
    String track = "";
    String album = "";
    String playback_state = "UNKNOWN";

    int volume = 0;
    int32_t position_ms = -1;
    int32_t duration_ms = -1;

    String call_state = "";
    String caller = "";

    String last_packet_type = "";
    String last_message = "";
    String last_response = "";

    uint32_t rx_count = 0;
    uint32_t rx_dropped = 0;
    uint32_t rx_truncated = 0;
    uint32_t tx_count = 0;
    uint32_t last_rx_ms = 0;

    uint32_t media_generation = 0;
    uint32_t notification_generation = 0;

    int notification_count = 0;
};

void begin();
void update();

const State& state();

bool send_response(
    const String& message
);

bool send_command(
    const String& command
);

void request_media_status();

const Notification& notification(
    int index
);

void mark_read(int index);

int unread_count();

BLEServer* server_handle();
void enable_hid_advertising();
void request_app_connection();

} // namespace arepo::phone
