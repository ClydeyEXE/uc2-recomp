"""Input to screen, both ports, interleaved: python -I lat.py OUT --runs 2 --bots 0 --cap 240 --n 30 [--renderer r]"""
import argparse,os,re,shutil,statistics,subprocess,sys,time
sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
import bench; from bench import B,R,X,D,ab; from paths import LATENCY,CURRENT
ap=argparse.ArgumentParser(); ap.add_argument("out"); ap.add_argument("--runs",type=int,default=2); ap.add_argument("--bots",type=int,default=0); ap.add_argument("--cap",type=int,default=240); ap.add_argument("--n",type=int,default=30); ap.add_argument("--renderer",default="d3d11"); ap.add_argument("--only",default="")
a=ap.parse_args(); root=B+"bench/"+a.out; os.makedirs(root); refs=D.load_refs(); ALL={"p":[],"c":[]}
def probe(pid,out):
    r=subprocess.run([LATENCY,str(pid),str(a.n)],capture_output=True,text=True,timeout=a.n*4+30).stdout
    open(out+"/latency.txt","w").write(r); return [float(x) for x in r.split() if re.match(r"^[\d.]+$",x)],r.count("miss")
def proto(out):
    os.makedirs(out); s=open(X+"settings.toml").read(); s=re.sub(r"renderer = \S+","renderer = '%s'"%a.renderer,s); s=re.sub(r"fps_cap = \d+","fps_cap = %d"%a.cap,s); open(X+"settings.toml","w").write(s)
    env=dict(os.environ,UC_FRAMES=out+"/frames.bin",UC_PAD=out+"/pad.txt",UC_CMDLINE=D.bench_url("CTF-Aqueduct",a.bots),UC_SPAWN="1"); pad=lambda v:open(out+"/pad.txt","w").write(v); pad("0")
    t0=time.time(); p=subprocess.Popen([X+"ucc2_recomp.exe"],cwd=X,env=env,stdout=open(out+"/out.txt","w"),stderr=subprocess.STDOUT)
    try:
        while time.time()-t0<100:
            h=D.find_window(p.pid); im=D.grab_window(h) if h else None
            if im is not None:
                im=im.resize((640,480))
                if D.hud_share(im,refs)>=D.HUD_MIN and D.dist(im,refs["scoreboard"],D.WHOLE)>D.SCORE_MAX: break
            pad("100"); time.sleep(.15); pad("0"); time.sleep(.85)
        else: return [],0
        time.sleep(3); return probe(p.pid,out)
    finally: p.kill(); p.wait()
def cur(out):
    os.makedirs(out); e=ab.BASE_ENV+";"+bench.CUR.replace("FPS_LIMIT=0","FPS_LIMIT=%d"%a.cap)+";RECOMP_KEYBOARD=1"
    d=D.Driver(argparse.Namespace(secs=60,timeout=a.n*4+150,map="CTF-Aqueduct",env=e,exe=CURRENT,no_window=False,dumps=False,boot_waits=False,keep_frames=False,verbose=False,min_fps=None,direct=True,bots=a.bots,seed=1),out)
    try: d.drive(); d.wait(3.0); return probe(d.proc.pid,out)
    finally:
        if d.proc and d.proc.poll() is None: d.proc.kill(); d.proc.wait(10)
        d.route.close()
for i in range(a.runs):
    for s in ("pc" if i%2==0 else "cp"):
        if a.only and s!=a.only: continue
        if bench.busy(): sys.exit("busy %s"%bench.busy())
        v,m=(proto if s=="p" else cur)(root+"/%s%d"%(s,i)); ALL[s]+=v
        print(s,i,"n",len(v),"miss",m,"median %.1f mean %.1f"%(statistics.median(v),statistics.mean(v)) if v else "",flush=True); time.sleep(3)
for s,v in ALL.items():
    if len(v)>5: v=sorted(v); print(s,"n",len(v),"median %.1f mean %.1f p10 %.1f p90 %.1f sd %.1f"%(statistics.median(v),statistics.mean(v),v[len(v)//10],v[len(v)*9//10],statistics.stdev(v)))
