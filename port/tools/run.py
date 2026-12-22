"""Runs the prototype with a timeout, grabbing its window. python -I run.py NAME --secs N [--bots N] [--url U] [--press t:hex ...]"""
import argparse,os,subprocess,sys,time,shutil,glob
sys.path.insert(0,os.path.dirname(os.path.abspath(__file__))); from paths import B,R,X,CURRENT
import drive_match as D
ap=argparse.ArgumentParser(); ap.add_argument("name"); ap.add_argument("--secs",type=float,default=40)
ap.add_argument("--bots",type=int,default=0); ap.add_argument("--map",default="CTF-Aqueduct"); ap.add_argument("--menu",action="store_true"); ap.add_argument("--every",type=float,default=4)
ap.add_argument("--press",default="3:100,5:100,7:100,9:100,11:100,13:100,15:100",help="t:hex[/lx/ly/rx/ry][:hold],..."); ap.add_argument("--env",default=""); ap.add_argument("--f3",default=""); ap.add_argument("--quiet",action="store_true"); ap.add_argument("--burst",default="",help="seconds,... at which to capture 120 frames in a row")
a=ap.parse_args()
out=subprocess.run(["tasklist"],capture_output=True,text=True).stdout.lower()
for bad in ("ucc2_recomp","rtss","game.exe"):
    if bad in out: sys.exit("running: "+bad)
run=B+"runs/"+a.name+"/"; shutil.rmtree(run,ignore_errors=True); os.makedirs(run)
env=dict(os.environ,XBE_PERF="1",UC_FRAMES=run+"frames.bin",UC_PAD=run+"pad.txt",UC_AUDIO=run+"audio.f32",UC_BURST=run)
open(run+"pad.txt","w").write("0")
if not a.menu: env.update(UC_CMDLINE=D.bench_url(a.map,a.bots),UC_SPAWN="1")
if not a.quiet: env["UC_LOG"]="1"
for p in a.env.split(";"):
    if "=" in p: k,v=p.split("=",1); env[k]=v
before=set(glob.glob(X+"**/*.log",recursive=True)+glob.glob(X+"**/*.txt",recursive=True))
if not glob.glob(X+"ucc2_recomp_built.txt"): print("no stamp")
t0=time.time(); p=subprocess.Popen([X+"ucc2_recomp.exe"],cwd=X,env=env,stdout=open(run+"out.txt","w"),stderr=subprocess.STDOUT)
ev=[]; f3=[float(x) for x in a.f3.split(',') if x]; bu=[float(x) for x in a.burst.split(',') if x]; nb=0
for s in filter(None,a.press.split(",")):
    f=s.split(":"); t=float(f[0]); ev+=[(t,f[1]),(t+(float(f[2]) if len(f)>2 else .2),"0")]
ev.sort(); nxt=2.0; n=0
while p.poll() is None and time.time()-t0<a.secs:
    t=time.time()-t0
    while ev and ev[0][0]<=t: open(run+"pad.txt","w").write(ev.pop(0)[1].replace("/"," "))
    while f3 and f3[0]<=t:
        f3.pop(0); h=D.find_window(p.pid); h and D.u32.PostMessageW(h,0x100,0x72,0)
    if bu and bu[0]<=t: bu.pop(0); open(run+'go','w').close()
    if os.path.exists(run+'frames.raw'):
        nb+=1; os.makedirs(run+'b%d'%nb); [os.rename(run+q,run+'b%d/'%nb+q) for q in('frames.raw','draws.txt') if os.path.exists(run+q)]
    if t>=nxt:
        nxt+=a.every; h=D.find_window(p.pid)
        im=D.grab_window(h) if h else None
        if im is not None: im.save(run+"%05.1f.png"%t); n+=1
    time.sleep(.03)
print("exit",p.poll(),"after %.1f s, %d frames grabbed"%(time.time()-t0,n))
if p.poll() is None: p.kill()
for f in set(glob.glob(X+"**/*.log",recursive=True)+glob.glob(X+"**/*.txt",recursive=True)):
    if os.path.getmtime(f)>=t0: shutil.copy(f,run)
print(os.listdir(run))
