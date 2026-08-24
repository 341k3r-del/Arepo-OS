#include "arepo_music.h"

#include <Arduino.h>
#include <FS.h>
#include <SD.h>
#include <WebServer.h>
#include <WiFi.h>

#include "arepo_images.h"
#include "arepo_phone.h"
#include "arepo_hid.h"
#include "arepo_storage.h"

namespace
{

arepo::music::State g_state;

WebServer server(81);

bool routes_configured = false;
File upload_file;

bool deferred_status_pending = false;
uint32_t deferred_status_at_ms = 0;

bool media_status_waiting = false;
uint32_t media_status_request_ms = 0;
int media_status_retry_count = 0;

bool track_change_expected = false;
String track_before_command = "";
String artist_before_command = "";
String album_before_command = "";

constexpr uint32_t MEDIA_METADATA_DEFER_MS = 250UL;
constexpr uint32_t MEDIA_STATUS_RETRY_MS = 700UL;
constexpr int MEDIA_STATUS_MAX_RETRIES = 2;

constexpr const char* MUSIC_DIR =
    "/MiniOS/assets/music";

constexpr const char* CURRENT_PATH =
    "/MiniOS/assets/music/album_current.png";

constexpr const char* TEMP_PATH =
    "/MiniOS/assets/music/.album_current.part";

constexpr const char* BACKUP_PATH =
    "/MiniOS/assets/music/.album_current.bak";

bool valid_png_signature(
    const char* path
)
{
    if (
        !arepo::storage::ready() ||
        !SD.exists(path)
    )
    {
        return false;
    }

    File f =
        SD.open(path, FILE_READ);

    if (!f)
        return false;

    uint8_t sig[8] = {};

    const size_t n =
        f.read(sig, sizeof(sig));

    f.close();

    static const uint8_t expected[8] =
    {
        0x89, 0x50, 0x4E, 0x47,
        0x0D, 0x0A, 0x1A, 0x0A
    };

    return
        n == sizeof(sig) &&
        memcmp(
            sig,
            expected,
            sizeof(sig)
        ) == 0;
}

void cleanup_temp()
{
    if (upload_file)
        upload_file.close();

    if (
        arepo::storage::ready() &&
        SD.exists(TEMP_PATH)
    )
    {
        SD.remove(TEMP_PATH);
    }
}

void handle_upload()
{
    HTTPUpload& upload =
        server.upload();

    if (upload.status == UPLOAD_FILE_START)
    {
        cleanup_temp();

        g_state.last_upload_ok =
            arepo::storage::ready();

        g_state.last_upload_bytes = 0;

        if (!g_state.last_upload_ok)
            return;

        if (!SD.exists(MUSIC_DIR))
            SD.mkdir(MUSIC_DIR);

        upload_file =
            SD.open(
                TEMP_PATH,
                FILE_WRITE
            );

        g_state.last_upload_ok =
            static_cast<bool>(
                upload_file
            );
    }
    else if (
        upload.status ==
        UPLOAD_FILE_WRITE
    )
    {
        if (
            g_state.last_upload_ok &&
            upload_file
        )
        {
            const size_t written =
                upload_file.write(
                    upload.buf,
                    upload.currentSize
                );

            if (
                written !=
                upload.currentSize
            )
            {
                g_state.last_upload_ok =
                    false;
            }

            g_state.last_upload_bytes +=
                written;
        }
    }
    else if (
        upload.status ==
        UPLOAD_FILE_END
    )
    {
        if (upload_file)
            upload_file.close();

        if (
            g_state.last_upload_ok &&
            valid_png_signature(TEMP_PATH)
        )
        {
            if (SD.exists(BACKUP_PATH))
                SD.remove(BACKUP_PATH);

            const bool had_current =
                SD.exists(CURRENT_PATH);

            if (had_current)
            {
                g_state.last_upload_ok =
                    SD.rename(
                        CURRENT_PATH,
                        BACKUP_PATH
                    );
            }

            if (g_state.last_upload_ok)
            {
                g_state.last_upload_ok =
                    SD.rename(
                        TEMP_PATH,
                        CURRENT_PATH
                    );
            }

            if (
                g_state.last_upload_ok &&
                arepo::images::load_music_album()
            )
            {
                if (SD.exists(BACKUP_PATH))
                    SD.remove(BACKUP_PATH);

                ++g_state.cover_generation;

                g_state.last_status =
                    "COVER OK";

                Serial.print(
                    "[MUSIC] Cover generation = "
                );

                Serial.println(
                    g_state.cover_generation
                );
            }
            else
            {
                if (SD.exists(CURRENT_PATH))
                    SD.remove(CURRENT_PATH);

                if (SD.exists(BACKUP_PATH))
                {
                    SD.rename(
                        BACKUP_PATH,
                        CURRENT_PATH
                    );
                }

                arepo::images::load_music_album();

                g_state.last_upload_ok =
                    false;

                g_state.last_status =
                    "COVER INVALID";
            }
        }
        else
        {
            g_state.last_upload_ok =
                false;

            g_state.last_status =
                "COVER ERROR";
        }

        cleanup_temp();
    }
    else if (
        upload.status ==
        UPLOAD_FILE_ABORTED
    )
    {
        g_state.last_upload_ok =
            false;

        g_state.last_status =
            "UPLOAD ABORTED";

        cleanup_temp();
    }
}

void configure_routes()
{
    if (routes_configured)
        return;

    server.on(
        "/cover",
        HTTP_POST,
        []()
        {
            server.send(
                g_state.last_upload_ok
                ? 200
                : 500,
                "text/plain",
                g_state.last_upload_ok
                ? "COVER OK"
                : "COVER ERROR"
            );
        },
        handle_upload
    );

    server.on(
        "/health",
        HTTP_GET,
        []()
        {
            server.send(
                200,
                "text/plain",
                "MINIOS MUSIC READY"
            );
        }
    );

    routes_configured = true;
}

void schedule_media_refresh(
    bool expect_track_change
)
{
    if (
        !arepo::phone::state()
            .app_active
    )
    {
        return;
    }

    const auto& phone =
        arepo::phone::state();

    deferred_status_pending = true;

    deferred_status_at_ms =
        millis() +
        MEDIA_METADATA_DEFER_MS;

    media_status_waiting = false;
    media_status_retry_count = 0;

    track_change_expected =
        expect_track_change;

    track_before_command =
        phone.track;

    artist_before_command =
        phone.artist;

    album_before_command =
        phone.album;
}

} // namespace

