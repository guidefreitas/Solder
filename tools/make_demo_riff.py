"""Synthesises the dry (DI) demo guitar riff: plucked strings with pick position, pickup position and pickup resonance."""
import numpy as np, soundfile as sf, os
from scipy.signal import lfilter, butter
SR=48000; rng=np.random.default_rng(5)
def pluck(midi,dur,vel=1.0,bright=.5,mute=False):
    f=440*2**((midi-69)/12); n=int(SR*dur); P=SR/f
    m=int(P)+1; ex=np.zeros(m+400); ex[:m]=rng.uniform(-1,1,m)*.35+np.sign(np.linspace(-1,1,m))*.65; ex[:m]-=ex[:m].mean()   # finger/pick displacement: mostly smooth, some scrape
    fc=(500+2300*bright*vel); c=np.exp(-2*np.pi*fc/SR); ex=lfilter([1-c],[1,-c],lfilter([1-c],[1,-c],ex))[:m]; ex-=ex.mean()   # harder picking is brighter
    k=max(1,int(P*.13)); e=np.zeros(n); e[:len(ex)]=ex; e[k:k+len(ex)]-=.95*ex                       # pick position comb
    s=.36 if midi>58 else .45; g=(.9992 if not mute else .965)**(1+max(0,(midi-52))/9); D=P-s; N=int(D); fr=D-N
    lp=np.convolve([1-fr,fr],[1-s,s])*g; a=np.zeros(N+len(lp)); a[0]=1; a[N:N+len(lp)]-=lp
    y=lfilter([1.0],a,e); q=int(P*.21); y[q:]-=.8*y[:-q].copy() if q else 0                           # pickup position comb
    r=int(.02*SR); y[-r:]*=np.linspace(1,0,r); return y*vel*np.minimum(1,np.arange(n)/40)
T=0.30; L=int(SR*10.6); out=np.zeros(L)
def add(t,*a,**k):
    y=pluck(*a,**k); i=int(t*SR); y=y[:max(0,L-i)]; out[i:i+len(y)]+=y
t=.05
for ch in ([45,52,55,60,64,67],[50,57,60,64,66,69]):                 # clean arpeggios: Am7, D9
    for i,(n,v) in enumerate(zip([ch[0],ch[2],ch[3],ch[4],ch[5],ch[4],ch[3],ch[2]],[.8,.5,.55,.6,.7,.55,.5,.5])): add(t+i*T*.75,n,1.9-i*.08,vel=v,bright=.55)
    t+=8*T*.75
lick=[(64,0,1,.7),(67,1,1,.85),(69,2,1.5,1),(72,3.5,.5,.8),(69,4,1,.9),(67,5,.5,.7),(64,5.5,1.5,.9),(62,7,.5,.7),(60,7.5,.5,.75),(57,8,3,1),(52,8,3,.6)]
for n,b,d,v in lick: add(t+b*T*.62,n,d*T*.62+.35,vel=v,bright=.7)
t+=11.5*T*.62
for ch,b,m in (([40,47,52,56,59,64],0,0),([40,47,52],2,1),([40,47,52],2.5,1),([43,50,55,59],3,0),([45,52,57,61,64],4.5,0),([45,52,57],6.5,1),([40,47,52,56,59,64],7,0)):
    for i,n in enumerate(ch): add(t+b*T*.9+i*.011,n,.18 if m else (2.6 if b==7 else 1.0),vel=1.0 if not m else .8,bright=.75,mute=bool(m))
b,a=butter(2,70/(SR/2),'high'); out=lfilter(b,a,out)
w=2*np.pi*3400/SR; al=np.sin(w)/(2*1.5); out=lfilter(np.array([1-np.cos(w),2*(1-np.cos(w)),1-np.cos(w)])/2/(1+al),[1,-2*np.cos(w)/(1+al),(1-al)/(1+al)],out)   # pickup + cable resonance
out*=.5/np.abs(out).max(); sf.write(os.path.join(os.path.dirname(os.path.abspath(__file__)),'..','assets','demo_riff.flac'),out,SR,subtype='PCM_16'); print(t, L/SR, np.sqrt(np.mean(out**2)))
