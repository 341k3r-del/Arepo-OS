#include "arepo_wifi_vendor.h"

#include <Arduino.h>
#include <FS.h>
#include <SD.h>

#include "arepo_storage.h"

namespace
{

constexpr const char* LEGACY_OUI_FILE =
    "/MiniOS/data/oui_br.csv";

constexpr const char* BRAND_FILE =
    "/MiniOS/data/router_br.csv";

constexpr const char* MACDB_DIR =
    "/MiniOS/data/macdb";

String trim_copy(
    String text
)
{
    text.trim();
    return text;
}

String upper_copy(
    String text
)
{
    text.toUpperCase();
    return text;
}

String normalize_hex(
    const String& input,
    size_t max_digits
)
{
    String out = "";
    out.reserve(max_digits);

    for (
        size_t i = 0;
        i < input.length() &&
        out.length() < max_digits;
        ++i
    )
    {
        const char c = input[i];

        if (
            (c >= '0' && c <= '9') ||
            (c >= 'a' && c <= 'f') ||
            (c >= 'A' && c <= 'F')
        )
        {
            out += c;
        }
    }

    out.toUpperCase();

    return out;
}

String normalize_mac48(
    const String& bssid
)
{
    return normalize_hex(
        bssid,
        12
    );
}

[[maybe_unused]] String normalize_oui24(
    const String& bssid
)
{
    return normalize_hex(
        bssid,
        6
    );
}

String normalize_prefix(
    const String& text
)
{
    return normalize_hex(
        text,
        12
    );
}

bool split_csv_2(
    String line,
    String& a,
    String& b
)
{
    line.trim();

    if (
        line.length() == 0 ||
        line[0] == '#'
    )
    {
        return false;
    }

    const int comma =
        line.indexOf(',');

    if (comma <= 0)
        return false;

    a =
        trim_copy(
            line.substring(
                0,
                comma
            )
        );

    b =
        trim_copy(
            line.substring(
                comma + 1
            )
        );

    return
        a.length() > 0 &&
        b.length() > 0;
}

bool split_bucket_line(
    String line,
    int& bits,
    String& prefix,
    String& vendor
)
{
    line.trim();

    if (
        line.length() == 0 ||
        line[0] == '#'
    )
    {
        return false;
    }

    const int p1 =
        line.indexOf('|');

    if (p1 <= 0)
        return false;

    const int p2 =
        line.indexOf(
            '|',
            p1 + 1
        );

    if (p2 <= p1 + 1)
        return false;

    const int p3 =
        line.indexOf(
            '|',
            p2 + 1
        );

    bits =
        line.substring(
            0,
            p1
        ).toInt();

    prefix =
        normalize_prefix(
            line.substring(
                p1 + 1,
                p2
            )
        );

    vendor =
        trim_copy(
            p3 > p2
            ? line.substring(
                p2 + 1,
                p3
            )
            : line.substring(
                p2 + 1
            )
        );

    if (
        bits != 24 &&
        bits != 28 &&
        bits != 36
    )
    {
        return false;
    }

    const int required_nibbles =
        bits / 4;

    return
        prefix.length() ==
            required_nibbles &&
        vendor.length() > 0;
}

String lookup_full_sd(
    const String& mac48
)
{
    if (
        !arepo::storage::ready() ||
        mac48.length() != 12
    )
    {
        return "";
    }

    char path[48];

    snprintf(
        path,
        sizeof(path),
        "%s/%c%c.txt",
        MACDB_DIR,
        mac48[0],
        mac48[1]
    );

    File file =
        SD.open(
            path,
            FILE_READ
        );

    if (!file)
        return "";

    String best_vendor = "";
    int best_bits = 0;

    while (file.available())
    {
        String line =
            file.readStringUntil('\n');

        int bits = 0;
        String prefix;
        String vendor;

        if (
            !split_bucket_line(
                line,
                bits,
                prefix,
                vendor
            )
        )
        {
            continue;
        }

        if (bits <= best_bits)
            continue;

        const int nibbles =
            bits / 4;

        if (
            mac48.startsWith(
                prefix.substring(
                    0,
                    nibbles
                )
            )
        )
        {
            best_vendor =
                vendor;

            best_bits =
                bits;

            // 36-bit MA-S/IAB is the most specific registry
            // used by this database, so no better match is possible.
            if (best_bits == 36)
                break;
        }
    }

    file.close();

    return best_vendor;
}

String lookup_legacy_oui_sd(
    const String& normalized_oui
)
{
    if (
        !arepo::storage::ready() ||
        normalized_oui.length() != 6
    )
    {
        return "";
    }

    File file =
        SD.open(
            LEGACY_OUI_FILE,
            FILE_READ
        );

    if (!file)
        return "";

    String vendor = "";

    while (file.available())
    {
        String line =
            file.readStringUntil('\n');

        String prefix;
        String name;

        if (
            !split_csv_2(
                line,
                prefix,
                name
            )
        )
        {
            continue;
        }

        if (
            normalize_prefix(prefix) ==
            normalized_oui
        )
        {
            vendor = name;
            break;
        }
    }

    file.close();

    return vendor;
}

String lookup_brand_sd(
    const String& ssid
)
{
    if (
        !arepo::storage::ready() ||
        ssid.length() == 0
    )
    {
        return "";
    }

    File file =
        SD.open(
            BRAND_FILE,
            FILE_READ
        );

    if (!file)
        return "";

    const String target =
        upper_copy(ssid);

    String brand = "";

    while (file.available())
    {
        String line =
            file.readStringUntil('\n');

        String prefix;
        String name;

        if (
            !split_csv_2(
                line,
                prefix,
                name
            )
        )
        {
            continue;
        }

        prefix =
            upper_copy(prefix);

        if (
            prefix.length() > 0 &&
            target.startsWith(prefix)
        )
        {
            brand = name;
            break;
        }
    }

    file.close();

    return brand;
}

struct FallbackOui
{
    const char* prefix;
    const char* vendor;
};

// Tiny degraded-mode fallback only.
// The complete database belongs on SD.
constexpr FallbackOui FALLBACK[] =
{
    {"240AC4", "Espressif"},
    {"30AEA4", "Espressif"},
    {"7CDFA1", "Espressif"},
    {"3C71BF", "Espressif"},

    {"68DDB7", "TP-Link"},
    {"50C7BF", "TP-Link"},
    {"E848B8", "TP-Link"},
    {"A842A1", "TP-Link"},

    {"00223F", "NETGEAR"},
    {"54BAD9", "Intelbras"},
    {"48D682", "ZTE"},
    {"18DED7", "Huawei"},

    {"24A43C", "Ubiquiti"},
    {"CC2DE0", "MikroTik"},
    {"E00630", "Huawei"},
    {"640980", "Xiaomi"},
    {"1C7EE5", "D-Link"},
    {"AC9E17", "ASUS"},
    {"A040A0", "NETGEAR"},
    {"001B54", "Cisco"},
    {"3C970E", "Intel"}
};

String lookup_fallback(
    const String& normalized_oui
)
{
    for (
        const auto& entry :
        FALLBACK
    )
    {
        if (
            normalized_oui ==
            entry.prefix
        )
        {
            return
                String(
                    entry.vendor
                );
        }
    }

    return "";
}

} // namespace

