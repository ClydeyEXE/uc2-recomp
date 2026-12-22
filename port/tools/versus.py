"""Alternates two builds: ab.py NAME [--runs 3] [--bots 7] [--cap 0] [--a DIR] [--b DIR] [--sa k=v,..] [--sb k=v,..]; medians of each"""
import sys,subprocess,os,ast,statistics as S,shutil
sys.path.insert(0,os.path.dirname(os.path.abspath(__file__))); from paths import B,X
g=lambda n,d: sys.argv[sys.argv.index(n)+1] if n in sys.argv else d
D=dict(a=g('--a',B+'build/base/'),b=g('--b',X)); st=dict(a=g('--sa',''),b=g('--sb','')); T=os.path.dirname(os.path.abspath(__file__))
R=dict(a=[],b=[])
for i in range(int(g('--runs','3'))):
    for k in ('ab' if i%2==0 else 'ba'):
        env=dict(os.environ,UC_X=D[k]); subprocess.run([sys.executable,'-I',T+'/set.py','reset']+[x for x in st[k].split(',') if x],env=env)
        o=subprocess.run([sys.executable,'-I',T+'/bench.py',sys.argv[1]+k+str(i),'--runs','1','--bots',g('--bots','7'),'--secs',g('--secs','20'),'--only','p','--cap',g('--cap','0')],env=env,capture_output=True,text=True).stdout
        l=[x for x in o.splitlines() if x.startswith('p 0')]
        if not l: print(k,o[-300:]); continue
        r=ast.literal_eval(l[0][4:]); print(k,{x:r.get(x) for x in('status','fps','p50','p99','low1','low01')},flush=True)
        if r.get('fps'): R[k].append(r)
for k in 'ab':
    if R[k]: print(k,D[k],st[k],{x:round(S.median(r[x] for r in R[k]),2) for x in('fps','p50','p99','low1','low01')})
