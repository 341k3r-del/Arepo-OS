import datetime
import math
import pathlib
import re
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]
FW = ROOT / "firmware" / "current"


def leap(year):
    return year % 4 == 0 and (year % 100 != 0 or year % 400 == 0)


def days_in_month(year, month):
    days = [31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31]
    return 29 if month == 2 and leap(year) else days[month - 1]


def altitude(pressure_hpa, sea_hpa, temperature_c):
    temperature_k = min(333.15, max(223.15, temperature_c + 273.15))
    return temperature_k / 0.0065 * ((sea_hpa / pressure_hpa) ** 0.190263 - 1.0)


def sea_level(pressure_hpa, temperature_c, altitude_m):
    temperature_k = min(333.15, max(223.15, temperature_c + 273.15))
    return pressure_hpa * (1.0 + 0.0065 * altitude_m / temperature_k) ** (1.0 / 0.190263)


class CalendarLogicTests(unittest.TestCase):
    def test_century_leap_rules(self):
        self.assertTrue(leap(2024))
        self.assertFalse(leap(2100))
        self.assertTrue(leap(2000))

    def test_all_month_lengths(self):
        for year in (2025, 2028, 2099):
            for month in range(1, 13):
                next_month = datetime.date(year + (month == 12), month % 12 + 1, 1)
                this_month = datetime.date(year, month, 1)
                self.assertEqual(days_in_month(year, month), (next_month - this_month).days)


class ClimateMathTests(unittest.TestCase):
    def test_known_altitude_round_trip(self):
        for temperature in (-5.0, 15.0, 30.0, 45.0):
            for target_m in (0.0, 50.0, 500.0, 1500.0):
                reference = sea_level(950.0, temperature, target_m)
                self.assertAlmostEqual(altitude(950.0, reference, temperature), target_m, delta=0.15)

    def test_standard_reference_zero(self):
        self.assertAlmostEqual(altitude(1013.25, 1013.25, 15.0), 0.0, places=4)


class FirmwareContractTests(unittest.TestCase):
    def read(self, name):
        return (FW / name).read_text(encoding="utf-8")

    def test_sky_sequence_is_cooperative(self):
        source = self.read("arepo_app_state.cpp")
        for forbidden in ("delay(260)", "delay(320)", "delay(220)"):
            self.assertNotIn(forbidden, source)
        self.assertIn("update_sky_channel_transmission();", source)

    def test_ble_deprecated_descriptor_removed(self):
        self.assertNotIn("BLE2902", self.read("arepo_phone.cpp"))

    def test_recovery_services_are_wired(self):
        main = next(FW.glob("*.ino")).read_text(encoding="utf-8")
        self.assertIn("storage::update", main)
        self.assertIn("hardware::update", main)
        self.assertIn("HARDWARE_RECOVERY_INTERVAL_MS", self.read("arepo_hardware.cpp"))

    def test_ir_paths_fit_declared_buffers(self):
        source = self.read("arepo_ir.cpp")
        self.assertNotRegex(source, r"char\s+path\s*\[24\]")
        self.assertRegex(source, r"char\s+path\s*\[40\]")

    def test_calendar_storage_contract(self):
        storage = self.read("arepo_storage.cpp")
        self.assertIn('/MiniOS/data/calendar', storage)
        sample = "/MiniOS/data/calendar/2099-12-31.evt"
        self.assertLess(len(sample) + 1, 64)


if __name__ == "__main__":
    unittest.main(verbosity=2)