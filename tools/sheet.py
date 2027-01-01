"""A schematic sheet: places parts and wires on the grid and writes a .solder file."""
import copy, os

class S:
    def __init__(s,title,notes,cab=0,pedal=False,split=None,rack=None): s.split=split; s.rack=rack; s.t=title; s.n=notes; s.cab=cab; s.pedal=pedal; s.p=[]; s.w=[]; s.dy=0; s.dx=0
    def part(s,id,name,x,y,rot=0,m=False,**k):
        if id=='SPK': k={**k,'load':'cabinet page','coil':'lossy'}      # the values drawn are for other programs and for comparing with SPICE
        if '/' in k.get('rs',''): k['rs'],k['rp']=k['rs'].split('/')      # a transformer's winding and primary resistance
        s.p.append((id,name,x+s.dx,y+s.dy,rot,m,k))
    def R(s,name,x,y,v,rot=0,**k): s.part('R',name,x,y,rot,value=v,**k)
    def C(s,name,x,y,v,rot=0,**k): s.part('C',name,x,y,rot,value=v,**k)
    def gnd(s,x,y): s.part('GND','GND',x,y)
    def net(s,x,y,n,rot=0): s.part('NET','NET',x,y,rot,value=n)
    def wire(s,*pts):
        for a,b in zip(pts,pts[1:]):
            assert a[0]==b[0] or a[1]==b[1],(a,b)
            if a!=b: s.w.append((a[0]+s.dx,a[1]+s.dy,b[0]+s.dx,b[1]+s.dy))
    def variant(s,title,notes,cab,changes):
        """the same drawing with other part values: changes is {part name: {setting: value}}"""
        v=copy.deepcopy(s); v.t=title; v.n=notes; v.cab=cab; left=set(changes)
        for _,n,*_,k in v.p:
            if n in changes: k.update(changes[n]); left.discard(n)
        assert not left,left
        return v
    levels={}       # by the first two characters of the file name: dB on the output probe
    def save(s,f,OUT):
        t=[p[1] for p in s.p if p[0]=='PT']
        for p in s.p:
            if p[0]=='VAC' and t: p[6]['on']=t[0]       # the bias winding is on the same transformer
        if not s.pedal and s.rack is None and f[:2] in S.levels: [p for p in s.p if p[0]=='OUT' and p[6].get('side')!='right'][0][6]['level']=S.levels[f[:2]]
        q=lambda v:'"'+str(v).replace('\\','\\\\').replace('"','\\"').replace('\n','\\n')+'"' if (' ' in str(v) or str(v)=='' or '\n' in str(v) or '=' in str(v)) else str(v)
        o=['solder 1','title '+q(s.t),'notes '+q(s.n),'kind rack' if s.rack is not None else 'kind pedal' if s.pedal else f'cab {s.cab}']+(['sidechain '+' '.join(s.rack)] if s.rack else [])+(['split '+' '.join(s.split)] if s.split else [])+['']
        for id,n,x,y,r,m,k in s.p: o.append(f"part {id} {q(n)} {x} {y} r{r}{'m' if m else ''}"+''.join(f' {a}={q(b)}' for a,b in k.items()))
        o.append(''); o+=[f'wire {a} {b} {c} {d}' for a,b,c,d in s.w]
        os.makedirs(OUT,exist_ok=True); open(os.path.join(OUT,f),'w').write('\n'.join(o)+'\n')
