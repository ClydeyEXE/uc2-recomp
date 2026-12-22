"""Tests for check_release.py on made-up files and keys.

    python -I tools/test_check_release.py
"""
import json
import os
import struct
import sys
import tempfile
import unittest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from check_release import MANIFEST, check, check_manifest, pe_imports  # noqa: E402
from check_files import REPO  # noqa: E402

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
        with open(os.path.join(REPO, MANIFEST), "rb") as f:
            self.manifest = json.loads(f.read())
        self.put_manifest()

    def tearDown(self):
        self.tmp.cleanup()

    def put(self, folder, name, data):
        with open(os.path.join(folder, name), "wb") as f:
            f.write(data)

    def put_manifest(self):
        self.put(self.stage, MANIFEST, json.dumps(self.manifest).encode())

    def why(self):
        return [why for _, why in check_manifest(self.stage)]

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


    def test_code_dll_passes_unless_it_holds_the_xbe(self):
        xbe = os.urandom(65536)
        self.put(self.assets, "default.xbe", xbe)
        self.put(self.stage, "ucc2_recomp.dll", b"MZ code")
        self.assertEqual(self.names(), [])
        self.put(self.stage, "ucc2_recomp.dll", b"MZ" + xbe[32768:40000])
        self.assertEqual(self.names(), ["ucc2_recomp.dll"])

    # recomplauncher.json, starting from the repo's own.
    def test_repo_manifest_passes(self):
        self.assertEqual(self.why(), [])

    def test_missing_manifest_is_refused(self):
        os.remove(os.path.join(self.stage, MANIFEST))
        self.assertEqual(len(self.why()), 1)

    def test_bad_json_is_refused(self):
        self.put(self.stage, MANIFEST, b"{ not json")
        self.assertIn("not valid JSON", self.why()[0])

    def test_wrong_repo_format_and_unknown_key_are_refused(self):
        self.manifest.update(repo="someone/else", format=2, extra=1)
        self.put_manifest()
        self.assertEqual(len(self.why()), 3)

    def test_program_the_release_lacks_is_refused(self):
        self.manifest["start"]["program"] = ["other.exe"]
        self.put_manifest()
        self.assertEqual(len(self.why()), 1)

    def test_undeclared_input_and_read_only_place_are_refused(self):
        self.manifest["start"]["args"] = ["--game", "{input:disc9}", "--x={documents}/x"]
        self.put_manifest()
        self.assertEqual(len(self.why()), 2)

    def test_saves_outside_data_or_climbing_out_are_refused(self):
        self.manifest["saves"] = ["{data}/UDATA", "C:/Users/x/saves", "{data}/../up", "{data}/*/s.sav"]
        self.put_manifest()
        self.assertEqual(len(self.why()), 3)

    def test_game_input_without_check_is_refused(self):
        del self.manifest["inputs"][0]["check"]
        self.put_manifest()
        self.assertEqual(len(self.why()), 1)

    def test_portable_flag_and_data_folder_must_not_ship(self):
        self.put(self.stage, "portable.txt", b"")
        os.makedirs(os.path.join(self.stage, "recompdata"))
        self.assertEqual(sorted(n for n, _ in check_manifest(self.stage)), ["portable.txt", "recompdata"])

    def test_repo_manifest_runs_the_disc_check_as_its_setup_step(self):
        m = self.manifest
        self.assertIn("--check-game", m["prepare"]["args"])
        self.assertEqual(m["start"]["program"], ["ucc2_recomp.exe"])
        self.assertEqual(m["start"]["args"], ["--game", "{input:game}"])
        self.assertEqual(m["inputs"][0]["check"], {"xdvdfs": "default.xbe", "file": "default.xbe"})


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
