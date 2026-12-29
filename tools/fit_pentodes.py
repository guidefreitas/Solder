"""Fits the pentode/beam-tetrode model used by Solder to datasheet operating points.
Ip = 2*E^ex/kg1 * atan(Vp/kvb) * (1+lam*Vp),  Is = 2*E^ex/kg2 * (1+ks*(1-2/pi*atan(Vp/kvb)))
E  = Vs/kp * ln(1+exp(kp*(1/mu+Vg/Vs)))"""
import numpy as np
from scipy.optimize import least_squares
#        Vp  Vs  Vg    Ip    Is   gm(mA/V) rp(k)
D={'6V6GT':([(180,180,-8.5,29,3,3.7,50),(250,250,-12.5,45,4.5,4.1,50),(315,225,-13,34,2.2,3.75,80),(250,250,-15,35,2.5,3.75,60),(285,285,-19,35,2,None,None),(410,400,-34,20,1.0,None,None)],12),
 '6L6GC':([(250,250,-14,72,5,6.0,22.5),(350,250,-18,54,2.5,5.2,33),(300,200,-12.5,48,2.5,5.3,35),(450,400,-37,58,2.8,None,None)],16),
 'EL84':([(250,250,-7.3,48,5.5,11.3,38),(250,210,-6.4,36,3.9,10.4,40)],10),
 'EL34':([(250,265,-13.5,100,14.9,11,15)],14),
 'KT66':([(250,250,-15,85,6.3,6.3,22.5)],16),
 '6550':([(250,250,-14,140,12,11,15),(400,225,-16.5,87,4,None,None),(400,270,-23,85,4.5,None,None),(450,310,-29.5,75,4.5,None,None),(600,300,-32.5,50,2.5,None,None)],16)}
# Peak current the data sheet's push-pull pairs need for their rated power, with the grid just at 0 V: (Vp at the peak, Vs, Ip)
PEAK={'6550':[(76,270,370),(83,310,420),(100,300,400)]}
mu0={'6V6GT':10,'6L6GC':8,'EL84':19,'EL34':10.5,'KT66':8,'6550':8}
def E(vs,vg,mu,kp): return vs/kp*np.logaddexp(0,kp*(1/mu+vg/vs))
def ip(vp,vs,vg,p,kvb):
    mu,ex,kg1,kp,lam=p; return 2e3*E(vs,vg,mu,kp)**ex/kg1*np.arctan(vp/kvb)*(1+lam*vp)
for n,(pts,kvb) in D.items():
    def res(q):
        p=(q[0],q[1],np.exp(q[2]),np.exp(q[3]),q[4]); r=[]
        for vp,vs,vg,i,s,gm,rp in pts:
            r.append((ip(vp,vs,vg,p,kvb)/i-1)*3)
            if gm: r.append((ip(vp,vs,vg+.05,p,kvb)-ip(vp,vs,vg-.05,p,kvb))/.1/gm-1)
            if rp: r.append(.3*((ip(vp+1,vs,vg,p,kvb)-ip(vp-1,vs,vg,p,kvb))/2*rp-1))
        r+=[2*(ip(vp,vs,0,p,kvb)/i-1) for vp,vs,i in PEAK.get(n,[])]
        r+= [(q[0]/mu0[n]-1)*(.1 if n[0]=='6' else 2),(q[1]-1.4)*(3 if n=='6V6GT' else .5),(q[3]-np.log(40))*(.25 if n=='6V6GT' else .05)]
        return r
    s=least_squares(res,[mu0[n],1.4,np.log(1000),np.log(40),3e-4],bounds=([3,1.1,3,2.3,0],[40,1.6,12,6.5,3e-3]))
    p=(s.x[0],s.x[1],np.exp(s.x[2]),np.exp(s.x[3]),s.x[4])
    kg2=np.exp(np.mean([np.log(2e3*E(vs,vg,p[0],p[3])**p[1]*(1+4*(1-2/np.pi*np.arctan(vp/kvb)))/i2) for vp,vs,vg,_,i2,_,_ in pts]))
    print(f"{n}: mu={p[0]:.3f} ex={p[1]:.3f} kg1={p[2]:.1f} kp={p[3]:.2f} kvb={kvb} lam={p[4]:.2e} kg2={kg2:.0f}")
    for vp,vs,vg,i,i2,gm,rp in pts:
        print(f"   {vp}/{vs}/{vg}: Ip {ip(vp,vs,vg,p,kvb):.1f} (data {i})  gm {(ip(vp,vs,vg+.05,p,kvb)-ip(vp,vs,vg-.05,p,kvb))/.1:.2f} ({gm})")
    for vp,vs,i in PEAK.get(n,[]): print(f"   {vp}/{vs}/0 peak: Ip {ip(vp,vs,0,p,kvb):.0f} (needs {i})")
    if n=='6V6GT':
        print('   Vg=0 Vs=250 Vp=60,250:',ip(60,250,0,p,kvb),ip(250,250,0,p,kvb),' princeton idle',ip(420,415,-34,p,kvb))
