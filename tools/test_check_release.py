"""Tests for check_release.py on made-up files and keys.

    python -I tools/test_check_release.py
"""
import os
import sys
import tempfile
import unittest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from check_release import check  # noqa: E402

KEY = bytes(range(16))
KEYS = [KEY, KEY.hex().encode(), KEY.hex().upper().encode()]


class CheckRelease(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.stage = os.path.join(self.tmp.name, "stage")
        self.assets = os.path.join(self.tmp.name, "assets")
        os.makedirs(os.path.join(self.stage, "licenses"))
        os.makedirs(self.assets)
        self.put(self.stage, "ucc2_recomp.exe", b"MZ not a real exe")
        self.put(self.stage, "README.md", b"# readme")
        self.put(self.stage, "licenses/NOTICE", b"notice")

    def tearDown(self):
        self.tmp.cleanup()

    def put(self, folder, name, data):
        with open(os.path.join(folder, name), "wb") as f:
            f.write(data)

    def names(self):
        return [name for name, _ in check(self.stage, KEYS, self.assets)]

    def test_clean_folder_passes(self):
        self.assertEqual(self.names(), [])

    def test_no_keys_refuses(self):
        self.assertEqual(len(check(self.stage, [], self.assets)), 1)

    def test_raw_and_hex_keys_are_found(self):
        self.put(self.stage, "ucc2_recomp.exe", b"MZ" + KEY + b"rest")
        self.put(self.stage, "README.md", b"key " + KEY.hex().upper().encode())
        self.assertEqual(sorted(self.names()), ["README.md", "ucc2_recomp.exe"])

    def test_copy_of_disc_file_is_found(self):
        self.put(self.assets, "Menu.lin", b"map data")
        self.put(self.stage, "licenses/extra.txt", b"map data")
        self.assertEqual(self.names(), ["licenses/extra.txt"])

    def test_binary_types_other_than_the_exe_are_refused(self):
        self.put(self.stage, "ucc2_recomp.pdb", b"symbols")
        self.put(self.stage, "other.dll", b"dll")
        self.assertEqual(sorted(self.names()), ["other.dll", "ucc2_recomp.pdb"])


if __name__ == "__main__":
    unittest.main()
