"""Fits the 12AX7 and the 12AU7: python3 tools/fit_triodes.py [12AU7]
Ip = 2*E^ex/kg1,  E = Vp/kp * ln(1+exp(kp*(1/mu+(Vg+vct)/sqrt(kvb+Vp^2))))
Against RCA's plate curves, the resistance-coupled stages in Philips' ECC83 (1970) and ECC82 (1969) data sheets with their gain and distortion,
and the 2nd harmonic SBENCH measured on 12AX7s (jacmusic.com, dax7): SB is (output Vrms, cathode bypassed, 2nd %)."""
import numpy as np
from scipy.optimize import least_squares, brentq
import sys
EC83=[(200,47,150,1500,.86,34,18,8.5),(250,47,150,1200,1.18,37.5,23,7),(300,47,150,1000,1.55,40,26,5),(350,47,150,820,1.98,42.5,33,4.4),(400,47,150,680,2.45,44,37,3.6),(200,100,330,1800,.65,50,20,4.8),(250,100,330,1500,.86,54.5,26,3.9),(300,100,330,1200,1.11,57,30,2.7),(350,100,330,1000,1.4,61,36,2.2),(400,100,330,820,1.72,63,38,1.7),(200,220,680,3300,.36,56,24,4.6),(250,220,680,2700,.48,66.5,28,3.4),(300,220,680,2200,.63,72,36,2.6),(350,220,680,1500,.85,75.5,37,1.6),(400,220,680,1200,1.02,76.5,38,1.1)]
CUR=[(-.5,18.8,.135),(-.5,50,.466),(-.5,100,1.15),(-.5,124,1.6),(-.5,154,2.18),(-.5,213,3.55),(-1,50,.1),(-1,100,.49),(-1,150,1.16),(-1,205,2.18),(-1,247,3.15),(-1.5,97,.1),(-1.5,150,.537),(-1.5,200,1.21),(-1.5,255,2.18),(-1.5,278,2.68),(-2,141,.11),(-2,200,.56),(-2,250,1.19),(-2,305,2.18),(-2.5,184,.11),(-2.5,250,.568),(-2.5,300,1.195),(-2.5,344,1.97),(-3,231,.115),(-3,300,.573),(-3,373,1.57),(0,18.8,.616),(0,50,1.16),(0,100,2.1),(0,150,3.05),(0,180,4)]
n=48; t=np.sin(2*np.pi*(np.arange(n)+.5)/n)
def ip(vg,vp,q):
    mu,ex,lk,kp,vct,kvb=q; vp=np.maximum(vp,1e-6); return 2*np.exp(-lk)*(vp/kp*np.logaddexp(0,kp*(1/mu+(vg+vct)/np.sqrt(kvb+vp*vp))))**ex
def bis(f,hi,m=34):
    lo=np.zeros(n); hi=np.full(n,float(hi))
    for _ in range(m): c=(lo+hi)/2; g=f(c)>0; hi=np.where(g,c,hi); lo=np.where(g,lo,c)
    return (lo+hi)/2
def st(q,vb,ra,rk,rl,vo,byp=True):
    f=lambda k: brentq(lambda v: vb-k-ra*ip(-k,v,q)-v,0,vb)
    k=brentq(lambda k: rk*ip(-k,f(k),q)-k,1e-3,20); i0=k/rk; v0=f(k); r=1/(1/ra+1/rl)
    d=.01
    if byp: go=lambda A: bis(lambda v: v-v0+r*(ip(A*t-k,v,q)-i0),vb)-v0
    else:
        def go(A):
            i=bis(lambda i: i-ip(A*t-i*rk,np.maximum(1e-3,v0+k-r*(i-i0)-i*rk),q),vb/ra*1.5); return -r*(i-i0)
    def H(A): F=np.fft.rfft(go(A))/n*2; return np.abs(F[1:6])
    g=H(d)[0]/d; A=vo*2**.5/g; h=H(A); A*=vo*2**.5/h[0]; h=H(A); return i0*1e3,h[0]/A,100*h[1:]/h[0]
