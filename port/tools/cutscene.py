"""Does the mouse move a cutscene's camera? cutscene.py URL [secs] [--press t:hex,..] [--from t]: two copies (setups.py copy) play the
same map at once, one with the mouse moving all the time -> out/cut/{still,moved}: view.txt, pictures; prints where they part"""
import os,sys,subprocess,time,shutil
sys.path.insert(0,os.path.dirname(os.path.abspath(__file__))); from paths import B,R
import drive_match as D
a=sys.argv[1:]; opt=lambda n,d:(a.pop(a.index(n)+1),a.remove(n))[0] if n in a else d
press=[(float(x.split(":")[0]),x.split(":")[1]) for x in opt("--press","").split(",") if x]; start=float(opt("--from","0")); url=a[0]; secs=float(a[1]) if len(a)>1 else 40
P={}
for n in("still","moved"):
    if not os.path.exists(B+"x/"+n): sys.exit("setups.py copy "+n+" first")
    o=B+"cut/"+n+"/"; shutil.rmtree(o,ignore_errors=True); os.makedirs(o)
    for f,t in(("pad.txt","0"),("mouse.txt","0 0"),("con.txt","")): open(o+f,"w").write(t)
    P[n]=subprocess.Popen([B+"x/"+n+"/ucc2_recomp.exe"],cwd=B+"x/"+n,stdout=open(o+"out.txt","w"),stderr=subprocess.STDOUT,env=dict(os.environ,UC_LOG="1",UC_CMDLINE=url,UC_SPAWN="1",UC_PAD=o+"pad.txt",UC_MOUSE=o+"mouse.txt",UC_VIEW=o+"view.txt",UC_KEYS_ANY="1",UC_CONSOLE=o+"con.txt"))
t0=time.time(); x=0; shot=4
try:
    while time.time()-t0<secs and all(p.poll() is None for p in P.values()):
        t=time.time()-t0; x+=9
        if t>=start: open(B+"cut/moved/mouse.txt","w").write("%d %d"%(x,x//4))
        v=next((h for s,h in press if s<=t<s+.2),"0"); [open(B+"cut/"+n+"/pad.txt","w").write(v) for n in P]
        if t>shot:
            for n,p in P.items():
                h=D.find_window(p.pid); im=D.grab_window(h) if h else None
                if im is not None: im.convert("RGB").resize((480,270)).save(B+"cut/%s/%04.0f.png"%(n,t))
            shot+=3
        time.sleep(.03)
finally:
    for n,p in P.items(): print(n,"exit",p.poll()); p.poll() is None and p.kill()
from PIL import Image,ImageDraw
F=sorted(f for f in os.listdir(B+"cut/still") if f.endswith(".png") and os.path.exists(B+"cut/moved/"+f)); s=Image.new("RGB",(4*480,270*((len(F)+1)//2)),0)
for i,f in enumerate(F):
    for k,n in enumerate(P): s.paste(Image.open(B+"cut/%s/%s"%(n,f)),((i%2*2+k)*480,i//2*270)); ImageDraw.Draw(s).text(((i%2*2+k)*480+4,i//2*270+4),n+" "+f[:4],fill=(255,255,0))
s.save(B+"cut/sheet.png")
for n in P:
    last=None; print("==",n)
    for l in open(B+"cut/%s/view.txt"%n):
        w=l.split(); k=(w[3],w[5],w[7],w[8],w[10],w[-1])
        if len(w)<20: continue
        if k!=last: print("  ",l.strip()[:170]); last=k
