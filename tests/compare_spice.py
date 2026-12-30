#!/usr/bin/env python3
"""Compares the real-time engine with ngspice.  usage: compare_spice.py <solder-spice binary> [plot.png]"""
import subprocess,sys,os,re,tempfile,time
import numpy as np
B=sys.argv[1]; here=os.path.dirname(os.path.abspath(__file__)); P=os.path.join(here,'..','presets')
cases=[('AA964 clean','01 Fender Princeton AA964.solder',.05,440,['Volume=4']),
       ('AA964 driven','01 Fender Princeton AA964.solder',.3,220,['Volume=8']),
       ('AA964 full','01 Fender Princeton AA964.solder',.5,110,['Volume=10']),
       ('AA964 3 kHz','01 Fender Princeton AA964.solder',.3,3000,['Volume=8']),
       ('AA1164 driven','02 Fender Princeton Reverb AA1164.solder',.1,330,['Volume=6','Reverb=0']),
       ('JCM800','04 Marshall JCM800 2203.solder',.02,220,['Preamp=5']),
       ('2203ZW','23 Marshall JCM800 2203 Zakk Wylde.solder',.02,220,['Preamp=5']),
       ('AC30','05 Vox AC30 Top Boost.solder',.05,330,[]),
       ('5F8-A','06 Fender Twin 5F8-A.solder',.2,220,[]),
       ('SIR #36','07 Marshall 1959 Slash SIR 34-36.solder',.01,220,['Gain=5','Gain 2=3']),
       ('AB763','09 Fender 65 Deluxe Reverb AB763.solder',.1,330,['Volume=5','Reverb=0']),
       ('AB763 normal','09 Fender 65 Deluxe Reverb AB763.solder',.1,220,['Normal channel=10','Normal volume=5','Reverb=0']),
       ('AB763 tremolo','09 Fender 65 Deluxe Reverb AB763.solder',.02,440,['Volume=4','Reverb=0','Vibrato=10','Speed=10','Intensity=10']),
       ('AC4','10 Vox AC4.solder',.1,220,['Volume=5']),
       ('AC4 full','10 Vox AC4.solder',.5,330,['Volume=10']),
       ('IIC+ rhythm','11 Mesa Boogie Mark IIC+.solder',.05,330,['Lead=0','Volume 1=5']),
       ('IIC+ lead','11 Mesa Boogie Mark IIC+.solder',.02,220,[]),
       ('SLO normal','12 Soldano SLO-100.solder',.1,330,['Overdrive=0','Crunch=10']),
       ('SLO overdrive','12 Soldano SLO-100.solder',.02,220,[]),
       ('5F6-A','13 Fender Bassman 5F6-A.solder',.2,220,[]),
       ('JTM45','14 Marshall JTM45.solder',.1,330,[]),
       ('1987','15 Marshall 1987 50 W Plexi.solder',.05,220,[]),
       ('DR103','16 Hiwatt DR103.solder',.2,330,[]),
       ('OR120','17 Orange OR120.solder',.05,220,[]),
       ('OR120 F.A.C.','17 Orange OR120.solder',.02,330,['F.A.C.=6','H.F. Drive=10']),
       ('5150 lead','18 Peavey 5150.solder',.005,220,['Lead Gain=4']),
       ('5150 rhythm','18 Peavey 5150.solder',.05,330,['Ultra=0','Rhythm Gain=4']),
       ('Twin Reverb','19 Fender Twin Reverb AB763.solder',.1,330,['Volume=5','Reverb=0']),
       ('Twin normal','19 Fender Twin Reverb AB763.solder',.2,220,['Normal channel=10','Normal volume=6','Normal bright=10','Reverb=0']),
       ('DC-30','20 Matchless DC-30.solder',.02,220,[]),
       ('DC-30 EF86','20 Matchless DC-30.solder',.03,330,['EF86 channel=10','Tone=8','Half power=10']),
       ('Recto red','21 Mesa Boogie Dual Rectifier.solder',.005,220,['Red Gain=4']),
       ('Recto orange','21 Mesa Boogie Dual Rectifier.solder',.01,330,['Red channel=0','Orange Gain=4','Tube rectifier=10']),
       ('Recto clean','21 Mesa Boogie Dual Rectifier.solder',.03,330,['Red channel=0','Clean mode=10']),
       ('Super Reverb','34 Fender Super Reverb AB763.solder',.1,330,['Volume=5','Reverb=0']),
       ('Super normal','34 Fender Super Reverb AB763.solder',.2,220,['Normal channel=10','Normal volume=6','Normal bright=10','Reverb=0']),
       ('AC15','35 Vox AC15.solder',.03,330,['Brilliance=10']),
       ('AC15 vibrato','35 Vox AC15.solder',.03,440,['Vib/Trem channel=10','Vib/Trem volume=6']),
       ('AC15 tremolo','35 Vox AC15.solder',.03,440,['Vib/Trem channel=10','Vib/Trem volume=6','Tremolo=10','Speed=10']),
       ('BE-100 BE','36 Friedman BE-100.solder',.01,220,['Gain=5']),
       ('BE-100 HBE','36 Friedman BE-100.solder',.005,220,['HBE=10','Gain=4','Sat=10','C45=10','Fat=10']),
       ('BE-100 clean','36 Friedman BE-100.solder',.1,330,['Clean channel=10','Clean Bright=10']),
       ('Thunderbolt','37 Supro Thunderbolt S6420.solder',.1,220,['Volume=7']),
       ('JC-120','22 Roland JC-120.solder',.1,330,['Chorus=0','Reverb=0','Volume=3']),
       ('JC-120 drive','22 Roland JC-120.solder',.05,220,['Chorus=0','Reverb=0','Distortion on=10','Distortion=7','Volume=1']),
       ('5E3','24 Fender Tweed Deluxe 5E3.solder',.05,220,[]),
       ('5E3 linked','24 Fender Tweed Deluxe 5E3.solder',.2,330,['Link channels=10','Bright volume=10','Normal volume=6','Tone=8']),
       ('Blues Junior','25 Fender Blues Junior.solder',.03,330,['Reverb=0']),
       ('Blues Jr fat','25 Fender Blues Junior.solder',.1,220,['Reverb=0','Fat=10','Volume=8']),
       ('SVT','26 Ampeg SVT.solder',.03,82,[]),
       ('SVT ultra','26 Ampeg SVT.solder',.1,220,['Bass select=10','Ultra high=10','Midrange=8','Mid select=0','Bright input=10']),
       ('2555 lead','27 Marshall Silver Jubilee 2555.solder',.01,220,[]),
       ('2555 rhythm','27 Marshall Silver Jubilee 2555.solder',.05,330,['Lead=0','Rhythm clip=10','Low power=10']),
       ('LA100BL','28 Laney Supergroup LA100BL.solder',.05,220,[]),
       ('Model T','29 Sunn Model T.solder',.05,220,[]),
       ('Two-Rock clean','38 Two-Rock Signature 83.solder',.1,220,['Reverb=0']),
       ('Two-Rock lead','38 Two-Rock Signature 83.solder',.02,330,['Reverb=0','Lead=10']),
       ('Two-Rock 35 W','38 Two-Rock Signature 83.solder',.1,220,['Reverb=0','35 W=10','EQ 2=10','Bright=10']),
       ('JMP-1 clean 1','39 Marshall JMP-1.solder',.05,330,['Channel=0','Gain=6']),
       ('JMP-1 clean 2','39 Marshall JMP-1.solder',.1,220,['Channel=3.33','Bass shift=10','Gain=9']),
       ('JMP-1 OD 1','39 Marshall JMP-1.solder',.02,220,[]),
       ('JMP-1 OD 2','39 Marshall JMP-1.solder',.02,330,['Channel=10','Bass shift=10','Gain=10','Treble=2','Middle=8','Bass=3','Presence=10']),
       ('Imperial rhythm','40 Tone King Imperial MK II.solder',.1,220,['Reverb=0']),
       ('Imperial lead','40 Tone King Imperial MK II.solder',.03,330,['Reverb=0','Lead=10']),
       ('Imperial full','40 Tone King Imperial MK II.solder',.05,220,['Reverb=0','Lead=10','Lead Volume=9','Mid-Bite=9']),
       ('Imperial tremolo','40 Tone King Imperial MK II.solder',.02,440,['Reverb=0','Tremolo=10','Rate=10','Depth=6']),
       ('Dumble clean','30 Dumble Overdrive Special.solder',.1,220,[]),
       ('Dumble overdrive','30 Dumble Overdrive Special.solder',.02,330,['Overdrive=10']),
       ('Express','31 Trainwreck Express.solder',.02,220,[]),
       ('Ecstasy red','32 Bogner Ecstasy.solder',.01,220,['Red Gain=4']),
       ('Ecstasy blue','32 Bogner Ecstasy.solder',.03,330,['Channel=5']),
       ('Ecstasy clean','32 Bogner Ecstasy.solder',.1,330,['Channel=0']),
       ('VH4 clean','33 Diezel VH4.solder',.1,330,['Channel=0']),
       ('VH4 channel 2','33 Diezel VH4.solder',.01,220,['Channel=3.33']),
       ('VH4 channel 3','33 Diezel VH4.solder',.005,220,[]),
       ('VH4 channel 4','33 Diezel VH4.solder',.002,220,['Channel=10']),
       ('TS-808','../pedals/01 Tube Screamer TS-808.solder',.1,330,['Drive=5']),
       ('TS-808 full','../pedals/01 Tube Screamer TS-808.solder',.3,1000,['Drive=10']),
       ('SD-1','../pedals/02 Boss SD-1 Super Overdrive.solder',.2,330,['Drive=7']),
       ('RAT','../pedals/03 ProCo RAT.solder',.02,330,['Distortion=5']),
       ('RAT full','../pedals/03 ProCo RAT.solder',.2,220,['Distortion=10']),
       ('Fuzz Face','../pedals/04 Fuzz Face.solder',.02,220,['Fuzz=5']),
       ('Fuzz Face full','../pedals/04 Fuzz Face.solder',.2,330,['Fuzz=10']),
       ('Starter pedal','../pedals/05 Starter pedal.solder',.1,330,['Drive=6']),
       ('Klon','../pedals/06 Klon Centaur.solder',.1,330,[]),
       ('Klon full','../pedals/06 Klon Centaur.solder',.2,330,['Gain=10','Treble=8']),
       ('ODR-Mini 2','../pedals/07 Nobels ODR-Mini 2.solder',.1,330,[]),
       ('ODR-Mini 2 full','../pedals/07 Nobels ODR-Mini 2.solder',.2,220,['Drive=10','Bass cut=5']),
       ('Rangemaster','../pedals/08 Dallas Rangemaster.solder',.1,440,['Boost=10']),
       ('Schaffer','../pedals/09 SoloDallas Schaffer Replica.solder',.1,330,[]),
       ('Schaffer full','../pedals/09 SoloDallas Schaffer Replica.solder',.3,330,['Boost=10','Limiter=8']),
       ('NS-2 open','../pedals/10 Boss NS-2 Noise Suppressor.solder',.1,330,[]),
       ('NS-2 half open','../pedals/10 Boss NS-2 Noise Suppressor.solder',.03,440,['Threshold=10'])]
