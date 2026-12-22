"""Walks a running match (match.sh) over the level's path nodes and keeps the pictures: nodes.py FOLDER [first last] [yaws]
Prints the share of pure green ground in each."""
import sys,os,time
sys.path.insert(0,os.path.dirname(os.path.abspath(__file__))); from paths import B,X
import drive_match as D, numpy as np
L=B+"live/"; pid=int(open(L+"pid").read()); out=sys.argv[1]+"/"; os.makedirs(out,exist_ok=True)
a,b=(int(sys.argv[2]),int(sys.argv[3])) if len(sys.argv)>3 else (0,350); yaws=int(sys.argv[4]) if len(sys.argv)>4 else 4
h=D.find_window(pid); r=D.W.RECT(); D.u32.GetClientRect(h,D.ctypes.byref(r))
step=int(sys.argv[5]) if len(sys.argv)>5 else 1
for n in range(a,b,step):
    for y in range(yaws):
        open(L+"console.txt","w").write("node %d %d %d"%(n,y*65536//yaws,-2500)); time.sleep(.22)
        im=D.grab_window(h,r.right/r.bottom).convert("RGB"); p=np.asarray(im).astype(int)
        g=((p[...,1]>90)&(p[...,1]>2.5*p[...,0])&(p[...,1]>2.5*p[...,2])).mean()*100
        im.resize((960,540)).save(out+"%03d_%d.jpg"%(n,y))
        if g>.8: print(n,y,"%.1f"%g,flush=True)
