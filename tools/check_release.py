"""Checks a staged release folder before tools/release.ps1 zips it. Usage: python -I tools/check_release.py <folder>

Refuses the folder if any file in it contains a certificate key from assets/default.xbe (in hex or raw; the keys are
never printed), is a byte-for-byte copy of a file under assets/ (the disc), or is a game, image or binary file type
other than the game exe itself. Without assets/default.xbe the key check cannot run, so that is refused too.
"""
import hashlib
import os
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
    print(f"checked {count} files for certificate keys, disc files and binary types")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
