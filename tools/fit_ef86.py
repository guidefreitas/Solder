"""Fits Solder's pentode model to the EF86 (6267). Preamp pentodes run at tiny currents with a starved screen, so besides the static
point (250 V, screen 140 V, 3 mA) it uses the datasheet's resistance-coupled tables, pentode and triode connected."""
import numpy as np
from scipy.optimize import least_squares, brentq
kvb=10
def E(vs,vg,mu,kp): return vs/kp*np.logaddexp(0,kp*(1/mu+vg/vs))
def cur(vp,vs,vg,p):
    mu,ex,kg1,kp,lam,kg2,ks=p; e=2e3*E(max(vs,1e-3),vg,mu,kp)**ex; a=np.arctan(max(vp,0)/kvb)
    return e/kg1*a*(1+lam*vp), e/kg2*(1+ks*(1-2/np.pi*a))
def op(vb,ra,rg2,rk,p,vin=0,vs=None,vk=None):   # kohm, mA. With vs, vk given (bypassed) only the plate moves
    def plate(vs,vk): return brentq(lambda vp: vb-vk-ra*cur(vp,vs,vin-vk,p)[0]-vp,-1,vb+1)
    if vs is not None: vp=plate(vs,vk); return vp
    def scr(vk): return brentq(lambda s: vb-vk-rg2*cur(plate(s,vk),s,-vk,p)[1]-s,1e-3,vb)
    f=lambda vk: rk*sum(cur(plate(scr(vk),vk),scr(vk),-vk,p))-vk
    vk=brentq(f,0,12); s=scr(vk); return vk/rk,s,vk
def pent(vb,ra,rg2,rk,rl,p):
    ik,s,vk=op(vb,ra,rg2,rk,p); d=.02
    gm=(cur(op(vb,ra,0,0,p,d,s,vk),s,d-vk,p)[0]-cur(op(vb,ra,0,0,p,-d,s,vk),s,-d-vk,p)[0])/(2*d)
    return ik,gm*ra*rl/(ra+rl)       # AC load slightly lower than DC load, pentode so i is unchanged
def tri(vb,ra,rk,p):
    f=lambda vk,vg=0: brentq(lambda v: vb-vk-ra*sum(cur(v,v,vg-vk,p))-v,0.01,vb)
    vk=brentq(lambda k: rk*sum(cur(f(k),f(k),-k,p))-k,0,15); return vk/rk,(f(vk,-.05)-f(vk,.05))/.1
P=[(200,220,1000,2.2,680,.8,170),(250,220,1000,2.2,680,.9,180),(300,220,1000,2.2,680,1.1,188),(200,100,390,1,330,1.7,106),(250,100,390,1,330,2.1,112),(300,100,390,1,330,2.5,116)]
T=[(250,100,2.2,1.3,28),(250,220,3.9,.65,30.5),(300,220,3.9,.8,31)]
def res(q):
    p=(q[0],q[1],np.exp(q[2]),np.exp(q[3]),q[4],np.exp(q[5]),q[6]); r=[]
    ia,is_=cur(250,140,-2.1,p); gm=(cur(250,140,-2.05,p)[0]-cur(250,140,-2.15,p)[0])/.1
    r+=[2*(ia/3-1),2*(is_/.6-1),2*(gm/2.05-1),(cur(251,140,-2.1,p)[0]-cur(249,140,-2.1,p)[0])/2*2500*.3-.3]
    for vb,ra,rg2,rk,rl,ik,g in P:
        a,b=pent(vb,ra,rg2,rk,rl,p); r+=[a/ik-1,b/g-1]
    for vb,ra,rk,i,g in T: a,b=tri(vb,ra,rk,p); r+=[.5*(a/i-1),.5*(b/g-1)]
    return r+[(q[0]/38-1)*.5,(q[6]-4)*50]
s=least_squares(res,[38,1.4,np.log(2000),np.log(150),3e-5,np.log(5000),2],bounds=([25,1.1,3,2.5,0,5,0],[50,1.7,12,7,1e-3,13,6]),diff_step=1e-4)
q=s.x; p=(q[0],q[1],np.exp(q[2]),np.exp(q[3]),q[4],np.exp(q[5]),q[6])
print('EF86: mu=%.3f ex=%.3f kg1=%.1f kp=%.2f lam=%.2e kg2=%.0f ks=%.2f kvb=%g cost %.4f'%(*p,kvb,s.cost))
print('static',cur(250,140,-2.1,p),'gm',(cur(250,140,-2.05,p)[0]-cur(250,140,-2.15,p)[0])/.1)
for x in P: print('pentode',x[:4],'Ik %.2f gain %.0f'%pent(*x[:5],p),'data',x[5:])
for x in T: print('triode ',x[:3],'Ik %.2f gain %.1f'%tri(*x[:3],p),'data',x[3:])
