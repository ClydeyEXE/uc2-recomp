"""Drives a running game step by step. live.py start [--secs 600] [--env K=V;..] [--url map?opts | --menu] [--env ..]
live.py do "START wait2 A wait1 DOWN shot STICK/0/32000/0/0:2 shot" (names, hex, KEY/W:1 = the keyboard, wait<s>, shot[label]) -> port/out/live/sheet.png of the shots; live.py stop"""
import sys,os,time,subprocess,json,re
sys.path.insert(0,os.path.dirname(os.path.abspath(__file__))); from paths import B,R,X
import drive_match as D
from PIL import Image,ImageDraw
L=B+"live/"; K=dict(UP="1",DOWN="2",LEFT="4",RIGHT="8",START="10",BACK="20",L3="40",R3="80",A="100",B="200",X="400",Y="800",BLACK="1000",WHITE="2000",LT="4000",RT="8000",STICK="0")
def busy(): return "game.exe" in subprocess.run(["tasklist"],capture_output=True,text=True).stdout.lower()
VK=dict(F3=114,F11=122,SPACE=32,ENTER=13,ESCAPE=27,TAB=9,SHIFT=16,UP=38,DOWN=40,LEFT=37,RIGHT=39)
def key(name,hold):  # a real key press, only ever sent while the game's own window is in front
    u=D.u32; h=D.find_window(pid); vk=VK.get(name) or ord(name)
    front=lambda: u.GetForegroundWindow()==h
    if not front(): u.keybd_event(0x87,0,0,0); u.keybd_event(0x87,0,2,0); u.SetForegroundWindow(h); time.sleep(.5)
    if not front(): print("game not in front:",name,"not sent"); return
    scan=u.MapVirtualKeyW(vk,0); ext=1 if 37<=vk<=40 else 0
    u.keybd_event(vk,scan,ext,0); time.sleep(hold); u.keybd_event(vk,scan,ext|2,0); time.sleep(.25)
def grab(h):  # the whole window, whatever its shape
    r=D.W.RECT(); D.u32.GetClientRect(h,D.ctypes.byref(r)); return D.grab_window(h,r.right/max(r.bottom,1)) if r.right>0 else None
c=sys.argv[1]
if c=="start":
    if busy() or "ucc2_recomp" in subprocess.run(["tasklist"],capture_output=True,text=True).stdout: sys.exit("a game is running")
    os.makedirs(L,exist_ok=True); [os.remove(L+f) for f in os.listdir(L) if f.endswith(".png")]
    g=lambda n,d="": sys.argv[sys.argv.index(n)+1] if n in sys.argv else d
    env=dict(os.environ,UC_PAD=L+"pad.txt",UC_POINTER=L+"pointer.txt",UC_FRAMES=L+"frames.bin",UC_LOG="1",XBE_PERF="1",UC_BURST=L,UC_KEYS=L+"keys.txt")
    if "--url" in sys.argv: env.update(UC_CMDLINE=g("--url"),UC_SPAWN="1")
    for p in g("--env").split(";"):
        if "=" in p: k,v=p.split("=",1); env[k]=v
    open(L+"pad.txt","w").write("0"); open(L+"pointer.txt","w").write("-1 -1 0"); open(L+"clicks","w").write("0"); open(L+"keys.txt","w").close()
    p=subprocess.Popen([X+"ucc2_recomp.exe"],cwd=X,env=env,stdout=open(L+"out.txt","w"),stderr=subprocess.STDOUT,stdin=subprocess.DEVNULL,creationflags=0x208)
    # the watchdog ends it whatever happens
    subprocess.Popen([sys.executable,"-I","-c","import time,subprocess\nt=time.time()\nwhile time.time()-t<%s:\n time.sleep(2)\n if '%d' not in subprocess.run(['tasklist','/FI','PID eq %d'],capture_output=True,text=True,creationflags=0x08000000).stdout: break\nelse: subprocess.run(['taskkill','/F','/PID','%d'],creationflags=0x08000000)"%(g("--secs","600"),p.pid,p.pid,p.pid)],creationflags=0x208,stdin=subprocess.DEVNULL,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
    open(L+"pid","w").write(str(p.pid)); print("pid",p.pid); sys.exit()
pid=int(open(L+"pid").read())
if c=="stop": subprocess.run(["taskkill","/F","/PID",str(pid)],capture_output=True); sys.exit()
clicks=int(open(L+"clicks").read()); shots=[]; pad=lambda v,f="pad.txt":open(L+f,"w").write(v)
if str(pid) not in subprocess.run(["tasklist","/FI","PID eq %d"%pid],capture_output=True,text=True).stdout: print("GAME IS GONE"); print(open(L+"out.txt",errors="replace").read()[-1500:]); sys.exit(1)
for t in sys.argv[2].split():
    if t.startswith("wait"): time.sleep(float(t[4:])); continue
    if t.startswith("shot"):
        h=D.find_window(pid); im=grab(h) if h else None
        if im is not None: shots.append((t[4:] or str(len(shots)),im.convert("RGB")))
        continue
    if t.startswith("AT/") or t.startswith("CLICK/"):  # the scripted pointer (UC_POINTER), in the menus' 640x480 of a 16:9 window
        n,x,y=t.split("/"); clicks+=n=="CLICK"; W=480*16/9
        open(L+"pointer.txt","w").write("%f %f %d"%((float(x)+(W-640)/2)/W,float(y)/480,clicks)); open(L+"clicks","w").write(str(clicks)); time.sleep(.3); continue
    if t.startswith("K/"):  # the scripted keyboard (UC_KEYS): K/F, K/W+Space:1, K/Wheel_Up
        n,_,hold=t[2:].partition(":"); pad(n.replace("+",",").replace("_"," "),"keys.txt"); time.sleep(float(hold or .12)); pad("","keys.txt"); time.sleep(.2); continue
    if t.startswith("KEY/"): n,_,hold=t[4:].partition(":"); key(n,float(hold or .12)); continue
    f="pad.txt"
    if t.startswith("2/"): f="pad2.txt"; t=t[2:]  # the second player's, UC_PAD2
    b,_,hold=t.partition(":"); n,_,st=b.partition("/"); v=0
    for q in n.split("+"): v|=int(K.get(q,q),16)
    pad("%x %s"%(v,st.replace("/"," ")),f); time.sleep(float(hold or .15)); pad("0",f); time.sleep(.25)
if shots:
    n=len(shots); cols=min(n,4 if n>2 else 2); w=1900//cols if n>1 else 960; H=max(int(w*i.height/i.width) for _,i in shots); s=Image.new("RGB",(cols*w,-(-n//cols)*H)); d=ImageDraw.Draw(s)
    for i,(l,im) in enumerate(shots): s.paste(im.resize((w,int(w*im.height/im.width))),(i%cols*w,i//cols*H)); d.text((i%cols*w+5,i//cols*H+5),l,fill=(255,255,0)); im.save(L+"shot%d.png"%i)
    s.save(L+"sheet.png")
