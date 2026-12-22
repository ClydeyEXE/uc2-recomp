"""Interleaved benchmark: prototype (p) against the current port (c), CTF-Aqueduct corridor.
python -I bench.py OUT --runs 3 --bots 0 --secs 40 [--only p|c] [--renderer d3d11]
Same meter definitions on both sides: 10 s windows, still view only, medians of the windows' values."""
import argparse,json,os,re,shutil,statistics,struct,subprocess,sys,time
sys.path.insert(0,os.path.dirname(os.path.abspath(__file__))); from paths import B,R,X,CURRENT
import drive_match as D, ab
H=960
CAP=0
CUR="RECOMP_RES_HEIGHT=%d;RECOMP_FPS_LIMIT=0;RECOMP_FPS_CEILING=0;RECOMP_PRESENT_VSYNC=0;RECOMP_ANISOTROPY=1"%H
def busy():
    o=subprocess.run(["tasklist"],capture_output=True,text=True).stdout.lower()
    return [b for b in ("ucc2_recomp","rtss","game.exe","msiafterburner") if b in o]
def lows(ms,share):
    n=max(1,int(round(len(ms)*share))); return statistics.mean(sorted(ms)[-n:])
def proto(out,bots,secs,renderer,refs,extra={}):
    os.makedirs(out)
    s=open(X+"settings.toml").read(); s=re.sub(r"renderer = \S+","renderer = '%s'"%renderer,s); s=re.sub(r"fps_cap = \d+","fps_cap = %d"%CAP,s); open(X+"settings.toml","w").write(s)
    env=dict(os.environ,UC_FRAMES=out+"/frames.bin",UC_PAD=out+"/pad.txt",UC_CMDLINE=D.bench_url("CTF-Aqueduct",bots),UC_SPAWN="1",**extra)
    pad=lambda v:open(out+"/pad.txt","w").write(v)
    pad("0"); rec={"side":"p","bots":bots,"status":"ok"}
    t0=time.time(); p=subprocess.Popen([X+"ucc2_recomp.exe"],cwd=X,env=env,stdout=open(out+"/out.txt","w"),stderr=subprocess.STDOUT)
    def grab():
        h=D.find_window(p.pid); im=D.grab_window(h) if h else None
        return im.resize((640,480)) if im is not None else None,im
    try:
        seen=False; ref=None
        while time.time()-t0<100:
            if p.poll() is not None: raise RuntimeError("exit %x"%(p.returncode&0xffffffff))
            im,raw=grab()
            if im is not None and D.hud_share(im,refs)>=D.HUD_MIN and D.dist(im,refs["scoreboard"],D.WHOLE)>D.SCORE_MAX: seen=True; break
            pad("100"); time.sleep(.15); pad("0"); time.sleep(.85)
        if not seen: raw and raw.save(out+"/last.png"); raise RuntimeError("no match HUD")
        rec["match_at"]=round(time.time()-t0,1); time.sleep(3); ref,raw=grab(); raw.save(out+"/spawn.png")
        rec["corridor"]=round(D.dist(ref,refs["corridor"],D.SCENE),1)
        q=ctypes_qpc(); start=q; checks=[]; bad=0
        while ctypes_qpc()-start<secs+10 and p.poll() is None:
            time.sleep(1); im,raw=grab(); d=D.dist(im,ref,D.SCENE); checks.append((ctypes_qpc(),d)); bad=bad+1 if d>=D.SCENE_MAX else 0
            if bad>=2: rec["reason"]="view lost %.0f s in"%(ctypes_qpc()-start); break
        raw.save(out+"/view.png")
        if p.poll() is not None: raise RuntimeError("exit in match %x"%(p.returncode&0xffffffff))
    except RuntimeError as e: rec.update(status="excluded",reason=str(e)); checks=[]
    finally:
        if p.poll() is None: p.kill(); p.wait()
    data=open(out+"/frames.bin","rb").read(); fr=[struct.unpack_from("<2d",data,i) for i in range(0,len(data)//16*16,16)]
    wins=[]
    if checks:
        t=start
        while t+10<=checks[-1][0]:
            c=[d for a,d in checks if t<a<=t+10.5]
            if c and max(c)<D.SCENE_MAX: wins.append([m for a,m in fr if t<a<=t+10])
            t+=10
    if wins:
        med=lambda f:statistics.median(f(w) for w in wins)
        rec.update(fps=sum(map(len,wins))/(10*len(wins)),p50=med(statistics.median),p99=med(lambda w:sorted(w)[int(len(w)*.99)]),low1=med(lambda w:lows(w,.01)),low01=med(lambda w:lows(w,.001)),windows=len(wins))
    elif rec["status"]=="ok": rec.update(status="excluded",reason="no still window")
    return rec
import ctypes
def ctypes_qpc():
    a=ctypes.c_int64(); f=ctypes.c_int64(); ctypes.windll.kernel32.QueryPerformanceCounter(ctypes.byref(a)); ctypes.windll.kernel32.QueryPerformanceFrequency(ctypes.byref(f)); return a.value/f.value
def cur(root,label,bots,secs):
    a=argparse.Namespace(out=root,rerolls=0,secs=secs,direct=True,bots=bots,seed=1,view="corridor")
    r=ab.run_one(a,label,CUR,CURRENT); r.update(side="c",bots=bots); return r
if __name__=="__main__":
    ap=argparse.ArgumentParser(); ap.add_argument("out"); ap.add_argument("--runs",type=int,default=3); ap.add_argument("--bots",type=int,default=0)
    ap.add_argument("--secs",type=float,default=30); ap.add_argument("--only",default=""); ap.add_argument("--renderer",default="d3d11")
    ap.add_argument("--cap",type=int,default=0); a=ap.parse_args(); CAP=a.cap; CUR=CUR.replace("FPS_LIMIT=0","FPS_LIMIT=%d"%a.cap); root=B+"bench/"+a.out; shutil.rmtree(root,ignore_errors=True); os.makedirs(root); refs=D.load_refs(); rs=[]
    for i in range(a.runs):
        for s in ("pc" if i%2==0 else "cp"):
            if a.only and s!=a.only: continue
            b=busy()
            if b: sys.exit("stopped, running: %s"%b)
            r=proto(root+"/p%d"%i,a.bots,a.secs,a.renderer,refs) if s=="p" else cur(root,"c%d"%i,a.bots,a.secs)
            rs.append(r); print(s,i,{k:(round(v,2) if isinstance(v,float) else v) for k,v in r.items() if k in("status","reason","fps","p50","p99","low1","low01","windows","corridor","spawn_scene","match_at")},flush=True); time.sleep(3)
    json.dump(rs,open(root+"/results.json","w"),default=str)
    for s in "pc":
        ok=[r for r in rs if r["side"]==s and r["status"]=="ok"]
        if ok: print(s,"runs",len(ok),*("%s %.2f"%(k,statistics.median(r[k] for r in ok)) for k in("fps","p50","p99","low1","low01") if ok[0].get(k)))
