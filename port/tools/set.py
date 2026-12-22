"""Settings for the next run: set.py reset | set.py key=value ... (over what is there; reset is the bench's windowed 1280x960)"""
import sys,tomllib,os
F=os.path.join(os.environ.get('UC_X') or os.path.join(os.path.dirname(os.path.abspath(__file__)),'../out/build/release'),'settings.toml')
base=dict(display_mode='windowed',width=1280,height=960,render_percent=100,fps_cap=240,vsync=False,renderer='d3d11')
a=sys.argv[1:]
t=dict(base) if 'reset' in a else tomllib.load(open(F,'rb')) if os.path.exists(F) else dict(base)
for p in a:
    if '=' in p:
        k,v=p.split('=',1); t[k]=v=='true' if v in('true','false') else int(v) if v.lstrip('-').isdigit() else float(v) if v.replace('.','',1).isdigit() else v
q=lambda v:('true' if v else 'false') if isinstance(v,bool) else "'%s'"%v if isinstance(v,str) else str(v)
o=''.join('%s = %s\n'%(k,q(v)) for k,v in t.items() if not isinstance(v,dict))
for k,v in t.items():
    if isinstance(v,dict): o+='[%s]\n'%k+''.join('%s = %s\n'%(x,q(y)) for x,y in v.items())
open(F,'w').write(o)
