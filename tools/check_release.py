"""Checks a staged release folder before tools/release.ps1 zips it. Usage: python -I tools/check_release.py <folder>

Refuses the folder if any file in it contains a certificate key from assets/default.xbe (in hex or raw; the keys are
never printed), is a byte-for-byte copy of a file under assets/ (the disc), or is a game, image or binary file type
other than the game exe itself. Without assets/default.xbe the key check cannot run, so that is refused too.
It also refuses a game exe that imports a Visual C++ runtime DLL (vcruntime, msvcp, the UCRT's api-ms-win-crt
forwarders...): a player's PC may not have the redistributable, so the build links the runtime in (/MT, #35).
"""
import hashlib
import os
import re
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from check_files import BLOCKED_TYPES, REPO, cert_keys  # noqa: E402

EXE = "ucc2_recomp.exe"


def sha256(path):
    h = hashlib.sha256()
    with open(path, "rb") as f:
        for block in iter(lambda: f.read(1 << 20), b""):
            h.update(block)
    return h.hexdigest()


def disc_files(assets):
    """Sizes of every file under assets/, mapped to their paths: only same-size files are hashed."""
    sizes = {}
    for root, _, names in os.walk(assets):
        for n in names:
            p = os.path.join(root, n)
            sizes.setdefault(os.path.getsize(p), []).append(p)
    return sizes


# DLLs that come with the Visual C++ redistributable or the UCRT, rather than with every Windows 10 and 11.
REDIST = re.compile(r"^(vcruntime\d+(_\d+)?|msvcp\d+(_\w+)?|msvcr\d+|ucrtbased?|concrt\d+|vcomp\d+|"
                    r"api-ms-win-crt-[\w-]+)\.dll$", re.I)


def pe_imports(data):
    """The DLL names a PE file imports, delay-loaded ones too; None if it is not a PE file."""
    try:
        if data[:2] != b"MZ":
            return None
        pe = struct.unpack_from("<I", data, 0x3C)[0]
        if data[pe:pe + 4] != b"PE\0\0":
            return None
        nsec, = struct.unpack_from("<H", data, pe + 6)
        optsize, = struct.unpack_from("<H", data, pe + 20)
        opt = pe + 24
        dirs = opt + (112 if struct.unpack_from("<H", data, opt)[0] == 0x20B else 96)
        sections = [struct.unpack_from("<IIII", data, opt + optsize + i * 40 + 8) for i in range(nsec)]

        def offset(rva):
            for vsize, va, rsize, raw in sections:
                if va <= rva < va + max(vsize, rsize):
                    return rva - va + raw
            raise ValueError("rva %x is in no section" % rva)

        def name(rva):
            at = offset(rva)
            return data[at:data.index(b"\0", at)].decode("ascii", "replace")

        names = []
        for entry, size, name_at in ((1, 20, 12), (13, 32, 4)):     # imports, delay-load imports
            rva = struct.unpack_from("<I", data, dirs + entry * 8)[0]
            if not rva:
                continue
            at = offset(rva)
            while any(data[at:at + size]):
                names.append(name(struct.unpack_from("<I", data, at + name_at)[0]))
                at += size
        return names
    except (struct.error, ValueError):
        return None


def check(folder, keys, assets):
    """The problems found, as (relative name, why). An empty list means the folder may be zipped."""
    bad = []
    if not keys:
        return [("(all files)", "cannot be checked for certificate keys: assets/default.xbe is missing")]
    sizes = disc_files(assets) if os.path.isdir(assets) else {}
    for root, _, names in os.walk(folder):
        for n in names:
            path = os.path.join(root, n)
            rel = os.path.relpath(path, folder).replace(os.sep, "/")
            if rel != EXE and (BLOCKED_TYPES.search(rel) or rel.lower().endswith(".pdb")):
                bad.append((rel, "is a game, image or binary file type"))
                continue
            data = open(path, "rb").read()
            if rel == EXE:
                redist = [d for d in pe_imports(data) or [] if REDIST.match(d)]
                if redist:
                    bad.append((rel, "needs the Visual C++ runtime (%s): build with /MT" % ", ".join(redist)))
                    continue
            if any(k in data for k in keys):
                bad.append((rel, "contains a certificate key from your default.xbe"))
                continue
            same = sizes.get(len(data), [])
            if same and hashlib.sha256(data).hexdigest() in {sha256(p) for p in same}:
                bad.append((rel, "is a copy of a file from the disc (assets/)"))
    return bad


def main(argv):
    if len(argv) != 2 or not os.path.isdir(argv[1]):
        print(__doc__.strip())
        return 2
    bad = check(argv[1], cert_keys(), os.path.join(REPO, "assets"))
    for name, why in bad:
        print(f"blocked: {name} {why}")
    if bad:
        return 1
    count = sum(len(names) for _, _, names in os.walk(argv[1]))
    exe = os.path.join(argv[1], EXE)
    if os.path.exists(exe):
        print("%s imports: %s" % (EXE, ", ".join(pe_imports(open(exe, "rb").read()) or ["(not a PE file)"])))
    print(f"checked {count} files for certificate keys, disc files and binary types")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
