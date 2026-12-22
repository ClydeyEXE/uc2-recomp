#!/usr/bin/env bash
# menu.sh "STEPS" [set k=v ..]: from the title to Options, then the steps
cd "$(dirname "$0")/../.."; steps="$1"; shift; python -I port/tools/set.py reset width=1280 height=720 skip_intros=true "$@"
python -I port/tools/live.py stop >/dev/null 2>&1; python -I port/tools/live.py start --secs 240 --env "$MENU_ENV"; for i in $(seq 90); do grep -q 'guest base' port/out/live/out.txt && break; sleep 1; done
python -I port/tools/live.py do "wait3 START wait2 DOWN DOWN DOWN DOWN wait.5 A wait2.5 $steps"; grep 'uc: ' port/out/live/out.txt | grep -v target | tail -12
