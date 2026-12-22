"""Where things are, for the port's test scripts."""
import os, subprocess, sys
R = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", "..")).replace("\\", "/") + "/"
MAIN = os.path.dirname(os.path.abspath(subprocess.check_output(["git", "-C", R, "rev-parse", "--path-format=absolute", "--git-common-dir"], text=True).strip())).replace("\\", "/") + "/"
B = R + "port/out/"; X = os.environ.get("UC_X", B + "build/release/")  # another build to test
CURRENT = MAIN + "build/game/ucc2_recomp.exe"; LATENCY = MAIN + "build/ab-hle/latency.exe"
sys.path.append(R + "tools")