if os.environ.get('ONLY'): cases=[c for c in cases if c[0] in os.environ['ONLY'].split(',')]
res=[]
for name,f,a,fr,k in cases:
    d=tempfile.mkdtemp(); T=.06
    row=[name]
    for fs in (96000,192000):
        pre=os.path.join(d,str(fs)); subprocess.run([B,os.path.join(P,f),str(a),str(fr),str(T),str(fs),pre,*k],check=True)
        t0=time.time(); deck=open(pre+'.cir').read(); net=re.search(r'\* output: (v\(\w+\))',deck).group(1)
        deck=deck.replace('.end\n',f'.control\nset filetype=ascii\nset wr_singlescale\nset numdgt=10\nrun\nwrdata {pre}.out {net}\nquit\n.endc\n.end\n'); open(pre+'.cir','w').write(deck)
        # When ngspice gives up ("timestep too small") or crawls, its other integration method or slightly looser tolerances get through
        for old,new in (('',''),('.tran','.options method=gear\n.tran'),('reltol=1e-5 abstol=1e-12 vntol=1e-7','reltol=1e-4 abstol=1e-11 vntol=1e-6')):
            open(pre+'.cir','w').write(deck.replace(old,new,1)); s=np.zeros((1,2))
            try: r=subprocess.run(['ngspice','-b',pre+'.cir'],capture_output=True,text=True,timeout=60)
            except subprocess.TimeoutExpired: continue
            if not os.path.exists(pre+'.out'): print(r.stdout[-2000:],r.stderr[-2000:]); sys.exit(1)
            s=np.loadtxt(pre+'.out')
            if s[-1,0]>=T*.99: break
        if s[-1,0]<T*.99: print(name,fs,'ngspice did not finish'); row.append(float('nan')); continue
        e=np.loadtxt(pre+'.txt'); ref=np.interp(e[:,0],s[:,0],s[:,1])
        m=e[:,0]>.005; err=e[m,1]-ref[m]
        row.append(100*np.sqrt(np.mean(err**2)/np.mean(ref[m]**2)))
        if fs==96000: keep=(e[:,0],e[:,1],ref); tt=time.time()-t0
    res.append((name,keep)); print(f'{name:15s} peak {np.abs(keep[2]).max():6.2f} V   RMS error vs ngspice: {row[1]:.3f}% at 96 kHz, {row[2]:.3f}% at 192 kHz   (ngspice took {tt:.1f} s for {T*1000:.0f} ms)',flush=True)
# Can this comparison see a mistake? Change one tube's mu by 5 % in the ngspice deck only.
d=tempfile.mkdtemp(); pre=os.path.join(d,'x'); subprocess.run([B,os.path.join(P,cases[0][1]),'.05','440','.03','96000',pre,'Volume=4'],check=True)
deck=open(pre+'.cir').read(); net=re.search(r'\* output: (v\(\w+\))',deck).group(1); deck=deck.replace('mu=101.264','mu=96.2',1).replace('.end\n',f'.control\nset wr_singlescale\nset numdgt=10\nrun\nwrdata {pre}.out {net}\nquit\n.endc\n.end\n'); open(pre+'.cir','w').write(deck); subprocess.run(['ngspice','-b',pre+'.cir'],capture_output=True)
s=np.loadtxt(pre+'.out'); e=np.loadtxt(pre+'.txt'); ref=np.interp(e[:,0],s[:,0],s[:,1]); print(f'sensitivity check: one tube 5% off gives {100*np.sqrt(np.mean((e[:,1]-ref)**2)/np.mean(ref**2)):.2f}% error')
if len(sys.argv)>2: np.save(sys.argv[2],np.array([np.array(k) for _,k in res]))
