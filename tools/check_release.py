"""Checks a staged release folder before tools/release.ps1 zips it. Usage: python -I tools/check_release.py <folder> [--schema <file>]

Refuses the folder if any file in it contains a certificate key from assets/default.xbe (in hex or raw; the keys are
never printed), is a byte-for-byte copy of a file under assets/ (the disc), or is a game, image or binary file type
other than the game exe, its code DLL and shaders.list. The two programs may hold no stretch of default.xbe, and the list no
run of bytes from it or the vertex shader file. Without assets/default.xbe the key check cannot run, so that is refused too.
It also refuses an exe or DLL that imports a Visual C++ runtime DLL (vcruntime, msvcp, the UCRT's api-ms-win-crt
forwarders...): a player's PC may not have the redistributable, so the build links the runtime in (/MT, #35).

It also checks recomplauncher.json, RecompLauncher's manifest (#45), which must be at the top of the folder: that it
is JSON with format 1, names this repo, starts a program the folder has, uses only inputs it declares, keeps saves and
folders under {data} or {install}, and that no recompdata folder or portable.txt ships (either would override the
launcher's data folder). With --schema <file> it is also validated against a copy of the launcher's published schema
(https://recomplauncher.com/schema/recomplauncher.json), which needs the jsonschema package.
"""
import hashlib
import json
import os
import re
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from check_files import BLOCKED_TYPES, REPO, cert_keys  # noqa: E402

EXE = "ucc2_recomp.exe"
PROGRAMS = (EXE, "ucc2_recomp.dll")
SHADER_LIST = "shaders.list"
MANIFEST = "recomplauncher.json"
MANIFEST_SCHEMA = "https://recomplauncher.com/schema/recomplauncher.json"
MANIFEST_REPO = "ClydeyEXE/uc2-recomp"
# The schema's top-level keys (it allows no others).
MANIFEST_KEYS = {"$schema", "format", "name", "repo", "inputs", "game", "start", "prepare", "config", "folders",
                 "exit_codes", "settings", "groups", "saves", "android_saves", "android_saves_shared", "games",
                 "looks", "mods", "actions", "system", "retroachievements"}
TOKEN = re.compile(r"\{([^{}]*)\}")
# Tokens the launcher fills in; {documents} and the like are read-only places, never for a game's own files.
FILL_TOKENS = {"install", "data", "pad"}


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


def xbe_stretch(data, xbe):
    """Whether data holds any of the 4 KiB blocks of the player's default.xbe that are more than filler."""
    return any(len(set(block)) > 64 and block in data
               for block in (xbe[at:at + 4096] for at in range(0, len(xbe), 4096 * 8)))


def shared_run(data, original, run=64):
    """Whether data holds a run of the original's bytes, at any place that is a multiple of 4 in it, more than filler."""
    have = {original[at:at + run] for at in range(0, len(original) - run + 1, 4)}
    return any(data[at:at + run] in have and len(set(data[at:at + run])) > 16 for at in range(len(data) - run + 1))


def check_manifest(folder):
    """Problems with recomplauncher.json in folder, as (relative name, why)."""
    path = os.path.join(folder, MANIFEST)
    if not os.path.isfile(path):
        return [(MANIFEST, "is missing: RecompLauncher reads it from the top of the zip")]
    try:
        with open(path, encoding="utf-8") as f:
            m = json.load(f)
    except (ValueError, UnicodeDecodeError) as e:
        return [(MANIFEST, "is not valid JSON (%s)" % e)]
    if not isinstance(m, dict):
        return [(MANIFEST, "is not a JSON object")]
    bad = []

    def say(why):
        bad.append((MANIFEST, why))

    if m.get("format") != 1:
        say("needs \"format\": 1")
    if m.get("$schema") != MANIFEST_SCHEMA:
        say("needs \"$schema\": \"%s\"" % MANIFEST_SCHEMA)
    if m.get("repo") != MANIFEST_REPO:
        say("needs \"repo\": \"%s\", or the launcher will not use it for this project" % MANIFEST_REPO)
    for key in sorted(set(m) - MANIFEST_KEYS):
        say("has \"%s\", which the launcher's schema does not allow" % key)

    inputs = m.get("inputs") if isinstance(m.get("inputs"), list) else []
    ids = set()
    for i, inp in enumerate(inputs):
        if not isinstance(inp, dict) or not inp.get("id") or not inp.get("label"):
            say("inputs[%d] needs an id and a label" % i)
            continue
        ids.add(inp["id"])
        if "shared" not in inp and not inp.get("formats"):
            say("input %s needs formats" % inp["id"])
        if inp.get("role", "game") in ("game", "disc") and not inp.get("check"):
            say("input %s has no check, so any file would be taken for the game" % inp["id"])

    def values(part):
        return [v for v in list(part.get("args", [])) + list(part.get("env", {}).values()) if isinstance(v, str)]

    def tokens(where, text):
        for t in TOKEN.findall(text):
            if t.startswith("input:"):
                if t[6:] not in ids:
                    say("%s uses {%s}, but there is no input %s" % (where, t, t[6:]))
            elif t not in FILL_TOKENS:
                say("%s uses {%s}, which is not a place the game may use" % (where, t))

    for part in ("start", "prepare"):
        spec = m.get(part)
        if spec is None:
            if part == "start":
                say("has no start, so the launcher cannot play the game")
            continue
        programs = spec.get("program") if isinstance(spec, dict) else None
        if not isinstance(programs, list) or not programs:
            say("%s needs a program list" % part)
            continue
        if not any(isinstance(p, str) and os.path.isfile(os.path.join(folder, p)) for p in programs):
            say("%s.program names %s, which the release does not have" % (part, ", ".join(map(str, programs))))
        for v in values(spec):
            tokens(part, v)

    places = [("saves", p) for p in m.get("saves", [])]
    for name, entries in (m.get("folders") or {}).items():
        places += [("folders.%s" % name, e.get("path", "") if isinstance(e, dict) else e) for e in entries]
    for where, p in places:
        if not isinstance(p, str) or not re.match(r"^\{(data|install)\}(/|$)", p):
            say("%s entry %r is not under {data} or {install}" % (where, p))
        elif ".." in p.replace("\\", "/").split("/"):
            say("%s entry %r climbs out with .." % (where, p))
        elif "*" in p.rsplit("/", 1)[0]:
            say("%s entry %r has a * before its last part, which matches nothing" % (where, p))
    for name in ("recompdata", "portable.txt"):
        if os.path.exists(os.path.join(folder, name)):
            bad.append((name, "must not ship: it would take the place of the launcher's data folder"))
    return bad


