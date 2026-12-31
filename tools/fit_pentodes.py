"""Fits the power tubes (6L6, 6V6, EL84, EL34, 6550, KT66): python3 tools/fit_pentodes.py 6L6GC
Ip = 2*E^ex/kg1 * atan(Vp/kvb) * (1+lam*Vp),  Is = 2*E^ex/kg2 * (1+ks*(1-2/pi*atan(Vp/kvb))),  E = Vs/kp * ln(1+exp(kp*(1/mu+Vg/Vs)))
Against the data sheets' plate curves, idle currents and gm, and the power and distortion of one tube and of a push-pull pair.
Sources: RCA HB-3 (6L6, 6V6-GTA, 6BQ5, 6550), Philips 1969 (EL84, EL34, with distortion against power), GEC (KT66), Tung-Sol (6550).
C: curves (screen V, [(grid V, plate V, mA)]), st: idle (plate V, screen V, grid V, mA, gm), d: single tube (plate V, screen V, grid V, peak drive, load, W, (2nd %, 3rd %)), thd: the same with total %.
D2: pairs (plate V, screen V, grid V, load plate to plate, drive Vrms per tube, W, total %). S: mean screen currents. Then kg2 and ks are fitted to S."""
import numpy as np, sys
from scipy.optimize import least_squares
n=48; t=np.sin(2*np.pi*(np.arange(n)+.5)/n)
def cur(vg,vp,vs,q):
    mu,ex,lk,lkp,lkv,lam=q[:6]; kp=np.exp(lkp); vp=np.maximum(vp,0); E=vs/kp*np.logaddexp(0,kp*(1/mu+vg/vs)); return 2*E**ex*np.exp(-lk)*np.arctan(vp/np.exp(lkv))*(1+lam*vp)
