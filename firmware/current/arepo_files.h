#pragma once

#include <Arduino.h>
#include <stdint.h>

namespace arepo::files
{

constexpr int MAX_ENTRIES = 32;
constexpr int VISIBLE_ROWS = 5;
constexpr int RENAME_KEY_COUNT = 40;
constexpr int RENAME_COLS = 8;
constexpr int RENAME_ROWS = 5;

struct Entry
{
    String name;
    bool is_directory = false;
    uint64_t size = 0;
};

struct State
{
    bool ready = false;
    String current_path = "/MiniOS";

    Entry entries[MAX_ENTRIES];
    int entry_count = 0;
    int selected = 0;
    int first_visible = 0;

    String detail_name = "";
    String detail_path = "";
    uint64_t detail_size = 0;
    bool detail_is_directory = false;
    bool detail_is_image = false;
    int detail_action = 0;
    bool delete_armed = false;

    String rename_stem = "";
    String rename_extension = "";
    int rename_key = 0;
    String rename_status = "";

    String move_paths[MAX_ENTRIES];
    int move_count = 0;
    int move_selected = 0;
    int move_first_visible = 0;
    String move_status = "";

    bool viewer_loaded = false;

    bool share_active = false;
    bool share_uploading = false;
    bool share_upload_ok = false;
    uint64_t share_received = 0;
    uint64_t share_total = 0;
    uint8_t share_percent = 0;
    uint32_t share_started_ms = 0;
    uint32_t share_bytes_per_second = 0;
    uint32_t share_failures = 0;
    String share_file = "";
    String share_saved_path = "";
    String share_pin = "";
    String share_status = "OFF";
    bool share_saved_to_images = false;

    String status = "";
    uint32_t generation = 0;
};

void begin();
void update();

const State& state();

bool load_directory(const String& path);
void move_selection(int direction);
bool select_index(int index);
bool selected_is_directory();
bool enter_selected_directory();
bool prepare_selected_detail();
bool go_parent();

void move_detail_action(int direction);
int detail_action_count();

void begin_rename();
void rename_move_sequential(int direction);
void rename_move_spatial(int dx, int dy);
void rename_backspace();
bool rename_activate();

void begin_move();
void move_destination(int direction);
bool execute_move();

bool delete_selected_detail();

bool open_viewer();
void close_viewer();

void start_share();
void stop_share();

const char* rename_key_label(int index);

bool is_image_name(const String& name);

} // namespace arepo::files
