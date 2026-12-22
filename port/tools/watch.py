"""Watches a running match for pure green ground: watch.py FOLDER SECONDS [node/yaw ...] [pad hex]; keeps each find's picture"""
import sys,os,time,itertools
sys.path.insert(0,os.path.dirname(os.path.abspath(__file__))); from paths import B,X
import drive_match as D, numpy as np
L=B+"live/"; pid=int(open(L+"pid").read()); out=sys.argv[1]+"/"; os.makedirs(out,exist_ok=True); secs=float(sys.argv[2])
spots=[s for s in sys.argv[3:] if "/" in s]; pads=[s for s in sys.argv[3:] if "/" not in s and s not in("burst","cap")] or ["0"]
h=D.find_window(pid); r=D.W.RECT(); D.u32.GetClientRect(h,D.ctypes.byref(r)); t0=time.time(); nxt=0; i=0; hits=0; sp=itertools.cycle(spots or [None]); s=None; best=0
while time.time()-t0<secs:
    t=time.time()-t0
    if t>=nxt:
        s=next(sp); nxt=t+2.5
        if s: n,y=s.split("/"); open(L+"console.txt","w").write("node %s %s %d"%(n,y,-2500-i%7))
    open(L+"pad.txt","w").write(pads[i%len(pads)] if i%3 else "0")
    im=D.grab_window(h,r.right/r.bottom).convert("RGB"); p=np.asarray(im)[::3,::3].astype(int); i+=1
    g=((p[...,1]>90)&(p[...,1]>2.5*p[...,0])&(p[...,1]>2.5*p[...,2])).mean()*100; best=max(best,g)
    if g>1 and not hits and "burst" in sys.argv: (open(L+"go","w").close() if "cap" not in sys.argv else D.u32.PostMessageW(h,0x100,0x72,0))
    if g>1: hits+=1; im.save(out+"%05.1f.png"%t); print("%.1f s %s green %.1f"%(t,s,g),flush=True)
    if hits>4 and "cap" in sys.argv: break
    time.sleep(.1)
open(L+"pad.txt","w").write("0"); print("frames",i,"hits",hits,"most %.2f"%best)
