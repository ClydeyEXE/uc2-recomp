#!/usr/bin/env bash
# shots.sh "STEPS" "label|map|bots|key=value .." ...: one match a spec, its shots stacked in port/out/shots.png
cd "$(dirname "$0")/../.."; rm -f port/out/shot_*.png; steps="$1"; shift; i=10
for s in "$@"; do IFS='|' read -r l m b k <<< "$s"
  python -I port/tools/set.py reset $k; bash port/tools/match.sh ${b:-3} ${m:-CTF-Aqueduct} "UC_KEYS_ANY=1" >/dev/null
  python -I port/tools/live.py do "${steps//@/$l}"; cp port/out/live/sheet.png port/out/shot_$i.png; cp port/out/live/out.txt port/out/shot_$i.txt; python -I port/tools/live.py stop; i=$((i+1)); sleep 1; done
python -I - <<'P'
from PIL import Image; import glob
a=[Image.open(f) for f in sorted(glob.glob('port/out/shot_*.png'))]; w=max(i.width for i in a); s=Image.new('RGB',(w,sum(i.height for i in a))); y=0
for i in a: s.paste(i,(0,y)); y+=i.height
s.thumbnail((1900,2600)); s.save('port/out/shots.png')
P
