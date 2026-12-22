"""Draws of a UC_BURST frame against both neighbours, in order. python -I drawdiff.py FOLDER frame"""
import sys,re,difflib
fr=[[]]
for l in open(sys.argv[1]+"/draws.txt"):
    if l[0]=="=": fr.append([])
    else: fr[-1].append(l.strip())
i=int(sys.argv[2]); print("draws",[len(x) for x in fr[i-2:i+3]])
def n(l):
    l=re.sub(r"03B40000|03C6C000","BACK",l); l=re.sub(r"vs (\w+) vb 0(3[6-9]|3A)\w+",r"vs \1 vb PUSH",l); return re.sub(r"hv \w+ hc \w+ ","",l)
A,B,C=[[n(l) for l in fr[j]] for j in(i-1,i,i+1)]
for name,x,y in(("before>bad",A,B),("bad>after",B,C),("before>after",A,C)):
    print("---",name)
    for l in difflib.unified_diff(x,y,lineterm="",n=0):
        if l[:3] not in("---","+++"): print("  ",l)
f=lambda l:(n(l),)
hv=lambda j:[(n(l),re.search(r"hv (\w+)",l)[1]) for l in fr[j]]
a,b,c=map(hv,(i-1,i,i+1))
print("--- vertex data differs only in bad"); sb={x for x in b}; sa=set(a)&set(c)
for x in sa-sb: print("  ",x)
