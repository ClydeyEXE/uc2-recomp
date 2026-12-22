"""Draws present in both neighbours of a UC_BURST frame but not in it. python -I dropouts.py FOLDER..."""
import sys,re
from collections import Counter
for d in sys.argv[1:]:
    fr=[[]]
    for l in open(d+"/draws.txt"):
        if l[0]=="=": fr.append([])
        else: fr[-1].append((re.search(r"vb (\w+)",l)[1] if not re.search(r"vs B0166591|vs B01665F1",l) else "", re.search(r" n(\d+)",l)[1], re.search(r"ps (\w+)",l)[1], re.search(r"tex (\w+)",l)[1]))
    c=[Counter(x for x in f if x[0]) for f in fr]; out=[]
    for i in range(3,len(fr)-2):
        m=(c[i-1]&c[i+1])-c[i]; m=sum(v for k,v in m.items() if not re.match("03[6-9A]",k[0]) and int(k[1])>60)
        if m: out.append((i,m))
    print(d.split("runs/")[-1],"frames with one-frame dropouts:",out)
