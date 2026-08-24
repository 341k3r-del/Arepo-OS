AREPO OS R5.1 — WIFI MACFULL1

BASE:
ArepoOS_R5_1_WIFI_DB1 / AN3 UI

OBJECTIVE:
Use the complete public IEEE MAC assignment registries on SD instead of
manually adding a few OUIs at a time.

FIRMWARE CHANGE — ISOLATED:
Only:
  arepo_wifi_vendor.cpp
  arepo_wifi_vendor.h

UNCHANGED:
- Wi-Fi Analyzer UI / AN3 anti-flicker redraw
- arepo_wifi.cpp / arepo_wifi.h
- Wi-Fi connection / auto reconnect / NVS
- Home
- Phone Link
- Media
- Inbox
- Clock
- Files / Receive Files
- HID Mouse
- IR
- System
- touch / navigation
- display / MADCTL
- pinning
- Flash / PSRAM / partition configuration

FULL DATABASE ARCHITECTURE:
SD path:
  /MiniOS/data/macdb/

The database is split into buckets by the first MAC byte:
  00.txt
  04.txt
  08.txt
  ...
  FC.txt

Each line:
  bits|prefix|vendor|registry

Example:
  24|00223F|NETGEAR|MA-L
  28|AABBCCD|Example Vendor|MA-M
  36|AABBCCDDE|Example Vendor|MA-S

Lookup precedence:
  36-bit > 28-bit > 24-bit

Only one bucket file is opened per AP Details lookup, so the ESP32 does not
scan a multi-megabyte global CSV.

OFFICIAL DATABASE UPDATE:
Windows:
  TOOLS\Atualizar_Base_MAC_COMPLETA.cmd

The updater downloads:
- IEEE MA-L
- IEEE MA-M
- IEEE MA-S
- IEEE IAB
- IEEE CID

and rebuilds:
  SD_ASSETS\MiniOS\data\macdb\

Then copy/merge:
  SD_ASSETS\MiniOS\data\
to:
  /MiniOS/data/

OPTIONAL DIRECT COPY TO SD:
PowerShell example:
  powershell -ExecutionPolicy Bypass -File .\TOOLS\Atualizar_Base_MAC_COMPLETA.ps1 -SdRoot E:

Replace E: with the actual SD drive letter.

PYTHON ALTERNATIVE:
  python .\TOOLS\atualizar_base_mac.py

IMPORTANT ABOUT LOCAL/RANDOM:
A locally administered/randomized BSSID intentionally does not contain a
trustworthy hardware-vendor OUI. The firmware therefore keeps:
  VENDOR = LOCAL / RANDOM
For those addresses, Brand Hint may still identify a family from the SSID.

BACKWARD COMPATIBILITY:
If /MiniOS/data/macdb/XX.txt is unavailable:
1. legacy /MiniOS/data/oui_br.csv is tried
2. tiny firmware fallback is tried

The ZIP ships with a SEED macdb generated from the current curated oui_br.csv.
Run the updater once to replace the seed with the complete current IEEE base.
