"""Shader setups the tour of the maps misses, recorded from varied play at random: explore.py [secs] [seed] COPY=ROLE ..  (copies: setups.py copy)
roles: menu (wanders the menus from the title), split (two players), story, match (random characters, weapons, powers, melee)"""
import os,sys,subprocess,time,random,re
sys.path.insert(0,os.path.dirname(os.path.abspath(__file__))); from paths import B,R; import drive_match as D
from PIL import Image,ImageDraw
a=sys.argv[1:]; secs=float(a.pop(0)) if a[0].replace(".","").isdigit() else 60; seed=int(a.pop(0)) if a[0].isdigit() else 1
PAWN="Nakhti_Selket Nakhti_Anubis Nakhti_Sobek Nakhti_Apophis Skaarj_Szalor Skaarj_Torgr Special_Raiden Necris_Selket Necris_Lauren Necris_Brock Liandri_Raptor Liandri_Devastation Jugg_Gorge Jugg_Arclite Human_Sapphire Human_Malcolm".split()
EN="ShockRifle Stinger SniperRifle".split(); EX="RocketLauncher FlakCannon CanisterGun RazorJack".split()
MODE="UCDeathMatch UCTeamGame CTFGame UCOverflowGame UCSurvivalGame NaliSlaughterGame".split(); MAPS=sorted({re.sub(r"(_\w+)?\.LIN$","",f,flags=re.I) for f in os.listdir(R+"assets/XboxMaps") if f.split("-")[0] in("CTF","DM","OD")})
STORY=["ACT-HallwayAmbush","ACT-BarrensAmbush","ACT-AnubisCheats","ACT-SelketCheats","TUT-Combat","TUT-AdvMovement"]
UP,DOWN,LEFT,RIGHT,START,BACK,A,BB,X,Y=1,2,4,8,16,32,0x100,0x200,0x400,0x800
def url(r,role,i):
    w="?EnergyWeapon=UCInventory.UCWeap_%s?ExplosiveWeapon=UCInventory.UCWeap_%s?Character=UCCharacters.UCPawn_%s"%(r.choice(EN),r.choice(EX),r.choice(PAWN)); e="?GamepadID=0?PlayersMustBeReady=false?TimeLimit=0?GoalScore=0"
    if role=="story": m=STORY[(i+r.randrange(6))%6]; return m+"?Game=UCGameplay.%s"%("UCDeathMatch?NumBots=1" if "Cheats" in m else "UCTrainingGameType?QuickStart=True")+("?EnergyWeapon=UCInventory.UCWeap_Stinger?ExplosiveWeapon=UCInventory.UCWeap_RocketLauncher" if "Combat" in m else "")+"?GamepadID=0"
    g=r.choice(MODE); m=r.choice([x for x in MAPS if x.startswith({"CTFGame":"CTF","UCOverflowGame":"OD"}.get(g,"DM"))]); return m+"?Game=UCGameplay.%s?NumBots=%d"%(g,r.choice([3,5,7]))+w+e
P=[]
for i,x in enumerate(a):
    n,role=x.split("="); o=B+"runs/e_"+n+"/"; os.makedirs(o,exist_ok=True); r=random.Random(seed*100+i)
    for f in("pad.txt","pad2.txt","mouse.txt","con.txt"): open(o+f,"w").write("0 0" if f=="mouse.txt" else "" if f=="con.txt" else "0")
    env=dict(os.environ,UC_LOG="1",UC_PAD=o+"pad.txt",UC_KEYS_ANY="1",UC_CONSOLE=o+"con.txt",UC_SHADER_LIST=B+"x/"+n+"/setups.bin")
    if role=="split": env["UC_PAD2"]=o+"pad2.txt"
    if role in("story","match"): env.update(UC_CMDLINE=url(r,role,i),UC_SPAWN="1")
    P.append(dict(n=n,role=role,o=o,r=r,next=time.time()+7,rel=0,step=0,shots=[],p=subprocess.Popen([B+"x/"+n+"/ucc2_recomp.exe"],cwd=B+"x/"+n,stdout=open(o+"out.txt","w"),stderr=subprocess.STDOUT,env=env),change=time.time()+secs*.5))
SPLIT="1:%x 1:2 1:100 1:100 1:100 1:100 2:10 2:200 2:100 1:100 1:100 1:100 2:100 1:100 1:100 2:100 1:100 1:100 1:100 2:100 1:100 2:100"%START
def w(q,f,t): open(q["o"]+f,"w").write(t)
t0=time.time(); shot=t0+10
while time.time()-t0<secs:
    t=time.time()
    for q in P:
        if q["p"].poll() is not None or t<q["next"]: continue
        r=q["r"]; s=q["step"]; q["step"]+=1; S=SPLIT.split()
        if q["role"]=="menu": w(q,"pad.txt","%x"%(START if s==0 else r.choice([UP,DOWN,DOWN,LEFT,RIGHT,A,A,A,A,X,Y,BB])) if s%2==0 else "0"); q["next"]=t+(.12 if s%2==0 else .7)
        elif q["role"]=="split" and s<len(S)*2:
            who,v=S[s//2].split(":"); w(q,"pad.txt" if who=="1" else "pad2.txt",v if s%2==0 else "0"); q["next"]=t+(.15 if s%2==0 else 1.4)
        else:
            for f in ("pad.txt","pad2.txt") if q["role"]=="split" else ("pad.txt",): w(q,f,"%x %d %d %d 0"%(r.choice([0,0x8000,0x8000,0x4000,A,BB,X,Y,A|Y,UP,DOWN,LEFT,RIGHT,0x40,0x80]),r.choice([0,-30000,30000]),r.choice([32000,32000,-20000]),r.choice([0,-16000,16000])))
            q["next"]=t+r.uniform(.15,.7)
            if t>q["change"] and q["role"]!="split": q["change"]=t+secs; w(q,"con.txt","open "+url(r,q["role"],1)+" ")
    if t>shot:
        shot+=(secs-10)/6
        for q in P:
            h=D.find_window(q["p"].pid); im=D.grab_window(h) if h else None
            if im is not None: q["shots"].append(im.convert("RGB").resize((320,180)))
    time.sleep(.03)
s=Image.new("RGB",(6*320,180*len(P)))
for y,q in enumerate(P):
    e=q["p"].poll(); L=open(q["o"]+"out.txt",errors="replace").read(); print(q["n"],q["role"],"fine" if e is None else "ENDED %x"%(e&0xffffffff),"compiled",L.count("d3d11: compiled"),"errors",L.count("[error]")); e is None and q["p"].kill()
    for x,im in enumerate(q["shots"][:6]): s.paste(im,(x*320,y*180)); ImageDraw.Draw(s).text((x*320+4,y*180+4),q["n"]+" "+q["role"],fill=(255,255,0))
s.save(B+"runs/explore.png")
