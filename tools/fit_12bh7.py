#!/usr/bin/env python3
"""Fits the 12BH7 model in core/Models.cpp to the plate curves (grid V, plate V, mA, read off the chart) and ratings on Ei's data sheet: 11.5 mA, 3.1 mA/V and 5.3k at 250 V, -10.5 V."""
import numpy as np; from scipy.optimize import least_squares

P=[(0,152,50),(0,112.5,33),(0,84.6,19.2),(0,57.7,10.1),(-5,257.7,44),(-5,223,31.4),(-5,188.5,19.5),(-5,155,10.4),(-10,328,33),(-10,282,20),(-10,243,11.3),(-15,384.6,24.2),(-15,337.5,14),(-15,300,7.4),(-20,445,19),(-20,401,10.3),(-25,492,13.3),(-25,460.6,8.3)]
def ip(vg,vp,q):
    mu,ex,lk,kp,vct=q; e=vp/kp*np.logaddexp(0,kp*(1/mu+(vg+vct)/np.sqrt(300+vp*vp))); return 2e3*e**ex/np.exp(lk)
def res(q):
    r=[(ip(g,v,q)-i)/(i+3) for g,v,i in P]; r+=[4*(ip(-10.5,250,q)/11.5-1),3*((ip(-10.4,250,q)-ip(-10.6,250,q))/.2/3.1-1),3*(5.3*(ip(-10.5,251,q)-ip(-10.5,249,q))/2-1)]; return r
s=least_squares(res,[16.5,1.35,np.log(800),90,0],bounds=([12,1,4,20,-.001],[30,1.7,10,400,1.5])); q=s.x
print('mu %.3f ex %.3f kg1 %.1f kp %.1f vct %.2f'%(q[0],q[1],np.exp(q[2]),q[3],q[4]))
for g,v,i in P+[(-10.5,250,11.5)]: print(g,v,i,round(ip(g,v,q),1))
print('gm',(ip(-10.4,250,q)-ip(-10.6,250,q))/.2,'rp',2/(ip(-10.5,251,q)-ip(-10.5,249,q)))
