"""Many map changes: changes.py COPY,COPY.. [secs] [gap]: each copy (setups.py copy) opens a map every gap seconds; says how many it
got through and whether it froze (no frame for 10 s) or ended"""
import os,sys,subprocess,time,re
sys.path.insert(0,os.path.dirname(os.path.abspath(__file__))); from paths import B; import drive_match as D
M="CTF-SkyReach DM-Remnant CTF-Octane DM-Phoenix OD-Falls DM-Apex OD-Prism CTF-Emperor DM-Decay OD-Echo".split()
names=sys.argv[1].split(","); secs=float(sys.argv[2]) if len(sys.argv)>2 else 60; gap=float(sys.argv[3]) if len(sys.argv)>3 else 5; P={}
for n in names:
    o=B+"runs/c_"+n+"/"; os.makedirs(o,exist_ok=True); open(o+"con.txt","w").close(); open(o+"pad.txt","w").write("0"); open(o+"f.bin","w").close()
    P[n]=(o,subprocess.Popen([B+"x/"+n+"/ucc2_recomp.exe"],cwd=B+"x/"+n,stdout=open(o+"out.txt","w"),stderr=subprocess.STDOUT,env=dict(os.environ,UC_LOG="1",UC_CMDLINE=D.bench_url("CTF-Aqueduct",0),UC_SPAWN="1",UC_PAD=o+"pad.txt",UC_CONSOLE=o+"con.txt",UC_FRAMES=o+"f.bin",UC_KEYS_ANY="1")))
t0=time.time(); i=0; end={}; size={n:(0,t0) for n in names}
try:
    time.sleep(8)
    while time.time()-t0<secs:
        for k,n in enumerate(names):
            if n not in end: open(P[n][0]+"con.txt","w").write("open %s?Game=UCGameplay.%s?NumBots=7?GamepadID=0?PlayersMustBeReady=false?TimeLimit=0?GoalScore=0 "%(M[(i*3+k)%len(M)],"UCDeathMatch"))
        i+=1; t=time.time()
        while time.time()-t<gap:
            time.sleep(.5)
            for n,(o,p) in P.items():
                z=os.path.getsize(o+"out.txt")+os.path.getsize(o+"f.bin")
                if z!=size[n][0]: size[n]=(z,time.time())
                if n not in end and p.poll() is not None: end[n]="ENDED %x"%(p.poll()&0xffffffff)
                if n not in end and time.time()-size[n][1]>10: end[n]="FROZE"
finally:
    for n,(o,p) in P.items():
        t=open(o+"out.txt",errors="replace").read(); L=re.findall(r"dispatch level: .*",t)
        print(n,"asked",len(re.findall("console: open",t)),"loaded",len(re.findall(r"missing D:.Sounds.A_\w+_int|LoadMap",t)),end.get(n,"fine"),L[-1:] )
        if end.get(n)!="FROZE" or "--keep" not in sys.argv: p.poll() is None and p.kill()