def check_schema(folder, schema_path):
    """Validation errors of recomplauncher.json against a copy of the launcher's schema, as (name, why)."""
    # Without tools/ on the path: tools/dis.py would shadow the standard library's dis, which jsonschema imports.
    tools = os.path.dirname(os.path.abspath(__file__))
    saved = sys.path[:]
    sys.path[:] = [p for p in sys.path if os.path.abspath(p or os.curdir) != tools]
    try:
        import jsonschema
    except ImportError:
        return [(MANIFEST, "cannot be checked against the schema: the jsonschema package is not installed "
                           "(python -m pip install jsonschema)")]
    finally:
        sys.path[:] = saved
    with open(schema_path, encoding="utf-8") as f:
        schema = json.load(f)
    with open(os.path.join(folder, MANIFEST), encoding="utf-8") as f:
        m = json.load(f)
    validator = jsonschema.validators.validator_for(schema)(schema)
    return [(MANIFEST, "does not fit the schema at %s: %s" % ("/".join(map(str, e.path)) or "(top)", e.message))
            for e in validator.iter_errors(m)]


def check(folder, keys, assets):
    """The problems found, as (relative name, why). An empty list means the folder may be zipped."""
    bad = []
    if not keys:
        return [("(all files)", "cannot be checked for certificate keys: assets/default.xbe is missing")]
    sizes = disc_files(assets) if os.path.isdir(assets) else {}
    xbe_path = os.path.join(assets, "default.xbe")
    xbe = open(xbe_path, "rb").read() if os.path.isfile(xbe_path) else b""
    for root, _, names in os.walk(folder):
        for n in names:
            path = os.path.join(root, n)
            rel = os.path.relpath(path, folder).replace(os.sep, "/")
            if rel not in PROGRAMS + (SHADER_LIST,) and (BLOCKED_TYPES.search(rel) or rel.lower().endswith(".pdb")):
                bad.append((rel, "is a game, image or binary file type"))
                continue
            data = open(path, "rb").read()
            if rel in PROGRAMS:
                redist = [d for d in pe_imports(data) or [] if REDIST.match(d)]
                if redist:
                    bad.append((rel, "needs the Visual C++ runtime (%s): build with /MT" % ", ".join(redist)))
                    continue
                if xbe_stretch(data, xbe):
                    bad.append((rel, "contains a stretch of your default.xbe"))
                    continue
            if rel == SHADER_LIST:
                # its vertex programs are named by hash and come from the player's own files
                sources = [xbe_path, os.path.join(assets, "XboxVertexShaders", "VertexShaders.xvs")]
                if any(shared_run(data, open(p, "rb").read()) for p in sources if os.path.isfile(p)):
                    bad.append((rel, "contains a run of bytes from your game's files"))
                    continue
            if any(k in data for k in keys):
                bad.append((rel, "contains a certificate key from your default.xbe"))
                continue
            same = sizes.get(len(data), [])
            if same and hashlib.sha256(data).hexdigest() in {sha256(p) for p in same}:
                bad.append((rel, "is a copy of a file from the disc (assets/)"))
    return bad


def main(argv):
    schema = None
    if len(argv) == 4 and argv[2] == "--schema":
        schema = argv[3]
        argv = argv[:2]
    if len(argv) != 2 or not os.path.isdir(argv[1]) or (schema and not os.path.isfile(schema)):
        print(__doc__.strip())
        return 2
    bad = check(argv[1], cert_keys(), os.path.join(REPO, "assets")) + check_manifest(argv[1])
    if schema and not bad:
        bad = check_schema(argv[1], schema)
    for name, why in bad:
        print(f"blocked: {name} {why}")
    if bad:
        return 1
    count = sum(len(names) for _, _, names in os.walk(argv[1]))
    exe = os.path.join(argv[1], EXE)
    if os.path.exists(exe):
        print("%s imports: %s" % (EXE, ", ".join(pe_imports(open(exe, "rb").read()) or ["(not a PE file)"])))
    print(f"checked {count} files for certificate keys, disc files and binary types, and {MANIFEST}"
          + (" (against the schema too)" if schema else ""))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
