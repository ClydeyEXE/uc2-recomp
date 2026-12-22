#!/usr/bin/env bash
# match.sh [bots] [map] [env K=V;..] [secs]: starts a live match and gets it to the spawn, for live.py do
cd "$(dirname "$0")/../.."; mkdir -p port/out/live; echo "0 0" > port/out/live/mouse.txt
U="$(python -I -c "import sys;sys.path.insert(0,'port/tools');import paths,drive_match as D;print(D.bench_url('${2:-CTF-Aqueduct}',${1:-3}))")"
python -I port/tools/live.py start --secs "${4:-300}" --url "$U" --env "UC_MOUSE=$(pwd -W)/port/out/live/mouse.txt;$3"
# the first run after a build compiles the game's code first
for i in $(seq 90); do grep -q 'guest base' port/out/live/out.txt && break; sleep 1; done
python -I port/tools/live.py do "wait7 A wait1 A wait1 A wait1 A wait1 A wait1"
