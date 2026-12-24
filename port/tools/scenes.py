"""Several maps at once, untouched or with the mouse moving: scenes.py [--mouse] [--press t:hex,..] [--kis A.B,..] secs MAP.. -> out/scn/<MAP>, out/scn/sheet.png
and the view's changes of state (UC_VIEW). Uses copies out/x/v0.. (setups.py copy)"""
import subprocess,os,sys,time
sys.path.insert(0,os.path.dirname(os.path.abspath(__file__))); from paths import B,R; import drive_match as D
from PIL import Image,ImageDraw
a=sys.argv[1:]; opt=lambda n,d:(a.pop(a.index(n)+1),a.remove(n))[0] if n in a else d
press=[(float(x.split(":")[0]),x.split(":")[1]) for x in opt("--press","").split(",") if x]; kis=[x for x in opt("--kis","").split(",") if x]
mouse="--mouse" in a and not a.remove("--mouse"); env=dict(x.split("=") for x in opt("--env","").split(",") if x); first=int(opt("--first","0")); every=float(opt("--every","0")); secs=float(a.pop(0)); P=[]; tag=("_m" if mouse else "")+"".join(env)
U="Game=UCGameplay.UCTrainingGameType?QuickStart=True?GamepadID=0?PlayersMustBeReady=false?TimeLimit=0?GoalScore=0"
for i,m in enumerate(a):
    o=B+"scn/"+m+tag+"/"; os.makedirs(o,exist_ok=True); open(o+"pad.txt","w").write("0"); open(o+"mouse.txt","w").write("0 0")
    if not i and kis: os.makedirs(B+"live",exist_ok=True)
    lo=B+"live/out.txt" if not i and kis else o+"out.txt"
    P.append((m,o,[],subprocess.Popen([B+"x/v%d/ucc2_recomp.exe"%(i+first)],cwd=B+"x/v%d"%(i+first),stdout=open(lo,"w"),stderr=subprocess.STDOUT,env=dict(os.environ,**env,UC_LOG="1",UC_CMDLINE=(m if "?" in m else m+"?"+U),UC_SPAWN="1",UC_PAD=o+"pad.txt",UC_MOUSE=o+"mouse.txt",UC_VIEW=o+"view.txt",UC_KEYS_ANY="1"))))
t0=time.time(); shot=3; x=0; k=None
while time.time()-t0<secs:
    t=time.time()-t0; x+=9
    v=next((h for s,h in press if s<=t<s+.25),"100" if every and t>6 and t%every<.2 else "0")
    for m,o,S,p in P:
        open(o+"pad.txt","w").write(v)
        if mouse: open(o+"mouse.txt","w").write("%d %d"%(x,0))
        if t>shot:
            h=D.find_window(p.pid); im=D.grab_window(h) if h else None
            if im is not None: S.append((int(t),im.convert("RGB").resize((384,216))))
    if t>shot: shot+=3
    if kis and k is None and t>14: k=subprocess.Popen([sys.executable,"-I","port/out/kis.py"]+kis,cwd=R,stdout=open(B+"scn/kis.txt","w"),stderr=subprocess.STDOUT)
    time.sleep(.04)
if k: k.wait(10)
for m,o,S,p in P: print(m,"exit",p.poll()); p.poll() is None and p.kill()
n=max(len(S) for _,_,S,_ in P); r=(n+4)//5; s=Image.new("RGB",(5*384,216*r*len(P)))
for q,(m,o,S,p) in enumerate(P):
    for i,(t,im) in enumerate(S): x,y=i%5*384,(q*r+i//5)*216; s.paste(im,(x,y)); ImageDraw.Draw(s).text((x+4,y+4),"%s %d"%(m[:20],t),fill=(255,255,0))
s.save(B+"scn/sheet%d.png"%first)
for m,o,S,p in P:
    print("==",m); last=None; c=0
    for l in open(o+"view.txt"):
        w=l.split(); key=(w[3],w[5],w[7],w[8],w[10],w[-1],w[-3]) if len(w)>19 else last
        if key!=last and c<14: print("  ",l.strip()[:150]); last=key; c+=1
