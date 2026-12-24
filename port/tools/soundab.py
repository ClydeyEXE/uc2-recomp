"""Two builds' sound under the same play: soundab.py OLD NEW [secs]  (OLD1..3 and NEW1..3 are copies, setups.py copy): menus, a match, map changes -> out/ab"""
import os,sys,subprocess,time,random
sys.path.insert(0,os.path.dirname(os.path.abspath(__file__))); from paths import B; import drive_match as D, clicks as K
roles=("menu","match","change")
if "--roles" in sys.argv: i=sys.argv.index("--roles"); roles=sys.argv[i+1].split(","); del sys.argv[i:i+2]
cores=0
if "--cores" in sys.argv: i=sys.argv.index("--cores"); cores=int(sys.argv[i+1],16); del sys.argv[i:i+2]
old,new=sys.argv[1:3]; secs=float(sys.argv[3]) if len(sys.argv)>3 else 50; P=[]; o=B+"ab/"; os.makedirs(o,exist_ok=True)
M="CTF-Octane DM-Phoenix OD-Falls DM-Apex CTF-Emperor DM-Decay".split()
for n in(old,new):
    for i,role in enumerate(roles):
        f=o+role+str(i)+"_"+n
        for s,t in((".pad","0"),(".con","")): open(f+s,"w").write(t)
        env=dict(os.environ,UC_LOG="1",UC_PAD=f+".pad",UC_CONSOLE=f+".con",UC_AUDIO=f+".f32",UC_KEYS_ANY="1")
        if role!="menu": env.update(UC_CMDLINE=D.bench_url("CTF-Octane",7),UC_SPAWN="1")
        c=B+"x/%s%d/"%(n,i+1); P.append((role,f,random.Random(5+i),subprocess.Popen([c+"ucc2_recomp.exe"],cwd=c,stdout=open(f+".txt","w"),stderr=subprocess.STDOUT,env=env)))
        if cores: subprocess.run(["powershell","-NoProfile","-c","(Get-Process -Id %d).ProcessorAffinity=%d"%(P[-1][3].pid,cores<<(2*len(P)-2))])
t0=time.time(); k=0
while time.time()-t0<secs:
    t=time.time()-t0; k+=1
    for role,f,r,p in P:
        if t<6: continue
        v="%x"%(16 if t<6.4 else r.choice([2,2,1,4,8,0x100,0x200])) if role=="menu" else "%x %d 32000 %d 0"%(r.choice([0x8000,0x8000,0x4000,0x100,0x400,0x200]),r.choice([0,-30000,30000]),r.choice([0,-15000,15000]))
        open(f+".pad","w").write(v if k%2 else "0")
        if role=="change" and k%14==0: open(f+".con","w").write("open %s?Game=UCGameplay.UCDeathMatch?NumBots=7?GamepadID=0?PlayersMustBeReady=false "%M[(k//14+r.randrange(3))%len(M)])
    time.sleep(.25)
for *_,p in P: p.poll() is None and p.kill()
for role,f,_,p in P:
    p.wait(); x=K.load(f+".f32"); c=K.clicks(x); g=K.gaps(x); n=abs(x).max(1); q=open(f+".txt",errors="replace").read()
    print("%-7s %-4s %3.0f s clicks %d gaps %d over %d peak %.2f starved %d errors %d  loudest clicks %s"%(role,f.split("_")[-1],len(x)/48000,len(c),len(g),(n>1).sum(),n.max(),q.count("starved"),q.count("[error]"),[(round(a/48000,2),round(h,2)) for a,h,_ in sorted(c,key=lambda z:-z[1])[:4]]))