def se(q,vb,vs,vg,pk,rl):
    g=vg+pk*t; m=float(cur(vg,vb,vs,q))
    for _ in range(14):
        lo=np.zeros(n); hi=np.full(n,vb*4.)
        for _ in range(26): c=(lo+hi)/2; k=c-vb+rl*(cur(g,c,vs,q)-m)>0; hi=np.where(k,c,hi); lo=np.where(k,lo,c)
        i=cur(g,c,vs,q).mean()
        if abs(i-m)<1e-6: break
        m=.4*m+.6*i
    F=np.fft.rfft(c)*np.exp(-1j*np.pi*np.arange(n//2+1)/n)/n*2; a=np.abs(F[1]); ph=F[1]/a
    return a*a/2/rl,np.array([100*float(np.real(F[k]*np.conj(ph)**k))/a for k in range(2,6)]),m*1e3
C={}
C['6L6GC']=dict(q0=[8,1.4,7,3.9,2.8,5e-4],curves=(250,[(0,45,160),(0,100,170),(0,200,185),(0,300,190),(0,350,192),(-5,30,108),(-5,100,128),(-5,200,137),(-5,300,143),(-5,420,149),(-10,25,72),(-10,100,90),(-10,200,98),(-10,300,103),(-10,500,109),(-15,22,42),(-15,200,64),(-15,300,68),(-15,600,77),(-20,200,41),(-20,400,46),(-20,700,50),(-25,400,24),(-25,700,28),(-30,200,9),(-30,700,12),(-35,400,4),(5,45,200),(5,100,215),(5,200,230),(10,50,240),(10,100,257),(10,200,275),(15,62,298),(15,150,320)]),
 st=[(250,250,-14,72,6.0),(350,250,-18,54,5.2),(300,200,-12.5,48,5.3),(450,400,-37,58,None),(360,270,-22.5,44,None),(270,270,-17.5,67,5.7),(250,250,-16,60,5.5)],
 d=[(250,250,-14,14.14,rl,w,h) for rl,w,h in ((500,1.5,(-14,-.1)),(1000,3.2,(-12.8,-.6)),(2000,5.8,(-10.6,-1.7)),(2500,6.5,(-9.6,-2.5)),(3000,7.05,(-7,-3.6)),(3500,7.25,(-3.8,-5)),(4000,7.3,(.6,-7.3)),(5000,6.9,(5.6,-9.8)))]
  +[(250,250,-14,A,2500,w,h) for A,w,h in ((3.9*1.414,1.2,(-4.2,-.6)),(6.9*1.414,3.7,(-7.5,-1.6)))],
 thd=[(300,200,-12.5,12.5,4500,6.5,11),(350,250,-18,18,4200,10.8,15)])
C['6V6GT']=dict(q0=[9.8,1.4,7.5,4.5,2.6,4e-4],curves=(250,[(0,25,73),(0,50,97),(0,100,106),(0,200,113),(0,300,118),(0,400,121),(-5,25,52),(-5,50,66),(-5,100,74),(-5,200,81),(-5,300,85),(-5,480,89),(-10,50,43),(-10,100,50),(-10,200,54),(-10,300,57),(-10,480,59),(-15,100,28),(-15,200,34),(-15,300,37),(-15,480,38.5),(-20,200,17.5),(-20,480,20.5),(-30,480,3),(5,50,133),(5,100,140),(5,200,149),(5,300,155),(5,400,158),(10,50,172),(10,100,178),(10,200,186),(10,300,191),(15,60,206),(15,100,211),(15,200,220),(15,350,228)]),
 st=[(180,180,-8.5,29,3.7),(250,250,-12.5,45,4.1),(315,225,-13,34,3.75),(285,285,-19,35,None),(410,400,-34,20,None)],
 d=[],thd=[(250,250,-12.5,12.45,rl,w,d) for rl,w,d in ((2000,2.35,12.6),(3000,3.3,11.5),(4000,4.07,10),(5000,4.5,8),(6000,4.65,6.6),(7000,4.69,7.8),(8000,4.6,9.5),(9000,4.5,11.4))]+[(180,180,-8.5,8.5,5500,2,8),(315,225,-13,13,8500,5.5,12)])
C['EL84']=dict(q0=[19,1.4,6.6,5,2.3,5e-4],curves=(250,[(0,20,101),(0,50,132),(0,85,142),(0,150,151),(0,200,154),(-2,20,81),(-2,50,105),(-2,100,113.5),(-2,175,120),(-2,250,124),(-4,20,61),(-4,50,76),(-4,100,85.5),(-4,200,91),(-4,300,95),(-6,20,40),(-6,50,52),(-6,100,59),(-6,200,64),(-6,300,69),(-8,50,32),(-8,100,37.5),(-8,200,40.5),(-8,300,43.5),(-10,100,19),(-10,200,21.5),(-10,300,24)]),
 st=[(250,250,-7.3,48,11.3),(250,210,-6.4,36,10.4),(250,250,-11.6,20,-1),(300,300,-14.7,15,-1)],
 d=[(250,250,-7.3,A*1.414,rl,w,h) for rl,A,w,h in ((5200,3.4,4.5,(-3,-5.8)),(5200,4.3,5.7,(-2,-9.5)),(4500,3.5,4.5,(-5.7,-4.5)),(4500,4.4,5.7,(-5,-8)),(4500,1.52,1,(-3.5,-.6)),(4500,2.15,2,(-5,-1.35)),(4500,2.65,3,(-6,-2.2)))],
 thd=[(250,250,-7.3,6.22,rl,w,d) for rl,w,d in ((2000,4.35,14.7),(3000,5.15,12.3),(8000,5.75,12.6),(10000,5.5,16))])
C['EL34']=dict(q0=[10.5,1.4,7,4.1,2.7,5e-4],curves=(250,[(0,10,70),(0,25,152),(0,50,210),(0,100,250),(0,150,263),(0,200,270),(0,250,276),(-5,25,108),(-5,50,145),(-5,100,175),(-5,200,194),(-5,300,203),(-5,375,208),(-10,25,62),(-10,50,83),(-10,100,108),(-10,200,125),(-10,300,132),(-10,500,145),(-15,50,38),(-15,100,56),(-15,150,62),(-15,200,65),(-15,350,73),(-15,500,81),(-20,100,22),(-20,200,29.5),(-20,500,37),(-25,200,10),(-25,500,12)]),
 st=[(250,265,-13.5,100,11),(250,250,-12.2,100,None),(420,416,-38,30,None),(370,371,-32,35,None),(495,393,-36,30,None)],d=[],thd=[(250,265,-13.5,8.7*1.414,2000,11,10),(250,250,-14.5,9.3*1.414,3000,8,10)])
C['6550']=dict(q0=[9.7,1.4,6.6,3.4,2.7,2.5e-4],curves=(270,[(0,76,370)]),st=[(250,250,-14,140,11),(400,225,-16.5,87,9),(400,270,-23,85,None),(450,310,-29.5,75,None),(600,300,-32.5,50,None)],d=[],thd=[(250,250,-14,14,1500,12.5,7),(400,225,-16.5,16.5,3000,20,13.5)],peak=[(76,270,370),(83,310,420),(100,300,400)])
C['KT66']=dict(q0=[8,1.4,7.6,3.5,2.4,4e-4],curves=(250,[(-15,250,85)]),st=[(250,250,-15,85,7),(415,300,-27,52,None)],d=[],thd=[(250,250,-15,15,2200,7.25,9)],tri=[(250,-20,60),(400,-38,63),(525,-67,35)],peak=[],rp=[(250,250,-15,22.5)])
def res(q,D,full=False):
    vs,pts=D['curves']; top=max(i for *_,i in pts); r=[1.0*(float(1e3*cur(g,v,vs,q))-i)/(.08*top+.5*i) for g,v,i in pts]; o=[]
    r+=[.5*x for x in r]; 
    for vp,s,g,i,gm in D['st']:
        a=1e3*float(cur(g,vp,s,q))
        if gm==-1: r.append(.75*(2*a/i-1)); o.append(('idle',vp,s,g,round(a,1),i/2)); continue
        r.append((1.6 if i>25 else 1)*(a/i-1)*(1.6 if vs>0 and vp>=350 else 1)); b=None
        if gm: b=1e3*float(cur(g+.05,vp,s,q)-cur(g-.05,vp,s,q))/.1; r.append(b/gm-1)
        o.append(('static',vp,s,g,round(a,1),i,b and round(b,2),gm))
    for vp,s,i in D.get('peak',[]): a=1e3*float(cur(0,vp,s,q)); r.append(1.5*(a/i-1)); o.append(('peak',vp,s,round(a),i))
    for v,g,i in D.get('tri',[]): a=1.09*1e3*float(cur(g,v,v,q)); r.append(1.5*(a/i-1)); o.append(('triode',v,g,round(a,1),i))
    if 'peak' in D: r+=[.3*np.log(np.exp(q[4])/9),(2.5*(q[1]-1.35) if D is C['KT66'] else .2*(q[1]-1.4)),.05*(q[3]-3.5)]
    k=1/np.sqrt(max(1,len(D['d'])+len(D['thd'])))*2.2
    for vb,s,g,pk,rl,w,h in D['d']: W,H,m=se(q,vb,s,g,pk,rl); r+=[k*.6*(W/w-1),k*(H[0]-h[0])/12,k*(H[1]-h[1])/12]; o.append(('harm',rl,round(pk,1),round(W,2),w,H.round(1).tolist(),h))
    for vb,s,g,pk,rl,w,h in D['thd']: W,H,m=se(q,vb,s,g,pk,rl); T=np.hypot.reduce(H); r+=[k*.6*(W/w-1),k*(T-h)/10]; o.append(('thd',vb,rl,round(W,2),w,H.round(1).tolist(),round(T,1),h))
    return (np.array(r),o) if full else np.array(r)
def show(q,D):
    r,o=res(q,D,True); print(' cost %.3f'%(r@r/2)); [print('  ',*x) for x in o]; print('  curves',[(g,v,i,round(float(1e3*cur(g,v,D['curves'][0],q)))) for g,v,i in D['curves'][1]][::2])
def pw(q,vb,vs,vg,raa,pk):
    r=raa/4; g1=vg+pk*t; g2=vg-pk*t; lo=np.zeros(n); hi=np.full(n,2.*vb)
    for _ in range(26): c=(lo+hi)/2; k=c-vb+r*(cur(g1,c,vs,q)-cur(g2,2*vb-c,vs,q))>0; hi=np.where(k,c,hi); lo=np.where(k,lo,c)
    F=np.abs(np.fft.rfft(c-vb))/n*2; return F[1]**2/2/r, 100*np.hypot.reduce(F[2:10])/F[1]
# vb vs vg raa grid-Vrms W d%
D2={'EL34':[(372,365,-32,2800,v,w,d) for v,w,d in ((8.9,10,1.2),(12.9,20,2),(16.5,30,2.9),(20.5,40,4.1))]+[(495,385,-36,4000,v,w,d) for v,w,d in ((9.8,10,1.2),(13.6,20,2.05),(18.5,40,3.25),(23.3,60,4.4))],
'EL84':[(250,250,-11.6,8000,v,w,d) for v,w,d in ((2.5,1,1.75),(3.4,2,2.35),(4.8,4,2.9),(5.9,6,3.2),(8,11,3.1))],
'6L6GC':[(360,270,-22.5,6600,22.5/2**.5,26.5,2),(450,400,-37,5600,37/2**.5,55,1.8)],
'6V6GT':[(250,250,-15,10000,15/2**.5,10,5),(285,285,-19,8000,19/2**.5,14,3.5)],
'6550':[(400,275,-23,3500,23/2**.5,55,3),(600,300,-33,5000,33/2**.5,100,3.5)],'KT66':[]}
def r6(q,N):
    k=2.2/np.sqrt(max(1,len(D2[N]))); r=list(res(q,C[N]))
    for a in D2[N]: W,d=pw(q,*a[:4],a[4]*2**.5); r+=[k*.6*(W/a[5]-1),k*(d-a[6])/5]
    return np.array(r)
def pr(q,N):
    show(q,C[N])
    for a in D2[N]: W,d=pw(q,*a[:4],a[4]*2**.5); print('   PP',a[0],'W %.1f/%s d %.1f/%s'%(W,a[5],d,a[6]))
# (Vb,Vs,Vg,peak,RL): idle and full-drive mean screen current mA
S={'6L6GC':[(250,250,-14,0,2500,5),(250,250,-14,14,2500,7.3),(300,200,-12.5,0,4500,2.5),(300,200,-12.5,12.5,4500,4.7),(350,250,-18,0,4200,2.5),(350,250,-18,18,4200,7)],
'6V6GT':[(250,250,-12.5,0,5000,4.5),(250,250,-12.5,12.45,2000,5.2),(250,250,-12.5,12.45,5000,7),(250,250,-12.5,12.45,9000,10.3)],
'EL84':[(250,250,-7.3,0,5200,5.5),(250,250,-7.3,6.08,5200,10.8),(250,250,-7.3,6.65,5200,11.6),(250,250,-7.3,6.22,4500,10)],
'EL34':[(250,265,-13.5,0,2000,14.9),(370,371,-32,0,2000,4.7),(420,416,-38,0,2000,4.4)],
'6550':[(250,250,-14,0,1500,12),(250,250,-14,14,1500,28),(400,225,-16.5,0,3000,4),(400,225,-16.5,16.5,3000,18)],'KT66':[(250,250,-15,0,2200,6.3),(415,300,-27,0,2200,2.5)]}
G0={'6L6GC':(250,[(1,85),(25,45),(50,22),(100,15),(200,10),(300,8)]),'6V6GT':(250,[(15,105),(50,28),(100,17),(200,9.5),(300,7)])}
PP={'EL34':(350,363,-32,32,700,25)}   # one side of push-pull at full power, load a quarter of plate to plate
def wave(q,vb,vs,vg,pk,rl):
    g=vg+pk*t; m=float(cur(vg,vb,vs,q))
    if pk==0: return np.array([vg]),np.array([float(vb)])
    for _ in range(14):
        lo=np.zeros(n); hi=np.full(n,vb*4.)
        for _ in range(26): c=(lo+hi)/2; k=c-vb+rl*(cur(g,c,vs,q)-m)>0; hi=np.where(k,c,hi); lo=np.where(k,lo,c)
        m=.4*m+.6*cur(g,c,vs,q).mean()
    return g,c
def scr(g,v,vs,q,kg2,ks):
    kp=np.exp(q[3]); E=vs/kp*np.logaddexp(0,kp*(1/q[0]+g/vs)); return (2e3*E**q[1]/kg2*(1+ks*(1-2/np.pi*np.arctan(v/np.exp(q[4]))))).mean()
def fitscr(N,q):
    W=[(*wave(q,*x[:5]),x[1],x[5]) for x in S[N]]
    if N in PP:
        vb,vs,vg,pk,rl,i=PP[N]; g=vg+pk*t; gm=vg-pk*t; W.append((g,None,vs,i)); lo=np.zeros(n); hi=np.full(n,2.*vb)
        for _ in range(30): c=(lo+hi)/2; k=c-vb+rl*(cur(g,c,vs,q)-cur(gm,2*vb-c,vs,q))>0; hi=np.where(k,c,hi); lo=np.where(k,lo,c)
        W[-1]=(g,c,vs,i)
    for v,i in G0.get(N,(0,[]))[1]: W.append((np.array([0.]),np.array([float(v)]),250,i))
    w=np.array([1]*len(S[N])+[1]*(N in PP)+[.5]*len(G0.get(N,(0,[]))[1])+[1]); k0,kw=(np.log(9),.6) if N in('6550','KT66') else (np.log(5),.05)
    f=lambda p: [np.log(scr(g,v,vs,q,np.exp(p[0]),np.exp(p[1]))/i) for g,v,vs,i in W]+[kw*(p[1]-k0)]
    s=least_squares(lambda p:w*np.array(f(p)),[np.log(8000),np.log(4)],bounds=([3,-2],[14,4])); kg2,ks=np.exp(s.x)
    return kg2,ks,[(round(float(scr(g,v,vs,q,kg2,ks)),1),i) for g,v,vs,i in W]
if __name__=='__main__':
    N=sys.argv[1]; b=None
    for s0 in (C[N]['q0'],[C[N]['q0'][0],1.4,C[N]['q0'][2]+.5,3.9,2.7,4e-4]):
        s=least_squares(r6,s0,args=(N,),x_scale=[1,.1,.5,.3,.3,3e-4],bounds=([4,1,2,2,1,0],[40,2.6,14,8,4.5,3e-3]),diff_step=1e-3); b=s if b is None or s.cost<b.cost else b
    q=b.x; pr(q,N); kg2,ks,o=fitscr(N,q); print('  screen mA',o)
    print('%s mu %.3f ex %.3f kg1 %.1f kp %.2f kvb %.2f lam %.2e kg2 %.0f ks %.2f'%(N,q[0],q[1],np.exp(q[2]),np.exp(q[3]),np.exp(q[4]),q[5],kg2,ks))
