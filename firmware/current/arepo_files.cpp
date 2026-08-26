#include "arepo_files.h"

#include <Arduino.h>
#include <FS.h>
#include <SD.h>
#include <WebServer.h>
#include <WiFi.h>
#include <esp_system.h>

#include "arepo_images.h"
#include "arepo_storage.h"
#include "arepo_ui.h"

namespace
{

arepo::files::State g;

constexpr const char* RENAME_CHARS =
    "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-";

WebServer share_server(82);
bool share_routes_ready = false;
bool share_server_started = false;
File share_upload_file;
uint8_t share_last_drawn_percent = 255;

constexpr const char* SHARE_DIR =
    "/MiniOS/uploads";

constexpr const char* IMAGE_DIR =
    "/MiniOS/images";

constexpr uint64_t SHARE_MAX_BYTES =
    16ULL * 1024ULL * 1024ULL;

constexpr uint64_t SHARE_SD_RESERVE_BYTES =
    2ULL * 1024ULL * 1024ULL;

String share_destination_dir =
    SHARE_DIR;

String share_temp_path =
    "/MiniOS/uploads/.arepo-upload.part";

void changed()
{
    ++g.generation;
}

String join_path(
    const String& base,
    const String& name
)
{
    if (base == "/")
        return "/" + name;

    return
        base +
        (base.endsWith("/") ? "" : "/") +
        name;
}

String parent_path(
    const String& path
)
{
    if (
        path == "/MiniOS" ||
        path.length() <= 7
    )
    {
        return "/MiniOS";
    }

    const int slash =
        path.lastIndexOf('/');

    if (slash <= 6)
        return "/MiniOS";

    return path.substring(0, slash);
}

String base_name(
    String path
)
{
    while (
        path.length() > 1 &&
        path.endsWith("/")
    )
    {
        path.remove(
            path.length() - 1
        );
    }

    const int slash =
        path.lastIndexOf('/');

    if (slash >= 0)
        return path.substring(slash + 1);

    return path;
}

void split_extension(
    const String& name,
    String& stem,
    String& extension
)
{
    const int dot =
        name.lastIndexOf('.');

    if (
        dot > 0 &&
        dot < name.length() - 1
    )
    {
        stem = name.substring(0, dot);
        extension = name.substring(dot);
    }
    else
    {
        stem = name;
        extension = "";
    }
}

void update_viewport()
{
    if (g.selected < g.first_visible)
        g.first_visible = g.selected;

    if (
        g.selected >=
        g.first_visible +
        arepo::files::VISIBLE_ROWS
    )
    {
        g.first_visible =
            g.selected -
            arepo::files::VISIBLE_ROWS + 1;
    }

    const int max_first =
        max(
            0,
            g.entry_count -
            arepo::files::VISIBLE_ROWS
        );

    g.first_visible =
        constrain(
            g.first_visible,
            0,
            max_first
        );
}

String safe_upload_name(
    String name
)
{
    name.replace("\\", "_");
    name.replace("/", "_");
    name.replace("..", "_");
    name.replace("|", "_");
    name.trim();

    if (name.length() == 0)
        name = "upload.bin";

    if (name.length() > 64)
        name = name.substring(0, 64);

    return name;
}

bool is_upload_image(
    String name
)
{
    name.toLowerCase();

    return
        name.endsWith(".png") ||
        name.endsWith(".jpg") ||
        name.endsWith(".jpeg");
}

uint64_t sd_free_bytes()
{
    const uint64_t total =
        SD.totalBytes();

    const uint64_t used =
        SD.usedBytes();

    return
        total >= used
        ? total - used
        : 0;
}

String unique_upload_name(
    const String& directory,
    const String& original
)
{
    String candidate = original;

    if (
        !SD.exists(
            join_path(
                directory,
                candidate
            )
        )
    )
    {
        return candidate;
    }

    String stem;
    String extension;

    split_extension(
        original,
        stem,
        extension
    );

    // Keep room for _999 plus extension inside the 64-char policy.
    const int suffix_room =
        4 +
        extension.length();

    if (
        stem.length() >
        64 - suffix_room
    )
    {
        stem =
            stem.substring(
                0,
                max(
                    1,
                    64 - suffix_room
                )
            );
    }

    for (
        int i = 1;
        i <= 999;
        ++i
    )
    {
        char suffix[8];

        snprintf(
            suffix,
            sizeof(suffix),
            "_%03d",
            i
        );

        candidate =
            stem +
            suffix +
            extension;

        if (
            !SD.exists(
                join_path(
                    directory,
                    candidate
                )
            )
        )
        {
            return candidate;
        }
    }

    // Extremely unlikely fallback.
    return
        String("upload_") +
        String(millis()) +
        extension;
}

void cleanup_share_temp()
{
    if (share_upload_file)
        share_upload_file.close();

    if (
        share_temp_path.length() &&
        SD.exists(
            share_temp_path.c_str()
        )
    )
    {
        SD.remove(
            share_temp_path.c_str()
        );
    }
}

bool share_authenticated()
{
    return
        g.share_pin.length() > 0 &&
        share_server.authenticate(
            "arepo",
            g.share_pin.c_str()
        );
}

void refresh_current_directory_if_needed(
    const String& changed_directory
)
{
    if (
        g.current_path !=
        changed_directory
    )
    {
        return;
    }

    String selected_name = "";

    if (
        g.selected >= 0 &&
        g.selected <
            g.entry_count
    )
    {
        selected_name =
            g.entries[
                g.selected
            ].name;
    }

    if (
        !arepo::files::load_directory(
            g.current_path
        )
    )
    {
        return;
    }

    if (!selected_name.length())
        return;

    for (
        int i = 0;
        i < g.entry_count;
        ++i
    )
    {
        if (
            g.entries[i].name ==
            selected_name
        )
        {
            g.selected = i;
            update_viewport();
            break;
        }
    }
}

void configure_share()
{
    if (share_routes_ready)
        return;

    share_server.on(
        "/",
        HTTP_GET,
        []()
        {
            if (!share_authenticated())
            {
                share_server.requestAuthentication();
                return;
            }

            const String html =
                "<!doctype html><html><head>"
                "<meta name='viewport' content='width=device-width,initial-scale=1'>"
                "<title>AREPO Receive Files</title></head><body>"
                "<h2>AREPO Receive Files</h2>"
                "<p>Images (.png/.jpg/.jpeg) are saved to /MiniOS/images.</p>"
                "<p>Other files are saved to /MiniOS/uploads.</p>"
                "<p>Maximum file size: 16 MB.</p>"
                "<form method='POST' action='/upload' enctype='multipart/form-data'>"
                "<input type='file' name='file' required>"
                "<button type='submit'>Send to AREPO</button>"
                "</form></body></html>";

            share_server.send(
                200,
                "text/html",
                html
            );
        }
    );

    share_server.on(
        "/health",
        HTTP_GET,
        []()
        {
            if (!share_authenticated())
            {
                share_server.requestAuthentication();
                return;
            }

            share_server.send(
                200,
                "text/plain",
                "AREPO RECEIVE FILES READY"
            );
        }
    );

    share_server.on(
        "/upload",
        HTTP_POST,
        []()
        {
            if (!share_authenticated())
            {
                share_server.requestAuthentication();
                return;
            }

            share_server.send(
                g.share_upload_ok ? 200 : 500,
                "text/plain",
                g.share_upload_ok
                ? (
                    String("SAVED: ") +
                    g.share_saved_path
                )
                : (
                    String("UPLOAD ERROR: ") +
                    g.share_status
                )
            );
        },
        []()
        {
            HTTPUpload& upload =
                share_server.upload();

            if (
                upload.status ==
                UPLOAD_FILE_START
            )
            {
                cleanup_share_temp();

                g.share_upload_ok =
                    share_authenticated() &&
                    arepo::storage::ready();

                g.share_uploading =
                    g.share_upload_ok;

                g.share_received = 0;
                g.share_started_ms = millis();
                g.share_bytes_per_second = 0;
                g.share_total = 0;
                g.share_percent = 0;
                share_last_drawn_percent = 255;

                const String expected_size =
                    share_server.arg("size");

                if (expected_size.length())
                {
                    g.share_total =
                        strtoull(
                            expected_size.c_str(),
                            nullptr,
                            10
                        );
                }
                g.share_saved_path = "";
                g.share_saved_to_images = false;

                const String safe_name =
                    safe_upload_name(
                        upload.filename
                    );

                share_destination_dir =
                    is_upload_image(
                        safe_name
                    )
                    ? IMAGE_DIR
                    : SHARE_DIR;

                g.share_saved_to_images =
                    share_destination_dir ==
                    IMAGE_DIR;

                if (
                    g.share_upload_ok &&
                    !SD.exists(
                        share_destination_dir.c_str()
                    )
                )
                {
                    g.share_upload_ok =
                        SD.mkdir(
                            share_destination_dir.c_str()
                        );
                }

                if (
                    g.share_upload_ok &&
                    sd_free_bytes() <=
                        SHARE_SD_RESERVE_BYTES
                )
                {
                    g.share_upload_ok = false;
                    g.share_status = "SD SPACE LOW";
                }

                if (g.share_upload_ok)
                {
                    g.share_file =
                        unique_upload_name(
                            share_destination_dir,
                            safe_name
                        );

                    share_temp_path =
                        join_path(
                            share_destination_dir,
                            ".arepo-upload.part"
                        );

                    if (
                        SD.exists(
                            share_temp_path.c_str()
                        )
                    )
                    {
                        SD.remove(
                            share_temp_path.c_str()
                        );
                    }

                    share_upload_file =
                        SD.open(
                            share_temp_path.c_str(),
                            FILE_WRITE
                        );

                    g.share_upload_ok =
                        static_cast<bool>(
                            share_upload_file
                        );
                }

                if (g.share_upload_ok)
                {
                    g.share_status =
                        "RECEIVING";
                }
                else if (
                    g.share_status !=
                    "SD SPACE LOW"
                )
                {
                    g.share_status =
                        share_authenticated()
                        ? "UPLOAD START ERROR"
                        : "AUTH FAILED";
                }

                changed();
                share_last_drawn_percent = 0;
                arepo::ui::draw_photo_upload_progress();
            }
            else if (
                upload.status ==
                UPLOAD_FILE_WRITE
            )
            {
                if (
                    g.share_upload_ok &&
                    share_upload_file
                )
                {
                    const uint64_t next_size =
                        g.share_received +
                        upload.currentSize;

                    if (
                        next_size >
                        SHARE_MAX_BYTES
                    )
                    {
                        g.share_upload_ok = false;
                        g.share_status = "FILE TOO LARGE";
                    }
                    else if (
                        sd_free_bytes() <=
                            SHARE_SD_RESERVE_BYTES +
                            upload.currentSize
                    )
                    {
                        g.share_upload_ok = false;
                        g.share_status = "SD SPACE LOW";
                    }
                    else
                    {
                        const size_t written =
                            share_upload_file.write(
                                upload.buf,
                                upload.currentSize
                            );

                        g.share_received +=
                            written;

                        const uint32_t elapsed_ms = millis() - g.share_started_ms;
                        if (elapsed_ms > 0)
                            g.share_bytes_per_second = static_cast<uint32_t>(g.share_received * 1000ULL / elapsed_ms);

                        if (g.share_total > 0)
                        {
                            uint64_t calculated =
                                g.share_received * 100ULL /
                                g.share_total;

                            if (calculated > 99ULL)
                                calculated = 99ULL;

                            g.share_percent =
                                static_cast<uint8_t>(calculated);

                            if (
                                share_last_drawn_percent == 255 ||
                                g.share_percent >=
                                    share_last_drawn_percent + 5
                            )
                            {
                                share_last_drawn_percent =
                                    g.share_percent;

                                arepo::ui::draw_photo_upload_progress();
                            }
                        }

                        if (
                            written !=
                            upload.currentSize
                        )
                        {
                            g.share_upload_ok = false;
                            g.share_status = "WRITE ERROR";
                        }
                    }
                }

                changed();
                yield();
            }
            else if (
                upload.status ==
                UPLOAD_FILE_END
            )
            {
                if (share_upload_file)
                    share_upload_file.close();

                const String final_path =
                    join_path(
                        share_destination_dir,
                        g.share_file
                    );

                if (
                    g.share_upload_ok &&
                    g.share_received >
                        SHARE_MAX_BYTES
                )
                {
                    g.share_upload_ok = false;
                    g.share_status = "FILE TOO LARGE";
                }

                if (g.share_upload_ok)
                {
                    // Collision was already resolved before writing.
                    // Never remove an existing user file here.
                    if (SD.exists(final_path))
                    {
                        g.share_upload_ok = false;
                        g.share_status = "NAME COLLISION";
                    }
                    else
                    {
                        g.share_upload_ok =
                            SD.rename(
                                share_temp_path.c_str(),
                                final_path.c_str()
                            );

                        if (!g.share_upload_ok)
                            g.share_status = "SAVE ERROR";
                    }
                }

                if (
                    !g.share_upload_ok &&
                    SD.exists(
                        share_temp_path.c_str()
                    )
                )
                {
                    SD.remove(
                        share_temp_path.c_str()
                    );
                }

                g.share_uploading = false;

                if (g.share_upload_ok)
                {
                    g.share_percent = 100;
                }

                if (g.share_upload_ok)
                {
                    g.share_saved_path =
                        final_path;

                    g.share_status =
                        g.share_saved_to_images
                        ? "PHOTO SAVED"
                        : "FILE SAVED";

                    refresh_current_directory_if_needed(
                        share_destination_dir
                    );
                }

                changed();
                arepo::ui::draw_photo_upload_progress();
            }
            else if (
                upload.status ==
                UPLOAD_FILE_ABORTED
            )
            {
                cleanup_share_temp();

                g.share_uploading = false;
                g.share_upload_ok = false;
                ++g.share_failures;
                g.share_status = "ABORTED";
                g.share_percent = 0;
                g.share_total = 0;

                changed();
            }
        }
    );

    share_routes_ready = true;
}

} // namespace