SB=[(5,True,10**(-43/20)*100),(10,True,10**(-36/20)*100),(20,True,10**(-32/20)*100),(5,False,10**(-49/20)*100),(10,False,10**(-43/20)*100),(20,False,10**(-37/20)*100)]
def res(q,full=False):
    r=[ (ip(g,v,q)*1e3-i)/(i+.25) for g,v,i in CUR]; out=[]
    for vb,ra,rl,rk,ia,g,vo,d in EC83:
        a,b,h=st(q,vb,ra*1e3,rk,rl*1e3,vo); D=np.hypot.reduce(h); out.append((vb,ra,round(a,2),ia,round(b,1),g,round(D,1),d)); r+=[2*(a/ia-1),2*(b/g-1),.8*np.log(D/d)]
    for vo,b,d in SB:
        _,_,h=st(q,250,1e5,1800,1e6,vo,b); out.append((vo,b,h[:2].round(2),round(d,2))); r.append(.5*np.log(h[0]/d))
    if full: return out,r
    return np.array(r)
TB=[(vb,ra,rl,rk,ia,g,vo,d) for ra,rl,rk,g,rows in ((47,150,1.2,13.5,((100,1.2,11,5.6),(150,1.82,18,6.1),(200,2.41,26,6.3),(250,3.02,34,6.4),(300,3.65,43,6.5),(350,4.3,51,6.6),(400,5,59,6.7))),(100,330,2.2,14,((100,.66,10,4.8),(150,.98,17,5.6),(200,1.3,25,5.8),(250,1.63,32,5.9),(300,1.97,41,6),(350,2.3,49,6.1),(400,2.62,57,6.2)))) for vb,ia,vo,d in rows]
def resu(q,full=False):
    r=[];o=[]
    for vb,ra,rl,rk,ia,g,vo,d in TB: a,b,h=st(q,vb,ra*1e3,rk*1e3,rl*1e3,vo); D=np.hypot.reduce(h); r+=[a/ia-1,b/g-1,.4*np.log(D/d)]; o.append((vb,ra,round(a,2),ia,round(b,1),g,round(D,1),d))
    for v,g,i,gm,rp in ((250,-8.5,10.5,2.2,7.7),(100,0,11.8,3.1,6.25)): a=1e3*ip(g,v,q); r+=[2*(a/i-1),1e3*(ip(g+.05,v,q)-ip(g-.05,v,q))/.1/gm-1,1e3*(ip(g,v+1,q)-ip(g,v-1,q))/2*rp-1]; o.append((v,g,round(a,2),i))
    return (o,r) if full else np.array(r,float)
if __name__=='__main__':
    if sys.argv[1:]==['12AU7']:
        b=None
        for s0 in ([19.27,1.355,7.4,94,.0,300],[18,1.6,8,60,.5,300]):
            s=least_squares(resu,s0,x_scale=[2,.1,.3,20,.2,200],bounds=([12,1,5,15,-.2,150],[25,2.3,12,1500,2,20000]),diff_step=1e-3); b=s if b is None or s.cost<b.cost else b
        print(b.cost,b.x.round(3),'kg1 %.1f'%np.exp(b.x[2])); [print(x) for x in resu(b.x,True)[0]]
    else:
        q0=np.array([101.264,1.3,np.log(1622),786.2,.5,300]); o,r=res(q0,True); print('old cost',np.dot(r,r)/2, 'curves',np.sqrt(np.mean(np.square(r[:len(CUR)]))))
        best=None
        for s0 in ([101,1.3,7.4,786,.5,300],[100,1.5,7.6,500,.3,300],[105,1.6,7.8,400,.6,3000],[95,1.4,7.5,1000,.2,100]):
            s=least_squares(res,s0,x_scale=[10,.1,.3,200,.2,500],bounds=([70,1,5,100,-.2,0],[140,2.2,11,4000,1.5,50000]),diff_step=1e-3); print(s.cost,s.x.round(3)); best=s if best is None or s.cost<best.cost else best
        o,r=res(best.x,True); print('curves',np.sqrt(np.mean(np.square(r[:len(CUR)])))); [print(x) for x in o]
        q=best.x; print('kg1',np.exp(q[2])); print([(g,v,i,round(1e3*float(ip(g,v,q)),2)) for g,v,i in CUR])
