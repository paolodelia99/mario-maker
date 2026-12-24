#!/usr/bin/env python3
"""Unit tests for play_game.py's pure display helpers (no Xvfb, GPU, or audio)."""

import sys
import unittest
from pathlib import Path

SCRIPTS_DIR = Path(__file__).resolve().parent
if str(SCRIPTS_DIR) not in sys.path:
    sys.path.insert(0, str(SCRIPTS_DIR))

import play_game


class NormalizeDisplayArgTests(unittest.TestCase):
    def test_none_stays_none(self):
        self.assertIsNone(play_game.normalize_display_arg(None))

    def test_empty_string_becomes_none(self):
        self.assertIsNone(play_game.normalize_display_arg(""))

    def test_whitespace_only_becomes_none(self):
        self.assertIsNone(play_game.normalize_display_arg("   "))

    def test_outer_whitespace_is_stripped(self):
        self.assertEqual(play_game.normalize_display_arg(" :91 "), ":91")

    def test_non_empty_display_is_preserved(self):
        self.assertEqual(play_game.normalize_display_arg(":0.0"), ":0.0")


class IsLiveLocalZeroDisplayTests(unittest.TestCase):
    def test_local_zero_displays_are_live_zero(self):
        for display in (":0", ":0.1", ":0.0", ":00", "localhost:0", "unix:0"):
            with self.subTest(display=display):
                self.assertTrue(play_game.is_live_local_zero_display(display))

    def test_other_local_displays_are_not_zero(self):
        for display in (":90", ":1", ":10", ":0x"):
            with self.subTest(display=display):
                self.assertFalse(play_game.is_live_local_zero_display(display))

    def test_remote_host_is_not_local_zero(self):
        for display in ("otherhost:0", "example.com:0"):
            with self.subTest(display=display):
                self.assertFalse(play_game.is_live_local_zero_display(display))

    def test_none_and_empty_are_not_live_zero(self):
        self.assertFalse(play_game.is_live_local_zero_display(None))
        self.assertFalse(play_game.is_live_local_zero_display(""))
        self.assertFalse(play_game.is_live_local_zero_display("   "))


if __name__ == "__main__":
    unittest.main()
