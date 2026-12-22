"""Checks a release zip's first start: first_run.py <folder with the unzipped release> <disc .iso>. No window opens but the
last part's (--play): every case runs --check-game in a made-up profile. The folder must be outside the repo, whose assets
folder the exe would find."""
import os,shutil,subprocess,sys,tempfile
sys.path.insert(0,os.path.dirname(os.path.abspath(__file__))); from paths import R
app,iso=[os.path.abspath(p) for p in sys.argv[1:3]]; EXE=os.path.join(app,"ucc2_recomp.exe"); T="4d570021"
tmp=tempfile.mkdtemp(prefix="uc2 тест "); bad=0
def put(p,text="x"): os.makedirs(os.path.dirname(p),exist_ok=True); open(p,"w").write(text)
def run(name,want,args=(),launcher=None,setup=None,has=(),hasnot=()):
    global bad
    local=os.path.join(tmp,name); os.makedirs(local); env=dict(os.environ,LOCALAPPDATA=local); env.pop("RECOMPLAUNCHER_DATA",None)
    if launcher: env["RECOMPLAUNCHER_DATA"]=os.path.join(local,launcher)
    if setup: setup(local)
    r=subprocess.run([EXE,"--check-game",*args],env=env,cwd=tmp,capture_output=True,text=True,encoding="utf-8",timeout=30)
    miss=[p for p in has if not os.path.exists(os.path.join(local,p))]+["not "+p for p in hasnot if os.path.exists(os.path.join(local,p))]
    ok=r.returncode==want and not miss; bad+=not ok
    print("ok  " if ok else "FAIL",name,r.returncode,(r.stdout.strip().splitlines() or [""])[-1][:110],miss or "")
game=lambda p:("--game",p); D="uc2-recomp/"; NEW="hdd/E/UDATA/%s/s/P.PRO"%T; OLD="UDATA/%s/s/P.PRO"%T
run("no game",2)
run("image",0,game(iso),has=[D+"game_path.txt",D+"logs/check_game.log"])
run("folder",0,game(R+"port/assets")); run("default.xbe",0,game(R+"port/assets/default.xbe"))
run("missing",2,game("C:/nothing.iso")); put(tmp+"/junk/junk.iso","junk"*9999); run("not a disc",2,game(tmp+"/junk/junk.iso"))
x=bytearray(open(R+"port/assets/default.xbe","rb").read())
for name,at in (("modified",len(x)//2),("other game",int.from_bytes(x[0x118:0x11C],"little")-int.from_bytes(x[0x104:0x108],"little")+8)):
    y=bytearray(x); y[at]^=0xFF; os.makedirs(tmp+"/d "+name); open(tmp+"/d "+name+"/default.xbe","wb").write(y); run(name,3,game(tmp+"/d "+name))
run("launcher",0,game(iso),launcher="lä",setup=lambda l:put(l+"/uc2-recomp/"+OLD),has=["lä/game_path.txt"],hasnot=["lä/"+NEW,D+"game_path.txt"])
run("launcher update",0,game(iso),launcher="data",setup=lambda l:put(l+"/data/"+OLD),has=["data/"+NEW,"data/"+OLD])
run("v0.5 saves",0,game(iso),setup=lambda l:put(l+"/"+D+OLD),has=[D+NEW,D+OLD])
run("older saves",0,game(iso),setup=lambda l:put(l+"/xboxrecomp/"+OLD),has=[D+NEW,"xboxrecomp/"+OLD])
def both(l): put(l+"/"+D+OLD,"old"); put(l+"/"+D+NEW,"new")
run("own saves kept",0,game(iso),setup=both); bad+=open(tmp+"/own saves kept/"+D+NEW).read()!="new"
INI="[video]\nheight=1440\nfps_limit=%d\nvsync=1\nanisotropy=8\nfps_counter=1\n[game]\nskip_boot_waits=1\n"
def settings(name,p,want):
    global bad
    got=open(os.path.join(tmp,name,p)).read().split("\n")[:-1] if os.path.exists(os.path.join(tmp,name,p)) else None
    if got!=want: bad+=1; print("FAIL",name,"settings",got)
ALL=["vsync = true","anisotropic_filtering = 8","fps_counter = true","skip_intros = true"]
def logs(name,had,want):  # the logs of earlier starts: had and want are the numbers there before and after, 0 the last start's
    global bad
    L=lambda l,i:l+"/"+D+"logs/check_game.log"+(".%02d.txt"%i if i else "")
    run(name,0,game(iso),setup=lambda l:[put(L(l,i),"run %d"%i) for i in had]); l=os.path.join(tmp,name)
    got=[open(L(l,i)).read() if os.path.exists(L(l,i)) else None for i in range(1,21)]
    if got!=[None if w is None else "run %d"%w for w in want]+[None]*(20-len(want)): bad+=1; print("FAIL",name,got)
logs("logs kept",[0,1,2],[0,1,2]); logs("logs with a gap",[0,1,3],[0,1,3]); logs("logs, 20 at most",range(20),range(19))
run("v0.5 settings",0,game(iso),setup=lambda l:put(l+"/"+D+"ucc2_video.ini",INI%144),has=[D+"ucc2_video.ini"]); settings("v0.5 settings",D+"settings.toml",["fps_cap = 144"]+ALL)
run("older settings",0,game(iso),setup=lambda l:put(l+"/xboxrecomp/ucc2_video.ini",INI%160)); settings("older settings",D+"settings.toml",["fps_cap = 1"]+ALL)
run("launcher settings",0,game(iso),launcher="data",setup=lambda l:put(l+"/data/ucc2_video.ini",INI%0)); settings("launcher settings","data/settings.toml",ALL)
run("default settings",0,game(iso),setup=lambda l:put(l+"/"+D+"ucc2_video.ini","[video]\nheight=480\nfps_limit=0\n"),hasnot=[D+"settings.toml"])
def newer(l): put(l+"/"+D+"ucc2_video.ini",INI%60); put(l+"/"+D+"settings.toml","vsync = false\n")
run("own settings kept",0,game(iso),setup=newer); settings("own settings kept",D+"settings.toml",["vsync = false"])
put(app+"/portable.txt","")
def normal(l): put(l+"/"+D+NEW); put(l+"/"+D+"settings.toml","fov = 1\n")
run("portable",0,game(iso),setup=normal,hasnot=[D+"game_path.txt",D+"logs"])
for p in (NEW,"settings.toml","game_path.txt"):
    if not os.path.exists(app+"/data/"+p): bad+=1; print("FAIL portable has no",p)
os.remove(app+"/portable.txt"); shutil.rmtree(app+"/data",ignore_errors=True); shutil.rmtree(tmp,ignore_errors=True)
print("passed" if not bad else "%d failed"%bad); sys.exit(bool(bad))
