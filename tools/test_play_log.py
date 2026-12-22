"""Run with python tools/test_play_log.py on a POSIX host with cc."""
import os
import subprocess
import tempfile
import unittest
from pathlib import Path


class PlayLogTests(unittest.TestCase):
    def test_session_rotation(self):
        run_sessions()


def run_sessions():
    root = Path(__file__).resolve().parents[1]
    with tempfile.TemporaryDirectory() as tmp:
        work = Path(tmp)
        source = work / "session.c"
        source.write_text(r'''
#include <stdlib.h>
#include "play_log.h"
int main(int argc, char **argv) {
    open_play_log(argc == 3);
    setvbuf(stderr, NULL, _IONBF, 0);
    fprintf(stderr, "%s", argv[1]);
    _Exit(0);
}
''')
        exe = work / "session"
        subprocess.run(["cc", "-Wall", "-Wextra", "-Werror", "-I", root / "src",
                        source, "-o", exe], check=True)

        def launch(path, marker, managed=False):
            args = [exe, str(marker)]
            if managed or str(path).startswith("logs/"):
                args.append("default")
            subprocess.run(args, cwd=work, check=True, capture_output=True,
                           env=dict(os.environ, RECOMP_LOG=str(path)))

        for name in ("play_log.txt", "logs/play_log.log"):
            live = work / name
            live.parent.mkdir(exist_ok=True)
            if name == "play_log.txt":
                live.touch()  # Bare exe's writability probe.
            launch(name, 0)
            assert not Path(f"{live}.01.txt").exists()
            unrelated = [Path(f"{live}.{suffix}") for suffix in
                         ("00.txt", "20.txt", "01.txt.bak", "notes.txt")]
            unrelated += [live.parent / "xbox_kernel.log", live.parent / "check_game.txt"]
            for path in unrelated:
                path.write_text("keep")
            for n in range(1, 26):
                launch(name, n)
                assert live.read_text() == str(n)
                for age in range(1, min(n + 1, 20)):
                    assert Path(f"{live}.{age:02}.txt").read_text() == str(n - age)
            assert all(path.read_text() == "keep" for path in unrelated)
            Path(f"{live}.02.txt").unlink()
            launch(name, 26)
            assert Path(f"{live}.19.txt").read_text() == "6"
            assert Path(f"{live}.03.txt").read_text() == "22"

        blocked = work / "blocked.txt"
        blocked.write_text("crash")
        (work / "blocked.txt.01.txt").symlink_to(blocked)
        launch(blocked, 1, managed=True)
        assert blocked.read_text() == "crash"

        for name in ("check_game.txt", "custom.log"):
            launch(name, 1)
            launch(name, 2)
            assert (work / name).read_text() == "2"
            assert not (work / (name + ".01.txt")).exists()


if __name__ == "__main__":
    unittest.main()