namespace arepo::music
{

void begin()
{
    configure_routes();

    g_state.last_status =
        "READY";
}

void update()
{
    const bool should_run =
        WiFi.status() ==
            WL_CONNECTED &&
        arepo::storage::ready();

    if (
        should_run &&
        !g_state.cover_server_active
    )
    {
        server.begin();

        g_state.cover_server_active =
            true;

        Serial.print(
            "[MUSIC] Cover server: http://"
        );

        Serial.print(WiFi.localIP());
        Serial.println(":81/cover");
    }
    else if (
        !should_run &&
        g_state.cover_server_active
    )
    {
        server.stop();

        g_state.cover_server_active =
            false;
    }

    if (g_state.cover_server_active)
        server.handleClient();

    if (
        deferred_status_pending &&
        arepo::phone::state().app_active &&
        static_cast<int32_t>(
            millis() -
            deferred_status_at_ms
        ) >= 0
    )
    {
        deferred_status_pending = false;

        arepo::phone::
            request_media_status();

        media_status_waiting = true;
        media_status_request_ms = millis();
        media_status_retry_count = 0;
    }

    if (
        media_status_waiting &&
        arepo::phone::state().app_active
    )
    {
        const auto& phone =
            arepo::phone::state();

        bool received_expected_state =
            !track_change_expected;

        if (track_change_expected)
        {
            received_expected_state =
                phone.track !=
                    track_before_command ||
                phone.artist !=
                    artist_before_command ||
                phone.album !=
                    album_before_command;
        }

        if (received_expected_state)
        {
            media_status_waiting = false;
            media_status_retry_count = 0;
            track_change_expected = false;
        }
        else if (
            millis() -
                media_status_request_ms >=
            MEDIA_STATUS_RETRY_MS
        )
        {
            if (
                media_status_retry_count <
                MEDIA_STATUS_MAX_RETRIES
            )
            {
                ++media_status_retry_count;

                media_status_request_ms =
                    millis();

                arepo::phone::
                    request_media_status();

                Serial.print(
                    "[MUSIC] MEDIA_STATUS retry "
                );

                Serial.println(
                    media_status_retry_count
                );
            }
            else
            {
                media_status_waiting = false;
                media_status_retry_count = 0;
                track_change_expected = false;
            }
        }
    }
}

const State& state()
{
    return g_state;
}

void send_previous()
{
    if (
        arepo::phone::state()
            .app_active
    )
    {
        arepo::phone::send_command(
            "MEDIA_PREVIOUS"
        );

        schedule_media_refresh(true);
        return;
    }

    arepo::hid::send_consumer_command(
        "MEDIA_PREVIOUS"
    );
}

void send_play_pause()
{
    if (
        arepo::phone::state()
            .app_active
    )
    {
        arepo::phone::send_command(
            "MEDIA_PLAY_PAUSE"
        );

        schedule_media_refresh(false);
        return;
    }

    arepo::hid::send_consumer_command(
        "MEDIA_PLAY_PAUSE"
    );
}

void send_next()
{
    if (
        arepo::phone::state()
            .app_active
    )
    {
        arepo::phone::send_command(
            "MEDIA_NEXT"
        );

        schedule_media_refresh(true);
        return;
    }

    arepo::hid::send_consumer_command(
        "MEDIA_NEXT"
    );
}

void send_volume_up()
{
    if (
        arepo::phone::state()
            .app_active
    )
    {
        arepo::phone::send_command(
            "VOLUME_UP"
        );
        return;
    }

    arepo::hid::send_consumer_command(
        "VOLUME_UP"
    );
}

void send_volume_down()
{
    if (
        arepo::phone::state()
            .app_active
    )
    {
        arepo::phone::send_command(
            "VOLUME_DOWN"
        );
        return;
    }

    arepo::hid::send_consumer_command(
        "VOLUME_DOWN"
    );
}

void request_status()
{
    arepo::phone::request_media_status();
}

} // namespace arepo::music
