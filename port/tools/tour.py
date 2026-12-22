"""Every map in one run: python -I tour.py NAME [--secs 25] [--bots 7] [--maps A,B] [--loops 1] -> port/out/runs/NAME
Opens each with the console, joins, runs about and fires; a picture, the frame times and the memory for each."""
import argparse,os,random,re,subprocess,sys,time,shutil
sys.path.insert(0,os.path.dirname(os.path.abspath(__file__))); from paths import B,R,X
import drive_match as D
import numpy as np
from PIL import Image,ImageDraw
ap=argparse.ArgumentParser(); ap.add_argument("name"); ap.add_argument("--secs",type=float,default=25); ap.add_argument("--bots",type=int,default=7); ap.add_argument("--maps",default=""); ap.add_argument("--loops",type=int,default=1); ap.add_argument("--game",default=""); a=ap.parse_args()
G=dict(CTF="CTFGame",DM="UCDeathMatch",OD="UCOverflowGame")
maps=a.maps.split(",") if a.maps else sorted({re.sub(r"(_\w+)?\.LIN$","",f,flags=re.I) for f in os.listdir(R+"assets/XboxMaps") if f.split("-")[0] in G})
O=B+"runs/"+a.name+"/"; shutil.rmtree(O,ignore_errors=True); os.makedirs(O)
if "game.exe" in subprocess.run(["tasklist"],capture_output=True,text=True).stdout.lower(): sys.exit("a game is running")
w=lambda f,t: open(O+f,"w").write(t); w("pad.txt","0"); w("con.txt","")
env=dict(os.environ,UC_PAD=O+"pad.txt",UC_FRAMES=O+"frames.bin",UC_CONSOLE=O+"con.txt",XBE_PERF="1",UC_LOG="1",UC_CMDLINE=D.bench_url("CTF-Aqueduct",0),UC_SPAWN="1")
p=subprocess.Popen([X+"ucc2_recomp.exe"],cwd=X,env=env,stdout=open(O+"out.txt","w"),stderr=subprocess.STDOUT)
log=lambda: open(O+"out.txt",errors="replace").read()
def mem():
    r=subprocess.run(["powershell","-NoProfile","-c","(Get-Process -Id %d).PrivateMemorySize64/1MB"%p.pid],capture_output=True,text=True).stdout.strip().replace(",","."); return float(r) if r else 0
def frames(): d=np.fromfile(O+"frames.bin"); return d[:len(d)//2*2].reshape(-1,2)
rnd=random.Random(1); shots=[]; bad=[]
try:
    t=time.time()
    while "guest base" not in log() and time.time()-t<90: time.sleep(1)
    time.sleep(12)
    for i,m in enumerate(maps*a.loops):
        n=len(log()); w("con.txt","open %s?%sNumBots=%d?GamepadID=0?PlayersMustBeReady=false?TimeLimit=0?GoalScore=0 "%(m,"Game=UCGameplay.%s?"%(a.game or G[m.split("-")[0]]) if a.game or m.split("-")[0] in G else "",a.bots)+" "*(i%7))
        t=time.time(); ok=False
        while time.time()-t<15 and p.poll() is None and not ok: ok="uc: console: open "+m in log()[n:]; time.sleep(.3)
        time.sleep(4)
        time.sleep(5)
        for _ in range(5): w("pad.txt","100"); time.sleep(.15); w("pad.txt","0"); time.sleep(.7)
        q=len(frames()); t=time.time()
        while time.time()-t<a.secs and p.poll() is None:
            w("pad.txt","%x %d %d %d 0"%(rnd.choice([0,0x8000,0x8000,0x100,0x4000,0x200,0x800]),rnd.randint(-20000,20000),32000,rnd.choice([0,0,-20000,20000]))); time.sleep(rnd.uniform(.2,.9))
        w("pad.txt","0")
        if p.poll() is not None: bad.append(m); print(m,"GAME ENDED %x"%(p.returncode&0xffffffff),flush=True); break
        f=np.sort(frames()[q:,1]); h=D.find_window(p.pid); im=D.grab_window(h) if h else None
        if im is not None: shots.append((m,im.convert("RGB").resize((320,240))))
        print("%-20s %s fps %.0f 1%% %.1f worst %s mem %.0f MB errors %d"%(m,"" if ok else "COMMAND NOT TAKEN",1000/f.mean(),f[int(len(f)*.99):].mean(),f[-3:].round(0),mem(),log()[n:].count("[error]")),flush=True)
finally:
    if p.poll() is None: p.kill()
c=8; s=Image.new("RGB",(c*320,max(1,-(-len(shots)//c))*240)); d=ImageDraw.Draw(s)
for i,(m,im) in enumerate(shots): s.paste(im,(i%c*320,i//c*240)); d.text((i%c*320+4,i//c*240+4),m,fill=(255,255,0))
s.save(O+"tour.png")
