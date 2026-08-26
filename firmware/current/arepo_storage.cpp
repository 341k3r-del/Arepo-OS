#include "arepo_storage.h"

#include <Arduino.h>
#include <FS.h>
#include <SD.h>
#include <SPI.h>
#include <string.h>

#include "arepo_board.h"
#include "arepo_spi.h"

namespace
{

arepo::storage::State g_state;

// Keep the validated 16 MHz path first. Repeated/fallback attempts are only
// used if the card does not answer after another shared-SPI peripheral ran.
constexpr uint32_t SD_MOUNT_FREQUENCIES[] =
{
    16000000UL,
    16000000UL,
    8000000UL,
    4000000UL
};

// Temporary file is deliberately outside /MiniOS.
// It is deleted immediately after verification.
constexpr const char* SD_TEST_FILE =
    "/arepo_sd_test.tmp";

constexpr uint32_t SD_HEALTH_INTERVAL_MS = 15000UL;
constexpr uint32_t SD_RETRY_INTERVAL_MS = 30000UL;

void set_result(
    arepo::storage::Status status,
    const char* text
)
{
    g_state.status = status;

    strncpy(
        g_state.last_result,
        text,
        sizeof(g_state.last_result) - 1
    );

    g_state.last_result[
        sizeof(g_state.last_result) - 1
    ] = '\0';
}

void reset_capacity()
{
    g_state.card_type = 0;
    g_state.card_size_bytes = 0;
    g_state.total_bytes = 0;
    g_state.used_bytes = 0;
}

void deselect_shared_spi_devices()
{
    digitalWrite(arepo::board::TFT_CS, HIGH);
    digitalWrite(arepo::board::TOUCH_CS, HIGH);
    digitalWrite(arepo::board::SD_CS, HIGH);

    pinMode(arepo::board::TFT_CS, OUTPUT);
    pinMode(arepo::board::TOUCH_CS, OUTPUT);
    pinMode(arepo::board::SD_CS, OUTPUT);

    digitalWrite(arepo::board::TFT_CS, HIGH);
    digitalWrite(arepo::board::TOUCH_CS, HIGH);
    digitalWrite(arepo::board::SD_CS, HIGH);

    delay(2);
}

bool mount_card_at(uint32_t frequency)
{
    ++g_state.mount_attempts;

    g_state.read_write_ok = false;
    g_state.structure_ready = false;

    deselect_shared_spi_devices();

    // SD.end() is idempotent in Arduino-ESP32 3.3.11 and also cleans a
    // partially initialized card driver before the next attempt.
    SD.end();
    g_state.mounted = false;

    if (!arepo::spi_bus::reset())
    {
        set_result(
            arepo::storage::Status::MountFailed,
            "SPI RESET FAILED"
        );
        return false;
    }

    Serial.print("[STORAGE] Mount attempt #");
    Serial.print(g_state.mount_attempts);
    Serial.print(" @ ");
    Serial.print(frequency / 1000000UL);
    Serial.println(" MHz");

    bool mounted =
        SD.begin(
            arepo::board::SD_CS,
            arepo::spi_bus::instance(),
            frequency
        );

    if (!mounted)
    {
        g_state.mounted = false;
        reset_capacity();

        set_result(
            arepo::storage::Status::MountFailed,
            "MOUNT FAILED / NO CARD?"
        );

        Serial.println(
            "[STORAGE] SD.begin failed. Boot continues."
        );

        return false;
    }

    const uint8_t type =
        SD.cardType();

    if (type == CARD_NONE)
    {
        SD.end();

        g_state.mounted = false;
        reset_capacity();

        set_result(
            arepo::storage::Status::NoCard,
            "NO CARD"
        );

        Serial.println(
            "[STORAGE] No card detected. Boot continues."
        );

        return false;
    }

    g_state.mounted = true;
    g_state.card_type = type;

    g_state.card_size_bytes =
        SD.cardSize();

    g_state.total_bytes =
        SD.totalBytes();

    g_state.used_bytes =
        SD.usedBytes();

    set_result(
        arepo::storage::Status::Mounted,
        "MOUNTED"
    );

    Serial.println("[STORAGE] Card mounted.");

    return true;
}

bool mount_card()
{
    for (const uint32_t frequency : SD_MOUNT_FREQUENCIES)
    {
        if (mount_card_at(frequency))
            return true;

        delay(100);
    }

    Serial.println(
        "[STORAGE] All mount recovery attempts failed."
    );
    return false;
}

bool card_access_healthy()
{
    if (
        !g_state.mounted ||
        SD.cardType() == CARD_NONE
    )
    {
        return false;
    }

    File root =
        SD.open("/", FILE_READ);

    const bool healthy =
        root &&
        root.isDirectory();

    if (root)
        root.close();

    return healthy;
}

bool run_read_write_test()
{
    if (!g_state.mounted)
        return false;

    constexpr const char test_data[] =
        "AREPO_SD_GPIO21_OK";

    if (SD.exists(SD_TEST_FILE))
        SD.remove(SD_TEST_FILE);

    File file =
        SD.open(
            SD_TEST_FILE,
            FILE_WRITE
        );

    if (!file)
    {
        set_result(
            arepo::storage::Status::ReadWriteFailed,
            "WRITE OPEN FAIL"
        );
        return false;
    }

    const size_t written =
        file.print(test_data);

    file.close();

    if (written != strlen(test_data))
    {
        SD.remove(SD_TEST_FILE);

        set_result(
            arepo::storage::Status::ReadWriteFailed,
            "WRITE FAIL"
        );

        return false;
    }

    file =
        SD.open(
            SD_TEST_FILE,
            FILE_READ
        );

    if (!file)
    {
        SD.remove(SD_TEST_FILE);

        set_result(
            arepo::storage::Status::ReadWriteFailed,
            "READ OPEN FAIL"
        );

        return false;
    }

    const String read_back =
        file.readString();

    file.close();

    const bool ok =
        read_back == test_data;

    // Validation file must not remain on the user's card.
    SD.remove(SD_TEST_FILE);

    if (!ok)
    {
        set_result(
            arepo::storage::Status::ReadWriteFailed,
            "READ VERIFY FAIL"
        );
    }

    return ok;
}

bool create_folder_if_missing(
    const char* path
)
{
    if (SD.exists(path))
        return true;

    Serial.print("[STORAGE] mkdir ");
    Serial.println(path);

    return SD.mkdir(path);
}

bool prepare_storage_structure()
{
    if (!g_state.mounted)
        return false;

    // Physical directory names intentionally remain compatible with
    // the golden R5.1 so future assets and file migration do not break.
    const char* folders[] =
    {
        "/MiniOS",
        "/MiniOS/assets",
        "/MiniOS/assets/icons",
        "/MiniOS/assets/music",
        "/MiniOS/config",
        "/MiniOS/config/thumbs",
        "/MiniOS/data",
        "/MiniOS/data/clima",
        "/MiniOS/data/calendar",
        "/MiniOS/downloads",
        "/MiniOS/images",
        "/MiniOS/logs",
        "/MiniOS/macros",
        "/MiniOS/uploads",
        "/MiniOS/wallpapers"
    };

    constexpr size_t folder_count =
        sizeof(folders) /
        sizeof(folders[0]);

    for (size_t i = 0; i < folder_count; ++i)
    {
        if (!create_folder_if_missing(folders[i]))
        {
            set_result(
                arepo::storage::Status::ReadWriteFailed,
                "DIRECTORY CREATE FAIL"
            );

            return false;
        }
    }

    // Preserve the old README if it already exists.
    // Otherwise write an Arepo-aware descriptor once.
    if (!SD.exists("/MiniOS/README.TXT"))
    {
        File readme =
            SD.open(
                "/MiniOS/README.TXT",
                FILE_WRITE
            );

        if (!readme)
        {
            set_result(
                arepo::storage::Status::ReadWriteFailed,
                "README CREATE FAIL"
            );

            return false;
        }

        readme.println("Arepo OS Storage");
        readme.println(
            "Golden-compatible /MiniOS storage layout"
        );
        readme.println(
            "SD_CS=GPIO21 SCK=12 MOSI=11 MISO=14"
        );
        readme.println();
        readme.println("Folders:");
        readme.println(
            "assets      - icons, music art and future assets"
        );
        readme.println(
            "config      - settings and thumbnails"
        );
        readme.println(
            "data        - application data"
        );
        readme.println(
            "downloads   - downloaded files"
        );
        readme.println(
            "images      - received images"
        );
        readme.println(
            "logs        - logs/history"
        );
        readme.println(
            "macros      - HID macros"
        );
        readme.println(
            "uploads     - received files"
        );
        readme.println(
            "wallpapers  - wallpapers"
        );

        readme.close();
    }

    return true;
}

void refresh_capacity()
{
    if (!g_state.mounted)
    {
        reset_capacity();
        return;
    }

    g_state.card_type =
        SD.cardType();

    g_state.card_size_bytes =
        SD.cardSize();

    g_state.total_bytes =
        SD.totalBytes();

    g_state.used_bytes =
        SD.usedBytes();
}

} // namespace