namespace arepo::files
{

void begin()
{
    configure_share();

    if (arepo::storage::ready())
        load_directory("/MiniOS");

    Serial.println("[FILES] Service READY");
}

void update()
{
    const bool should_run =
        g.share_active &&
        WiFi.status() == WL_CONNECTED &&
        arepo::storage::ready();

    if (
        should_run &&
        !share_server_started
    )
    {
        share_server.begin();
        share_server_started = true;
        g.share_status = "READY";
        changed();

        Serial.print("[FILES] Share: http://");
        Serial.println(WiFi.localIP());
    }
    else if (
        !should_run &&
        share_server_started
    )
    {
        share_server.stop();
        share_server_started = false;
    }

    if (share_server_started)
        share_server.handleClient();
}

const State& state()
{
    return g;
}

bool load_directory(
    const String& requested_path
)
{
    g.entry_count = 0;
    g.selected = 0;
    g.first_visible = 0;

    if (!arepo::storage::ready())
    {
        g.ready = false;
        g.status = "SD NOT READY";
        changed();
        return false;
    }

    String path = requested_path;

    if (!path.startsWith("/MiniOS"))
        path = "/MiniOS";

    File dir =
        SD.open(path.c_str());

    if (
        !dir ||
        !dir.isDirectory()
    )
    {
        if (dir)
            dir.close();

        g.ready = false;
        g.status = "OPEN DIR FAILED";
        changed();
        return false;
    }

    File e =
        dir.openNextFile();

    while (
        e &&
        g.entry_count < MAX_ENTRIES
    )
    {
        String name =
            base_name(
                String(e.name())
            );

        if (
            name.length() > 0 &&
            !name.startsWith(".")
        )
        {
            Entry& out =
                g.entries[
                    g.entry_count++
                ];

            out.name = name;
            out.is_directory =
                e.isDirectory();

            out.size =
                out.is_directory
                ? 0
                : e.size();
        }

        e.close();
        e = dir.openNextFile();
    }

    dir.close();

    // Directories first, alphabetical inside each group.
    for (
        int i = 0;
        i < g.entry_count - 1;
        ++i
    )
    {
        for (
            int j = i + 1;
            j < g.entry_count;
            ++j
        )
        {
            String a = g.entries[i].name;
            String b = g.entries[j].name;
            a.toLowerCase();
            b.toLowerCase();

            const bool swap =
                (
                    g.entries[i].is_directory !=
                    g.entries[j].is_directory
                )
                ? (
                    !g.entries[i].is_directory &&
                    g.entries[j].is_directory
                )
                : a.compareTo(b) > 0;

            if (swap)
            {
                Entry temp = g.entries[i];
                g.entries[i] = g.entries[j];
                g.entries[j] = temp;
            }
        }
    }

    g.current_path = path;
    g.ready = true;
    g.status = "READY";
    changed();

    return true;
}

void move_selection(
    int direction
)
{
    if (g.entry_count <= 0)
        return;

    const int old = g.selected;

    g.selected +=
        direction > 0
        ? 1
        : -1;

    g.selected =
        constrain(
            g.selected,
            0,
            g.entry_count - 1
        );

    if (g.selected != old)
    {
        update_viewport();
        changed();
    }
}


bool select_index(
    int index
)
{
    if (
        index < 0 ||
        index >= g.entry_count
    )
    {
        return false;
    }

    if (g.selected == index)
        return true;

    g.selected = index;
    update_viewport();
    changed();

    return true;
}

bool selected_is_directory()
{
    return
        g.entry_count > 0 &&
        g.selected >= 0 &&
        g.selected < g.entry_count &&
        g.entries[g.selected]
            .is_directory;
}

bool enter_selected_directory()
{
    if (!selected_is_directory())
        return false;

    return
        load_directory(
            join_path(
                g.current_path,
                g.entries[g.selected].name
            )
        );
}

bool prepare_selected_detail()
{
    if (
        g.entry_count <= 0 ||
        g.selected < 0 ||
        g.selected >= g.entry_count
    )
    {
        return false;
    }

    const Entry& e =
        g.entries[g.selected];

    g.detail_name = e.name;

    g.detail_path =
        join_path(
            g.current_path,
            e.name
        );

    g.detail_size = e.size;

    g.detail_is_directory =
        e.is_directory;

    g.detail_is_image =
        !e.is_directory &&
        is_image_name(e.name);

    g.detail_action = 0;
    g.delete_armed = false;
    g.status = "";

    changed();
    return true;
}

bool go_parent()
{
    if (g.current_path == "/MiniOS")
        return false;

    return
        load_directory(
            parent_path(
                g.current_path
            )
        );
}

int detail_action_count()
{
    // IMAGE: OPEN, RENAME, MOVE, DELETE, SHARE, BACK
    // OTHER: RENAME, MOVE, DELETE, SHARE, BACK
    return
        g.detail_is_image
        ? 6
        : 5;
}

void move_detail_action(
    int direction
)
{
    const int count =
        detail_action_count();

    if (count <= 0)
        return;

    g.detail_action +=
        direction > 0
        ? 1
        : -1;

    if (g.detail_action >= count)
        g.detail_action = 0;

    if (g.detail_action < 0)
        g.detail_action = count - 1;

    changed();
}

void begin_rename()
{
    split_extension(
        g.detail_name,
        g.rename_stem,
        g.rename_extension
    );

    g.rename_key = 0;
    g.rename_status = "";
    changed();
}

void rename_move_sequential(
    int direction
)
{
    g.rename_key +=
        direction > 0
        ? 1
        : -1;

    if (g.rename_key >= RENAME_KEY_COUNT)
        g.rename_key = 0;

    if (g.rename_key < 0)
        g.rename_key = RENAME_KEY_COUNT - 1;

    changed();
}

void rename_move_spatial(
    int dx,
    int dy
)
{
    int col =
        g.rename_key %
        RENAME_COLS;

    int row =
        g.rename_key /
        RENAME_COLS;

    const int old =
        g.rename_key;

    // User rule for Rename:
    // joystick = spatial keyboard. No accidental jump outside the grid.
    col =
        constrain(
            col + dx,
            0,
            RENAME_COLS - 1
        );

    row =
        constrain(
            row + dy,
            0,
            RENAME_ROWS - 1
        );

    int next =
        row * RENAME_COLS + col;

    next =
        constrain(
            next,
            0,
            RENAME_KEY_COUNT - 1
        );

    if (next != old)
    {
        g.rename_key = next;
        changed();
    }
}

void rename_backspace()
{
    if (g.rename_stem.length() > 0)
    {
        g.rename_stem.remove(
            g.rename_stem.length() - 1
        );

        changed();
    }
}

bool rename_activate()
{
    const int key = g.rename_key;

    if (key < 38)
    {
        if (g.rename_stem.length() < 48)
        {
            g.rename_stem +=
                RENAME_CHARS[key];

            changed();
        }

        return false;
    }

    if (key == 38)
    {
        rename_backspace();
        return false;
    }

    String stem = g.rename_stem;
    stem.trim();

    if (stem.length() == 0)
    {
        g.rename_status = "EMPTY NAME";
        changed();
        return false;
    }

    const String new_name =
        stem + g.rename_extension;

    if (new_name == g.detail_name)
    {
        g.rename_status = "NAME UNCHANGED";
        changed();
        return true;
    }

    const String new_path =
        join_path(
            g.current_path,
            new_name
        );

    if (SD.exists(new_path))
    {
        g.rename_status = "NAME EXISTS";
        changed();
        return false;
    }

    if (
        !SD.rename(
            g.detail_path,
            new_path
        )
    )
    {
        g.rename_status = "RENAME FAILED";
        changed();
        return false;
    }

    g.detail_name = new_name;
    g.detail_path = new_path;
    g.rename_status = "RENAMED";

    load_directory(g.current_path);

    for (
        int i = 0;
        i < g.entry_count;
        ++i
    )
    {
        if (g.entries[i].name == new_name)
        {
            g.selected = i;
            update_viewport();
            break;
        }
    }

    prepare_selected_detail();

    return true;
}

void begin_move()
{
    g.move_count = 0;
    g.move_selected = 0;
    g.move_first_visible = 0;
    g.move_status = "";

    // Root is a valid target if file is not already there.
    if (g.current_path != "/MiniOS")
    {
        g.move_paths[g.move_count++] =
            "/MiniOS";
    }

    File root =
        SD.open("/MiniOS");

    if (
        root &&
        root.isDirectory()
    )
    {
        File e =
            root.openNextFile();

        while (
            e &&
            g.move_count < MAX_ENTRIES
        )
        {
            if (e.isDirectory())
            {
                const String name =
                    base_name(
                        String(e.name())
                    );

                const String path =
                    "/MiniOS/" + name;

                if (
                    path !=
                    g.current_path &&
                    !name.startsWith(".")
                )
                {
                    g.move_paths[
                        g.move_count++
                    ] =
                        path;
                }
            }

            e.close();
            e = root.openNextFile();
        }

        root.close();
    }

    g.move_status =
        g.move_count > 0
        ? "SELECT DESTINATION"
        : "NO DESTINATIONS";

    changed();
}

void move_destination(
    int direction
)
{
    if (g.move_count <= 0)
        return;

    g.move_selected +=
        direction > 0
        ? 1
        : -1;

    g.move_selected =
        constrain(
            g.move_selected,
            0,
            g.move_count - 1
        );

    if (
        g.move_selected <
        g.move_first_visible
    )
    {
        g.move_first_visible =
            g.move_selected;
    }

    if (
        g.move_selected >=
        g.move_first_visible +
        VISIBLE_ROWS
    )
    {
        g.move_first_visible =
            g.move_selected -
            VISIBLE_ROWS + 1;
    }

    changed();
}

bool execute_move()
{
    if (
        g.move_count <= 0 ||
        g.move_selected < 0 ||
        g.move_selected >= g.move_count
    )
    {
        return false;
    }

    const String destination =
        g.move_paths[
            g.move_selected
        ];

    const String new_path =
        join_path(
            destination,
            g.detail_name
        );

    if (SD.exists(new_path))
    {
        g.move_status = "DEST EXISTS";
        changed();
        return false;
    }

    if (
        !SD.rename(
            g.detail_path,
            new_path
        )
    )
    {
        g.move_status = "MOVE FAILED";
        changed();
        return false;
    }

    g.move_status = "MOVED";
    load_directory(g.current_path);
    return true;
}

bool delete_selected_detail()
{
    if (!g.delete_armed)
    {
        g.delete_armed = true;
        g.status = "PRESS DELETE AGAIN";
        changed();
        return false;
    }

    bool ok = false;

    if (g.detail_is_directory)
        ok = SD.rmdir(g.detail_path);
    else
        ok = SD.remove(g.detail_path);

    if (!ok)
    {
        g.status = "DELETE FAILED";
        g.delete_armed = false;
        changed();
        return false;
    }

    g.status = "DELETED";
    load_directory(g.current_path);
    return true;
}

bool open_viewer()
{
    g.viewer_loaded =
        arepo::images::load_file_preview(
            g.detail_path.c_str()
        );

    changed();
    return g.viewer_loaded;
}

void close_viewer()
{
    g.viewer_loaded = false;
    changed();
}

void start_share()
{
    g.share_active = true;
    g.share_uploading = false;
    g.share_upload_ok = false;
    g.share_received = 0;
    g.share_total = 0;
    g.share_percent = 0;
    g.share_file = "";
    g.share_saved_path = "";
    g.share_saved_to_images = false;

    const uint32_t pin =
        1000U +
        (
            esp_random() %
            9000U
        );

    g.share_pin =
        String(pin);

    if (
        WiFi.status() == WL_CONNECTED &&
        arepo::storage::ready()
    )
    {
        if (!share_server_started)
        {
            share_server.begin();
            share_server_started = true;
        }
        g.share_status = "READY";
        Serial.print("[FILES] Share ready before BLE response: http://");
        Serial.print(WiFi.localIP());
        Serial.println(":82");
    }
    else
    {
        g.share_status = "NO WI-FI/SD";
    }

    changed();
}

void stop_share()
{
    cleanup_share_temp();

    g.share_active = false;
    g.share_uploading = false;
    g.share_upload_ok = false;
    g.share_pin = "";
    g.share_status = "OFF";
    changed();
}

const char* rename_key_label(
    int index
)
{
    static char character[2] =
    {
        '\0',
        '\0'
    };

    if (
        index >= 0 &&
        index < 38
    )
    {
        character[0] =
            RENAME_CHARS[index];

        character[1] = '\0';
        return character;
    }

    if (index == 38)
        return "DEL";

    if (index == 39)
        return "OK";

    return "";
}

bool is_image_name(
    const String& name
)
{
    String lower = name;
    lower.toLowerCase();

    return
        lower.endsWith(".png") ||
        lower.endsWith(".jpg") ||
        lower.endsWith(".jpeg");
}

} // namespace arepo::files
