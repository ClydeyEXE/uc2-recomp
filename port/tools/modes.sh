#!/usr/bin/env bash
# modes.sh "k=v .." ..: the title screen once per group of settings: its frame rate, its window and a picture
cd "$(dirname "$0")/../.."; i=0; rm -f port/out/mode_*.png
for spec in "$@"; do
  python -I port/tools/live.py stop >/dev/null 2>&1; sleep 1
  python -I port/tools/set.py reset width=1280 height=720 skip_intros=true $spec >/dev/null
  python -I port/tools/live.py start --secs 60 >/dev/null; for n in $(seq 90); do grep -q 'guest base' port/out/live/out.txt && break; sleep 1; done
  python -I port/tools/live.py do "wait9 shot"; cp port/out/live/shot0.png port/out/mode_$i.png
  python -I - "$spec" <<'P'
import sys,ctypes,re; sys.path[:0]=['port/tools']; from paths import B; import drive_match as D
h=D.find_window(int(open(B+'live/pid').read())); u=D.u32; r=D.W.RECT(); c=D.W.RECT(); 
if h: u.GetWindowRect(h,D.ctypes.byref(r)); u.GetClientRect(h,D.ctypes.byref(c))
f=re.findall(r'perf: ([\d.]+) fps ([\d.]+)',open(B+'live/out.txt',errors='replace').read())
print('%-42s fps %s window %s client %dx%d'%(sys.argv[1],[x[0] for x in f[-2:]],(r.left,r.top,r.right,r.bottom),c.right,c.bottom))
P
  i=$((i+1))
done; python -I port/tools/live.py stop; python -I port/tools/set.py reset >/dev/null