namespace arepo::storage
{

void begin()
{
    Serial.println(
        "[STORAGE] Optional storage service starting..."
    );

    // A failed mount is an accepted degraded boot state.
    retest();
}

void update(bool bus_idle)
{
    if (!bus_idle)
        return;

    const uint32_t now = millis();

    if (ready())
    {
        if (now - g_state.last_check_ms < SD_HEALTH_INTERVAL_MS)
            return;

        g_state.last_check_ms = now;
        if (card_access_healthy())
        {
            g_state.last_ok_ms = now;
            return;
        }

        ++g_state.runtime_failures;
        SD.end();
        g_state.mounted = false;
        g_state.read_write_ok = false;
        g_state.structure_ready = false;
        reset_capacity();
        set_result(Status::MountFailed, "RUNTIME ACCESS LOST");
        g_state.next_retry_ms = now + 1000UL;
        Serial.println("[STORAGE] Runtime access lost; automatic recovery scheduled.");
        return;
    }

    if (static_cast<int32_t>(now - g_state.next_retry_ms) < 0)
        return;

    g_state.next_retry_ms = now + SD_RETRY_INTERVAL_MS;
    retest();
}

bool retest()
{
    const bool recovering = g_state.mount_failures > 0 || g_state.runtime_failures > 0;
    // Only call SD.end() when our state says it is mounted.
    // This keeps retries explicit and avoids touching unrelated SPI users.
    if (g_state.mounted)
    {
        SD.end();
        g_state.mounted = false;
        delay(20);
    }

    g_state.read_write_ok = false;
    g_state.structure_ready = false;

    if (!mount_card())
    {
        ++g_state.mount_failures;
        g_state.next_retry_ms = millis() + SD_RETRY_INTERVAL_MS;
        return false;
    }

    if (!card_access_healthy())
    {
        set_result(
            Status::MountFailed,
            "ROOT ACCESS FAIL"
        );

        return false;
    }

    g_state.read_write_ok =
        run_read_write_test();

    if (!g_state.read_write_ok)
        return false;

    g_state.structure_ready =
        prepare_storage_structure();

    if (!g_state.structure_ready)
        return false;

    refresh_capacity();

    set_result(
        Status::Ready,
        "R/W PASS + STORAGE READY"
    );

    g_state.last_ok_ms = millis();
    g_state.last_check_ms = g_state.last_ok_ms;
    g_state.next_retry_ms = 0;
    if (recovering)
        ++g_state.recoveries;

    Serial.println(
        "[STORAGE] R/W PASS + STORAGE READY"
    );

    return true;
}

bool append_climate_history(
    const char* date_key,
    const char* csv_line
)
{
    if (
        !ready() ||
        date_key == nullptr ||
        date_key[0] == '\0' ||
        csv_line == nullptr ||
        csv_line[0] == '\0'
    )
    {
        return false;
    }

    constexpr const char* climate_dir =
        "/MiniOS/data/clima";

    if (
        !SD.exists(climate_dir) &&
        !SD.mkdir(climate_dir)
    )
    {
        return false;
    }

    char path[72];
    snprintf(
        path,
        sizeof(path),
        "%s/%s.csv",
        climate_dir,
        date_key
    );

    const bool write_header = !SD.exists(path);
    File file = SD.open(path, FILE_APPEND);

    if (!file)
        return false;

    if (write_header)
    {
        file.println(
            "hora,modo,temp_c,pressao_hpa,referencia_hpa,"
            "altitude_m,variacao_m,min_5m,max_5m"
        );
    }

    const size_t written = file.println(csv_line);
    file.flush();
    file.close();
    return written > 0;
}

void calendar_event_path(char* out, size_t out_size, int year, int month, int day)
{
    snprintf(out, out_size, "/MiniOS/data/calendar/%04d-%02d-%02d.evt", year, month, day);
}

bool calendar_event_exists(int year, int month, int day)
{
    if (!ready() || year < 2024 || year > 2099 || month < 1 || month > 12 || day < 1 || day > 31)
        return false;
    char path[64];
    calendar_event_path(path, sizeof(path), year, month, day);
    return SD.exists(path);
}

bool toggle_calendar_event(int year, int month, int day)
{
    if (!ready())
        return false;
    constexpr const char* directory = "/MiniOS/data/calendar";
    if (!SD.exists(directory) && !SD.mkdir(directory))
    {
        ++g_state.write_failures;
        return false;
    }
    char path[64];
    calendar_event_path(path, sizeof(path), year, month, day);
    if (SD.exists(path))
    {
        const bool removed = SD.remove(path);
        if (!removed) ++g_state.write_failures;
        else g_state.last_ok_ms = millis();
        return removed;
    }
    File file = SD.open(path, FILE_WRITE);
    if (!file)
    {
        ++g_state.write_failures;
        return false;
    }
    const size_t written = file.println("AREPO CALENDAR REMINDER");
    file.close();
    if (written == 0) ++g_state.write_failures;
    else g_state.last_ok_ms = millis();
    return written > 0;
}
void close()
{
    if (g_state.mounted)
        SD.end();

    g_state.mounted = false;
    g_state.read_write_ok = false;
    g_state.structure_ready = false;

    reset_capacity();

    set_result(
        Status::NotChecked,
        "CLOSED"
    );
}

const State& state()
{
    return g_state;
}

bool ready()
{
    return
        g_state.mounted &&
        g_state.read_write_ok &&
        g_state.structure_ready &&
        g_state.status == Status::Ready;
}

const char* status_text()
{
    switch (g_state.status)
    {
        case Status::NoCard:
            return "NO CARD";

        case Status::MountFailed:
            return "MOUNT FAILED";

        case Status::Mounted:
            return "MOUNTED";

        case Status::ReadWriteFailed:
            return "R/W FAILED";

        case Status::Ready:
            return "READY";

        default:
            return "NOT CHECKED";
    }
}

const char* card_type_text()
{
    if (!g_state.mounted)
        return "NONE";

    switch (g_state.card_type)
    {
        case CARD_MMC:
            return "MMC";

        case CARD_SD:
            return "SDSC";

        case CARD_SDHC:
            return "SDHC/SDXC";

        default:
            return "UNKNOWN";
    }
}

} // namespace arepo::storage