namespace arepo::wifi_vendor
{

Result lookup(
    const String& bssid,
    const String& ssid
)
{
    Result result;

    const String mac48 =
        normalize_mac48(
            bssid
        );

    if (mac48.length() != 12)
        return result;

    const String oui24 =
        mac48.substring(
            0,
            6
        );

    const uint8_t first =
        static_cast<uint8_t>(
            strtoul(
                mac48.substring(
                    0,
                    2
                ).c_str(),
                nullptr,
                16
            )
        );

    // A locally administered/randomized BSSID does not carry a
    // trustworthy hardware-vendor OUI. Do not fabricate a vendor.
    if ((first & 0x02) != 0)
    {
        result.vendor =
            "LOCAL / RANDOM";
    }
    else
    {
        // Complete partitioned SD database first.
        const String full =
            lookup_full_sd(
                mac48
            );

        if (full.length() > 0)
        {
            result.vendor =
                full;

            result.vendor_from_sd =
                true;
        }
        else
        {
            // Backward-compatible legacy 24-bit CSV.
            const String legacy =
                lookup_legacy_oui_sd(
                    oui24
                );

            if (legacy.length() > 0)
            {
                result.vendor =
                    legacy;

                result.vendor_from_sd =
                    true;
            }
            else
            {
                const String fallback =
                    lookup_fallback(
                        oui24
                    );

                if (fallback.length() > 0)
                    result.vendor = fallback;
            }
        }
    }

    const String brand =
        lookup_brand_sd(
            ssid
        );

    if (brand.length() > 0)
    {
        result.brand_hint =
            brand;

        result.brand_from_sd =
            true;
    }

    return result;
}

} // namespace arepo::wifi_vendor
