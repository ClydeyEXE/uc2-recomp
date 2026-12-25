"""Plays the menus with a scripted mouse and photographs them, without the real pointer or a window in front:
mouse_menu.py COPY "STEPS" [OUT.png]   COPY is one of setups.py copy. STEPS: X,Y a click there (the menus' 640x480), X,Y? only points,
X,Y* a double click, a pad button's hex as p10 (A 100, B 200, X 400), the second pad's as q10, a key as kENTER (then there is no pad), wait2, shot"""
import os,sys,time,subprocess
sys.path.insert(0,os.path.dirname(os.path.abspath(__file__))); from paths import B; import drive_match as D
from PIL import Image,ImageDraw
c=B+"x/"+sys.argv[1]+"/"; steps=sys.argv[2].split(); out=sys.argv[3] if len(sys.argv)>3 else B+"runs/mouse_%s.png"%sys.argv[1]; W=480*16/9; n=0; S=[]
def ptr(x,y): open(c+"ptr.txt","w").write("%.5f %.5f %d"%((x+(W-640)/2)/W,y/480,n))
def pad(v): open(c+"pad.txt","w").write(v)
def shot(s): S.append((s,D.grab_window(D.find_window(p.pid)).convert("RGB").resize((640,360))))
keys=any(s[0]=="k" for s in steps); two=any(s[0]=="q" for s in steps)
pad("0"); [open(c+f,"w").write(v) for f,v in (("pad2.txt","0"),("keys.txt",""))]; open(c+"ptr.txt","w").write("-1 -1 0")
p=subprocess.Popen([c+"ucc2_recomp.exe"],cwd=c,stdout=open(c+"out.txt","w"),stderr=subprocess.STDOUT,env=dict(os.environ,UC_LOG="1",UC_POINTER=c+"ptr.txt",UC_KEYS_ANY="1",**(dict(UC_KEYS=c+"keys.txt") if keys else dict(UC_PAD=c+"pad.txt")),**(dict(UC_PAD2=c+"pad2.txt") if two else {})))
t=time.time()
while time.time()-t<40 and "guest base" not in open(c+"out.txt",errors="replace").read(): time.sleep(.3)
time.sleep(4)
for s in steps:
    if p.poll() is not None: print("ENDED at",s); break
    if s.startswith("wait"): time.sleep(float(s[4:])); continue
    if s=="shot": shot("shot"); continue
    if s[0] in "kq": f=c+{"k":"keys.txt","q":"pad2.txt"}[s[0]]; open(f,"w").write(s[1:]); time.sleep(.15); open(f,"w").write("" if s[0]=="k" else "0"); time.sleep(1); continue
    if s[0]=="p": pad(s[1:]); time.sleep(.15); pad("0"); time.sleep(1); continue
    x,y=map(float,s.rstrip("?*").split(",")); ptr(x-3,y); time.sleep(.12); ptr(x,y); time.sleep(.15)
    for k in range(0 if s[-1]=="?" else 2 if s[-1]=="*" else 1): n+=1; ptr(x,y); time.sleep(.12)
    time.sleep(1.1); shot(s)
p.poll() is None and p.kill()
im=Image.new("RGB",(640*3,360*((len(S)+2)//3)))
for i,(s,a) in enumerate(S): ImageDraw.Draw(a).text((4,4),"%d: %s"%(i,s),fill="yellow"); im.paste(a,(i%3*640,i//3*360))
im.save(out); print(len(S),"shots",out); print("\n".join(l.strip()[22:160] for l in open(c+"out.txt",errors="replace") if "uc: click" in l or "[error]" in l))
