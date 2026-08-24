#pragma once

#include <Arduino.h>

namespace arepo::wifi_vendor
{

struct Result
{
    String vendor = "UNKNOWN";
    String brand_hint = "";
    bool vendor_from_sd = false;
    bool brand_from_sd = false;
};

// Lookup precedence:
// 1) /MiniOS/data/macdb/XX.txt complete bucket database (36/28/24 bit)
// 2) legacy /MiniOS/data/oui_br.csv
// 3) tiny firmware fallback table
//
// Locally administered/randomized addresses deliberately remain
// "LOCAL / RANDOM" because their prefix is not a reliable hardware OUI.
Result lookup(
    const String& bssid,
    const String& ssid
);

} // namespace arepo::wifi_vendor
