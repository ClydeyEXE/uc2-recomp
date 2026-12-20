"""Tests for check_release.py on made-up files and keys.

    python -I tools/test_check_release.py
"""
import os
import struct
import sys
import tempfile
import unittest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from check_release import check, pe_imports  # noqa: E402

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

    def test_exe_that_needs_the_vc_runtime_is_refused(self):
        self.put(self.stage, "ucc2_recomp.exe", tiny_pe(["KERNEL32.dll", "VCRUNTIME140.dll"]))
        self.assertEqual(self.names(), ["ucc2_recomp.exe"])

    def test_exe_with_only_system_imports_passes(self):
        self.put(self.stage, "ucc2_recomp.exe", tiny_pe(["KERNEL32.dll", "d3d11.dll"]))
        self.assertEqual(self.names(), [])
        self.assertEqual(pe_imports(tiny_pe(["KERNEL32.dll", "d3d11.dll"])), ["KERNEL32.dll", "d3d11.dll"])


def tiny_pe(dlls):
    """A PE32+ header with one section holding an import table for dlls: enough for pe_imports."""
    pe, opt_size, sec_rva, sec_raw = 0x40, 240, 0x1000, 0x200
    table = bytearray(20 * (len(dlls) + 1))
    names = b""
    for i, dll in enumerate(dlls):
        struct.pack_into("<I", table, i * 20 + 12, sec_rva + len(table) + len(names))
        names += dll.encode() + b"\0"
    body = bytes(table) + names
    head = bytearray(sec_raw)
    head[:2] = b"MZ"
    struct.pack_into("<I", head, 0x3C, pe)
    head[pe:pe + 4] = b"PE\0\0"
    struct.pack_into("<HHIIIHH", head, pe + 4, 0x8664, 1, 0, 0, 0, opt_size, 0x22)
    opt = pe + 24
    struct.pack_into("<H", head, opt, 0x20B)
    struct.pack_into("<II", head, opt + 112 + 8, sec_rva, len(table))     # data directory 1: imports
    struct.pack_into("<IIII", head, opt + opt_size + 8, len(body), sec_rva, len(body), sec_raw)
    return bytes(head) + body


if __name__ == "__main__":
    unittest.main()
