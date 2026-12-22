#!/usr/bin/env bash
# split.sh [set k=v ..]: from the title into a match of two players on one screen; live.py do "2/A" is the second one
cd "$(dirname "$0")/../.."; echo 0 > port/out/live/pad2.txt
MENU_ENV="UC_PAD2=$(pwd -W)/port/out/live/pad2.txt" bash port/tools/title.sh "DOWN A wait3 A wait3 A wait3 A wait3 2/START wait3 2/B wait3 2/A wait2 A wait2 A wait2 2/A wait2 A wait2 2/A wait2 A wait3 A wait2 2/A wait2 shot A wait2 2/A wait3 shot A wait14 A 2/A wait3 A 2/A wait2 shot" "$@" >/dev/null
