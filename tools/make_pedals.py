#!/usr/bin/env python3
"""Draws the factory pedals. Values: Tube Screamer and SD-1 from the factory drawings, RAT, Fuzz Face and Rangemaster from published part lists, Klon, Nobels and Schaffer from published tracings, NS-2 from the factory drawing."""
import os
from sheet import S
OUT=os.path.join(os.path.dirname(os.path.abspath(__file__)),'..','pedals')

def V(s,name,x,y,rot=2): s.net(x,y,name,rot)
def drop(s,kind,name,x,y0,v,to,**k):
    """Vertical part from (x,y0) down to a net name or, with to=None, ground."""
    s.wire((x,y0),(x,y0+2)); s.part(kind,name,x,y0+4,1,value=v,**k); s.wire((x,y0+6),(x,y0+7)); V(s,to,x,y0+7) if to else s.gnd(x,y0+7)

def overdrive(s,v):
    """Buffer, op-amp with diodes in its feedback, active tone control, level, buffer: the Tube Screamer and SD-1 share it."""
    n=v['n']; q=v['q']
    s.part('IN','J1',4,20,rs='1k')
    a,b=(('C',n['c1'],v['c1']),('R',n['r1'],v['r1'])); a,b=(b,a) if v.get('rfirst') else (a,b)
    s.wire((6,20),(7,20)); s.part(a[0],a[1],9,20,value=a[2]); s.wire((11,20),(12,20)); s.part(b[0],b[1],14,20,value=b[2]); s.wire((16,20),(20,20)); drop(s,'R',n['r2'],18,20,v['r2'],'4.5V')
    s.part('BJT',n['q1'],22,20,model=q); s.wire((22,18),(22,16)); s.net(22,16,'9V'); s.wire((22,22),(22,23)); drop(s,'R',n['r3'],22,23,'10k',None)
    s.wire((22,23),(25,23)); s.C(n['c2'],27,23,v['c2']); s.wire((29,23),(37,23)); drop(s,'R',n['r5'],30,23,v['r5'],'4.5V')
    s.part('OPAMP',n['u1'],40,22,2,True,model='4558',vcc='9',vee='0'); s.wire((43,22),(46,22))
    s.wire((37,21),(35,21)); s.wire((35,21),(35,28)); s.R(n['r4'],35,30,'4.7k',1); s.wire((35,32),(35,33)); s.C(n['c3'],35,35,'0.047u',1); s.wire((35,37),(35,38)); V(s,'4.5V',35,38)
    s.wire((35,21),(35,4),(36,4)); s.R(n['r6'],38,4,v['r6']); s.wire((40,4),(41,4)); s.part('POT',n['p1'],43,4,0,True,value=v['drive'],taper=v['taper'],mid='15',knob='Drive',order=1,set=3); s.wire((45,4),(46,4)); s.wire((43,6),(46,6)); s.wire((46,4),(46,22))
    if v['asym']:
        s.wire((35,10),(38,10)); s.part('D',n['d1'],40,10,model='1N4148'); s.wire((42,10),(46,10))
        s.wire((35,15),(36,15)); s.part('D',n['d2'],38,15,2,model='1N4148'); s.part('D',n['d3'],42,15,2,model='1N4148'); s.wire((40,15),(40,15)); s.wire((44,15),(46,15))
    else:
        s.wire((35,10),(38,10)); s.part('D',n['d1'],40,10,model='1N4148'); s.wire((42,10),(46,10)); s.wire((35,14),(38,14)); s.part('D',n['d2'],40,14,2,model='1N4148'); s.wire((42,14),(46,14))
        s.wire((35,18),(38,18)); s.C(n['c4'],40,18,'51p'); s.wire((42,18),(46,18))
    # tone
    s.wire((46,22),(48,22)); s.R(n['r7'],50,22,v['r7']); s.wire((52,22),(66,22)); drop(s,'C',n['c5'],54,22,v['c5'],v['c5to'])
    if v.get('r9'): drop(s,'R',n['r9'],60,22,v['r9'],'4.5V')
    s.part('OPAMP',n['u2'],69,21,2,True,model='4558',vcc='9',vee='0'); s.wire((72,21),(76,21))
    s.wire((66,20),(65,20),(65,16)); s.wire((57,22),(57,16),(59,16)); s.part('POT',n['p2'],61,16,2,value='20k',taper='linear',knob='Tone',order=2,set=5); s.wire((63,16),(67,16)); s.R(n['r10'],69,16,v['r10']); s.wire((71,16),(74,16),(74,21))
    if v.get('c6b'): s.wire((67,16),(67,12)); s.C(n['c6b'],69,12,v['c6b']); s.wire((71,12),(71,16)); s.wire((67,12),(67,12))
    s.wire((61,14),(61,12)); s.C(n['c6'],61,10,v['c6'],1); s.wire((61,8),(61,6),(59,6)); s.R(n['r8'],57,6,v['r8']); s.wire((55,6),(53,6),(53,8)); s.gnd(53,8)
    # level and output buffer
    s.C(n['c7'],78,21,'1u'); s.wire((80,21),(82,21)); s.R(n['r11'],84,21,v['r11']); s.wire((86,21),(90,21),(90,22)); s.part('POT',n['p3'],90,24,3,True,value=v['level'],taper='linear',knob='Level',order=3,set=v['set']); s.wire((90,26),(90,28)); V(s,'4.5V',90,28)
    x=94
    if v.get('r12'): s.wire((92,24),(94,24)); s.R(n['r12'],96,24,v['r12']); s.wire((98,24),(100,24)); x=100
    else: s.wire((92,24),(94,24))
    s.C(n['c8'],x+2,24,v['c8']); s.wire((x+4,24),(x+10,24)); drop(s,'R',n['r13'],x+7,24,v['r13'],'4.5V'); s.part('BJT',n['q2'],x+12,24,model=q); s.wire((x+12,22),(x+12,20)); s.net(x+12,20,'9V'); s.wire((x+12,26),(x+12,27)); drop(s,'R',n['r14'],x+12,27,'10k',None)
    s.wire((x+12,27),(x+15,27)); s.R(n['r15'],x+17,27,v['r15']); s.wire((x+19,27),(x+20,27)); s.C(n['c9'],x+22,27,v['c9']); s.wire((x+24,27),(x+31,27)); drop(s,'R',n['r16'],x+27,27,v['r16'],None); s.part('OUT','OUT1',x+33,27,fs='2')
    # supply
    s.net(6,44,'9V'); s.wire((6,44),(6,46)); s.part('VDC','B1',6,48,value='9',rs='1'); s.wire((6,50),(6,52)); s.gnd(6,52)
    s.net(14,44,'9V'); s.wire((14,44),(14,45)); s.R(n['rb1'],14,47,v['rb'],1); s.wire((14,49),(14,51)); s.R(n['rb2'],14,53,v['rb'],1); s.wire((14,55),(14,57)); s.gnd(14,57); s.wire((14,50),(20,50),(20,51)); s.C(n['cb'],20,53,'47u',1); s.wire((20,55),(20,57)); s.gnd(20,57); s.wire((20,50),(24,50)); s.net(24,50,'4.5V',1)
    s.net(33,44,'9V'); s.wire((33,44),(33,46)); s.C(n['cv'],33,48,'100u',1); s.wire((33,50),(33,52)); s.gnd(33,52)

# ------------------------------------------------------------------ Tube Screamer TS-808
s=S('Tube Screamer TS-808','Ibanez\'s first green overdrive, 1979. An op-amp with a pair of diodes in its feedback loop: the diodes round off the peaks while the clean signal stays mixed in underneath. Bass below about 720 Hz isn\'t boosted, which is why it tightens up a loud amp.\n\nEvery value and part number is from the original TS-808 drawing (MP-D01201A). The electronic bypass switch is left out: use the footswitch on the Pedals page. For a TS9, set R114 to 470 and R115 to 100k.\n\nThe tone pot is a special G taper on the drawing; here it\'s linear.',pedal=True)
overdrive(s,dict(q='2SC1815',set=4,c1='0.02u',r1='1k',r2='510k',c2='1u',r5='10k',r6='51k',drive='500k',taper='audio',asym=False,r7='1k',c5='0.22u',c5to=None,r9='10k',r10='1k',c6='0.22u',r8='220',r11='1k',level='100k',c8='0.1u',r13='510k',r15='100',c9='10u',r16='10k',rb='10k',
 n=dict(c1='C101',r1='R101',r2='R102',q1='Q101',r3='R103',c2='C102',r5='R105',u1='IC101A',r4='R104',c3='C103',r6='R106',p1='VR1',d1='D102',d2='D101',c4='C104',r7='R107',c5='C105',r9='R109',u2='IC101B',p2='VR2',r10='R110',c6='C106',r8='R108',c7='C107',r11='R111',p3='VR3',c8='C108',r13='R112',q2='Q103',r14='R113',r15='R114',c9='C109',r16='R115',rb1='R133',rb2='R132',cb='C116',cv='C117')))
s.save('01 Tube Screamer TS-808.solder',OUT)

# ------------------------------------------------------------------ Boss SD-1
s=S('Boss SD-1 Super Overdrive','Boss, 1981. The same idea as a Tube Screamer with one difference that matters: one diode one way and two the other, so the two halves of the wave clip at different levels.\n\nEvery value is from Boss\'s SD-1 drawing. It doesn\'t name the transistors or diodes, so 2SC1815 and 1N4148 stand in for Q5, Q6 and D4 to D6. The electronic bypass switch is left out: use the footswitch on the Pedals page.\n\nThe tone pot is a special W taper on the drawing; here it\'s linear.',pedal=True)
overdrive(s,dict(q='2SC1815',set=3,rfirst=True,c1='0.047u',r1='10k',r2='470k',c2='0.018u',r5='100k',r6='33k',drive='1M',taper='linear',asym=True,r7='10k',c5='0.018u',c5to='4.5V',r10='10k',c6b='0.01u',c6='0.027u',r8='470',r11='4.7k',level='10k',r12='22k',c8='0.047u',r13='1M',r15='1k',c9='1u',r16='100k',rb='33k',
 n=dict(c1='C1',r1='R1',r2='R2',q1='Q5',r3='R3',c2='C2',r5='R4',u1='IC1A',r4='R6',c3='C3',r6='R5',p1='VR1',d1='D4',d2='D5',d3='D6',r7='R7',c5='C4',u2='IC1B',p2='VR3',r10='R9',c6b='C6',c6='C5',r8='R8',c7='C7',r11='R10',p3='VR2',r12='R11',c8='C8',r13='R12',q2='Q6',r14='R15',r15='R16',c9='C10',r16='R17',rb1='R18',rb2='R19',cb='C11',cv='C17')))
s.save('02 Boss SD-1 Super Overdrive.solder',OUT)

# ------------------------------------------------------------------ RAT
s=S('ProCo RAT','ProCo\'s distortion, in the late-1970s to 1980s form with the LM308. The op-amp runs at up to 67 dB of gain, far more than it can manage at high frequencies, and its slow slew rate (0.3 V/us) blurs fast edges before two diodes clip the result to ground. The Filter knob works backwards: up is darker.\n\nValues are from the published parts lists (ElectroSmash and Tonepad agree on them). The LM308 is modelled with its 30 pF compensation capacitor: 1 MHz, 0.3 V/us. To hear a later RAT, change U1 to OP07.\n\nQ1\'s pinch-off voltage varies a lot between real 2N5458s; this one is typical.',pedal=True)
s.part('IN','J1',4,20,rs='1k'); s.wire((6,20),(11,20)); drop(s,'R','R1',8,20,'1M',None); s.C('C1',13,20,'22n'); s.wire((15,20),(20,20)); drop(s,'R','R2',18,20,'1M','4.5V'); s.R('R3',22,20,'1k'); s.wire((24,20),(34,20)); drop(s,'C','C2',27,20,'1n',None)
s.part('OPAMP','U1',37,19,2,True,model='LM308',vcc='9',vee='0'); s.wire((40,19),(44,19)); s.wire((34,18),(32,18)); s.wire((32,18),(32,26)); s.wire((32,26),(32,27)); s.wire((32,26),(38,26),(38,27)); s.R('R4',32,29,'47',1); s.wire((32,31),(32,32)); s.C('C5',32,34,'2.2u',1); s.wire((32,36),(32,37)); s.gnd(32,37)
s.R('R5',38,29,'560',1); s.wire((38,31),(38,32)); s.C('C6',38,34,'4.7u',1); s.wire((38,36),(38,37)); s.gnd(38,37)
s.wire((32,18),(32,7),(35,7)); s.part('POT','P1',37,7,0,True,value='100k',taper='audio',mid='15',knob='Distortion',order=1,set=3); s.wire((39,7),(42,7)); s.wire((37,9),(42,9)); s.wire((42,7),(42,19)); s.wire((32,13),(35,13)); s.C('C4',37,13,'100p'); s.wire((39,13),(42,13))
s.C('C7',46,19,'4.7u'); s.wire((48,19),(49,19)); s.R('R6',51,19,'1k'); s.wire((53,19),(66,19)); s.wire((56,19),(56,21)); s.part('D','D1',56,23,1,model='1N914'); s.wire((56,25),(56,27)); s.gnd(56,27); s.wire((61,19),(61,21)); s.part('D','D2',61,23,3,model='1N914'); s.wire((61,25),(61,27)); s.gnd(61,27)
s.part('POT','P2',68,19,0,True,value='100k',taper='audio',mid='15',knob='Filter',order=2,set=3); s.wire((70,19),(72,19)); s.wire((68,21),(71,21),(71,19)); s.R('R7',74,19,'1.5k'); s.wire((76,19),(81,19)); drop(s,'C','C8',78,19,'3.3n',None)
s.C('C9',83,19,'22n'); s.wire((85,19),(90,19)); drop(s,'R','R8',87,19,'1M',None); s.part('JFET','Q1',92,19,model='2N5458'); s.wire((92,17),(92,15)); s.net(92,15,'9V'); s.wire((92,21),(92,22)); drop(s,'R','R9',92,22,'10k',None); s.wire((92,22),(95,22)); s.C('C10',97,22,'1u'); s.wire((99,22),(103,22),(103,23))
s.part('POT','P3',103,25,3,True,value='100k',taper='audio',mid='15',knob='Volume',order=3,set=5); s.wire((103,27),(103,29)); s.gnd(103,29); s.wire((105,25),(111,25)); s.part('OUT','OUT1',113,25,fs='2'); drop(s,'R','RL',108,25,'1M',None)
s.net(6,44,'BAT'); s.wire((6,44),(6,46)); s.part('VDC','B1',6,48,value='9',rs='1'); s.wire((6,50),(6,52)); s.gnd(6,52)
s.net(13,44,'BAT',3); s.wire((13,44),(14,44)); s.R('R10',16,44,'47'); s.wire((18,44),(28,44)); s.net(28,44,'9V',1); s.wire((20,44),(20,46)); s.C('C11',20,48,'100u',1); s.wire((20,50),(20,52)); s.gnd(20,52); s.wire((25,44),(25,46)); s.C('C12',25,48,'0.1u',1); s.wire((25,50),(25,52)); s.gnd(25,52)
s.net(38,43,'9V'); s.wire((38,43),(38,44)); s.R('R11',38,46,'100k',1); s.wire((38,48),(38,50)); s.R('R12',38,52,'100k',1); s.wire((38,54),(38,56)); s.gnd(38,56); s.wire((38,49),(44,49),(44,50)); s.C('C13',44,52,'1u',1); s.wire((44,54),(44,56)); s.gnd(44,56); s.wire((44,49),(48,49)); s.net(48,49,'4.5V',1)
s.save('03 ProCo RAT.solder',OUT)

# ------------------------------------------------------------------ Fuzz Face
s=S('Fuzz Face (germanium)','Arbiter, 1966: two germanium transistors and eleven parts. It runs on a negative rail, because AC128s are PNP.\n\nValues are from the published parts list (ElectroSmash); the transistor gains, 72 and 120, are within the matched range it recommends and put Q2\'s collector near -4.5 V.\n\nIts input loads the guitar heavily, and that\'s part of the sound. So the drawing includes the guitar: RP and LP are the resistance and inductance of a typical single-coil pickup, and Guitar is its volume knob. Turn it down a little and the fuzz cleans up. If a buffered pedal comes first, set RP to 100 and LP to 1u.\n\nReal ones vary wildly. Try the Parts page. For a silicon version, use NPN BC108C and turn the battery around.',pedal=True)
s.part('IN','J1',4,20,rs='100'); s.wire((6,20),(7,20)); s.R('RP',9,20,'6k'); s.wire((11,20),(12,20)); s.part('L','LP',14,20,value='2.5',r='1'); s.wire((16,20),(20,20),(20,21)); s.part('POT','GV',20,23,3,True,value='250k',taper='audio',mid='15',knob='Guitar',order=1,set=10); s.wire((20,25),(20,27)); s.gnd(20,27)
s.wire((22,23),(25,23)); s.C('C1',27,23,'2.2u'); s.wire((29,23),(34,23)); s.part('BJT','Q1',36,23,model='AC128',tweak='bf=72'); s.wire((36,25),(36,32)); s.gnd(36,32); s.wire((36,21),(36,14)); s.R('R1',36,12,'33k',1); s.wire((36,10),(36,8)); s.net(36,8,'-9V')
s.wire((36,18),(46,18)); s.part('BJT','Q2',48,18,model='AC128',tweak='bf=120'); s.wire((48,16),(48,15)); s.R('R3',48,13,'8.2k',1); s.wire((48,11),(48,9)); s.R('R2',48,7,'470',1); s.wire((48,5),(48,4)); s.net(48,4,'-9V')
s.wire((48,20),(48,28)); s.wire((48,27),(44,27)); s.R('R4',42,27,'100k'); s.wire((40,27),(31,27),(31,23))
s.part('POT','P1',48,30,3,True,value='1k',taper='linear',knob='Fuzz',order=2,set=6); s.wire((48,32),(48,34)); s.gnd(48,34); s.wire((50,30),(54,30)); drop(s,'C','C2',54,30,'20u',None)
s.wire((48,10),(53,10)); s.C('C3',55,10,'10n'); s.wire((57,10),(62,10),(62,12)); s.part('POT','P2',62,14,3,True,value='500k',taper='audio',mid='15',knob='Volume',order=3,set=7.5); s.wire((62,16),(62,18)); s.gnd(62,18); s.wire((64,14),(71,14)); drop(s,'R','RL',68,14,'1M',None); s.part('OUT','OUT1',73,14,fs='2')
s.gnd(12,38); s.wire((12,38),(8,38),(8,40)); s.part('VDC','B1',8,42,value='9',rs='1'); s.wire((8,44),(8,46)); s.net(8,46,'-9V',2)
s.save('04 Fuzz Face.solder',OUT)

# ------------------------------------------------------------------ Starter
s=S('Starter pedal','A small, complete distortion pedal to build on: input, an op-amp gain stage with a Drive knob, two clipping diodes, a Level knob and the output. The 9 V battery and its 4.5 V midpoint are at the bottom.\n\nThings to try: another diode in series on one side (uneven clipping), 1N34A germanium diodes (softer, quieter), a bigger C3 (more bass into the clipping), or moving the diodes into the op-amp\'s feedback, from U1\'s output to its minus input, for a Tube Screamer style overdrive.\n\nA pedal needs one Guitar input and one Output probe. Give a pot or switch a name and it becomes a control, up to eight.',pedal=True)
s.part('IN','J1',4,20,rs='1k'); s.wire((6,20),(11,20)); drop(s,'R','R1',8,20,'1M',None); s.C('C1',13,20,'0.047u'); s.wire((15,20),(24,20)); drop(s,'R','R2',19,20,'1M','4.5V')
s.part('OPAMP','U1',27,19,2,True,model='TL072',vcc='9',vee='0'); s.wire((30,19),(36,19)); s.wire((24,18),(23,18)); s.wire((23,18),(23,9),(24,9)); s.R('R4',26,9,'10k'); s.wire((28,9),(29,9)); s.part('POT','P1',31,9,0,True,value='500k',taper='audio',mid='15',knob='Drive',order=1,set=3); s.wire((33,9),(34,9)); s.wire((31,11),(34,11)); s.wire((34,9),(34,19))
s.wire((23,14),(26,14)); s.C('C2',28,14,'47p'); s.wire((30,14),(34,14)); s.wire((23,18),(23,25)); s.R('R3',23,27,'2.2k',1); s.wire((23,29),(23,31)); s.C('C3',23,33,'0.1u',1); s.wire((23,35),(23,37)); s.gnd(23,37)
s.C('C4',38,19,'1u'); s.wire((40,19),(41,19)); s.R('R5',43,19,'2.2k'); s.wire((45,19),(66,19),(66,20)); s.wire((48,19),(48,21)); s.part('D','D1',48,23,1,model='1N4148'); s.wire((48,25),(48,27)); s.gnd(48,27); s.wire((53,19),(53,21)); s.part('D','D2',53,23,3,model='1N4148'); s.wire((53,25),(53,27)); s.gnd(53,27); drop(s,'C','C5',58,19,'10n',None)
s.part('POT','P2',66,22,3,True,value='100k',taper='audio',mid='15',knob='Level',order=2,set=5.5); s.wire((66,24),(66,26)); s.gnd(66,26); s.wire((68,22),(73,22)); s.part('OUT','OUT1',75,22,fs='2')
s.net(6,42,'9V'); s.wire((6,42),(6,44)); s.part('VDC','B1',6,46,value='9',rs='1'); s.wire((6,48),(6,50)); s.gnd(6,50)
s.net(15,42,'9V'); s.wire((15,42),(15,43)); s.R('R6',15,45,'10k',1); s.wire((15,47),(15,49)); s.R('R7',15,51,'10k',1); s.wire((15,53),(15,55)); s.gnd(15,55); s.wire((15,48),(21,48),(21,49)); s.C('C6',21,51,'47u',1); s.wire((21,53),(21,55)); s.gnd(21,55); s.wire((21,48),(25,48)); s.net(25,48,'4.5V',1)
s.save('05 Starter pedal.solder',OUT)

def col(s,x,y0,to,*parts):
    """Parts in series, straight down from (x,y0) to a net name or, with to=None, ground."""
    s.wire((x,y0),(x,y0+2)); y=y0+2
    for i,(kind,name,v) in enumerate(parts):
        if i: s.wire((x,y),(x,y+1)); y+=1
        s.part(kind,name,x,y+2,1,value=v); y+=4
    s.wire((x,y),(x,y+2)); V(s,to,x,y+2) if to else s.gnd(x,y+2)
def supply(s,y,r1,r2,c,v,cv=None):
    """9 V battery and its midpoint: r1, r2 and c are (name, value)."""
    s.net(6,y,'9V'); s.wire((6,y),(6,y+2)); s.part('VDC','B1',6,y+4,value='9',rs='1'); s.wire((6,y+6),(6,y+8)); s.gnd(6,y+8)
    s.net(15,y,'9V'); s.wire((15,y),(15,y+1)); s.R(r1[0],15,y+3,r1[1],1); s.wire((15,y+5),(15,y+7)); s.R(r2[0],15,y+9,r2[1],1); s.wire((15,y+11),(15,y+13)); s.gnd(15,y+13)
    s.wire((15,y+6),(21,y+6),(21,y+7)); s.C(c[0],21,y+9,c[1],1); s.wire((21,y+11),(21,y+13)); s.gnd(21,y+13); s.wire((21,y+6),(25,y+6)); s.net(25,y+6,v,1)
    if cv: s.net(34,y,'9V'); s.wire((34,y),(34,y+2)); s.C(cv[0],34,y+4,cv[1],1); s.wire((34,y+6),(34,y+8)); s.gnd(34,y+8)

# ------------------------------------------------------------------ Klon Centaur
s=S('Klon Centaur','Bill Finnegan\'s overdrive, 1994. Three versions of the guitar are added together: one clipped by germanium diodes, one clean and full, and one with only the bass. The Gain knob is two pots on one shaft, so as the clipped sound comes up the clean one goes down.\n\nValues are from a published tracing; the circuit board of an open clone, checked part by part, agrees with it. The last two op-amps run on about +17 V and -9 V from a voltage converter chip, which is why it stays so clear when it\'s loud. That chip isn\'t drawn: the rails are typed into U2A and U2B.\n\nThe diodes in the real ones are an unnamed germanium type; 1N34A is the usual stand-in and it matters less than its reputation. R26 is part of the original\'s pop suppression and leaks a trace of the clean signal to the output.\n\nOutput starts at 1 because that\'s about as loud as bypass: like the real one, it has a lot of volume in reserve.',pedal=True)
s.part('IN','J1',4,24,rs='1k'); s.wire((6,24),(7,24)); s.R('R1',9,24,'10k'); s.wire((11,24),(12,24)); s.C('C1',14,24,'0.1u'); s.wire((16,24),(21,24)); drop(s,'R','R2',18,24,'1M','4.5V')
s.part('OPAMP','U1A',24,23,2,True,model='TL072',vcc='9',vee='0'); s.wire((21,22),(20,22),(20,18),(29,18),(29,23)); s.wire((27,23),(34,23))
s.wire((31,23),(31,6),(32,6)); s.C('C2',34,6,'4.7u'); s.wire((36,6),(40,6)); drop(s,'R','R3',38,6,'100k',None); s.R('R4',42,6,'560'); s.wire((44,6),(144,6)); s.R('R26',146,6,'68k'); s.wire((148,6),(156,6),(156,30))
s.C('C3',36,23,'0.1u'); s.wire((38,23),(42,23)); s.R('R6',44,23,'10k'); s.wire((46,23),(54,23)); s.wire((41,23),(41,20),(42,20)); s.C('C5',44,20,'68n'); s.wire((46,20),(47,20),(47,23))
s.wire((41,20),(41,12),(42,12)); s.R('R7',44,12,'1.5k'); s.wire((46,12),(91,12)); drop(s,'C','C16',50,12,'1u',None); s.R('R19',93,12,'15k'); s.wire((95,12),(98,12),(98,24))
s.part('OPAMP','U1B',57,24,model='TL072',vcc='9',vee='0'); s.wire((60,24),(62,24)); s.wire((49,23),(49,28)); s.part('POT','P1A',49,30,1,True,value='100k',taper='linear',knob='Gain',order=1,set=3); s.wire((47,30),(46,30)); s.net(46,30,'4.5V',3)
s.wire((49,32),(49,33)); s.R('R10',49,35,'2k',1); s.wire((49,37),(49,40),(53,40)); s.R('R11',55,40,'15k'); s.wire((57,40),(60,40)); s.wire((49,40),(49,43),(53,43)); s.C('C7',55,43,'82n'); s.wire((57,43),(60,43),(60,40),(60,37),(54,37),(54,25))
s.wire((54,31),(56,31)); s.R('R12',58,31,'422k'); s.wire((60,31),(62,31)); s.wire((54,34),(56,34)); s.C('C8',58,34,'390p'); s.wire((60,34),(62,34),(62,24))
s.C('C9',64,24,'1u'); s.wire((66,24),(67,24)); s.R('R13',69,24,'1k'); s.wire((71,24),(82,24)); s.wire((74,24),(74,26)); s.part('D','D2',74,28,3,model='1N34A'); s.wire((74,30),(74,32)); s.gnd(74,32); s.wire((79,24),(79,26)); s.part('D','D3',79,28,1,model='1N34A'); s.wire((79,30),(79,32)); s.gnd(79,32)
s.C('C10',84,24,'1u'); s.wire((86,24),(91,24)); s.R('R16',93,24,'47k'); s.wire((95,24),(104,24)); s.wire((88,24),(88,27)); s.C('C11',88,29,'2.2n',1); s.wire((88,31),(88,33)); s.R('R15',88,35,'22k',1); s.wire((88,37),(88,46))
s.wire((98,24),(98,32)); s.R('R17',98,34,'2k',1); s.wire((98,36),(98,46)); s.wire((98,31),(103,31),(103,32)); s.C('C12',103,34,'27n',1); s.wire((103,36),(103,37)); s.R('R18',103,39,'2k',1); s.wire((103,41),(103,46))
s.wire((31,23),(31,28)); s.R('R5',31,30,'5.1k',1); s.wire((31,27),(35,27),(35,28)); s.C('C4',35,30,'68n',1); s.wire((35,32),(35,33),(31,33)); s.wire((31,32),(31,38)); s.R('R8',31,40,'1.5k',1); s.wire((31,42),(31,49))
s.wire((31,37),(43,37),(43,41)); s.wire((35,37),(35,38)); s.C('C6',35,40,'0.39u',1); s.wire((35,42),(35,43)); s.R('R9',35,45,'1k',1); s.wire((35,47),(35,49)); s.part('POT','P1B',43,43,3,value='100k',taper='linear',knob='Gain',order=1,set=3); s.wire((43,45),(43,49),(31,49),(31,50)); V(s,'4.5V',31,50); s.wire((45,43),(46,43),(46,46),(103,46))
s.part('OPAMP','U2A',107,25,2,True,model='TL072',vcc='17',vee='-9'); s.wire((104,26),(104,27)); V(s,'4.5V',104,27); s.wire((101,24),(101,16),(105,16)); s.R('R20',107,16,'392k'); s.wire((109,16),(112,16)); s.wire((101,16),(101,11),(105,11)); s.C('C13',107,11,'820p'); s.wire((109,11),(112,11),(112,25))
s.wire((110,25),(118,25)); s.R('R22',120,25,'100k'); s.wire((122,25),(127,25)); s.wire((115,25),(115,28)); s.R('R21',115,30,'1.8k',1); s.wire((115,32),(115,33)); s.part('POT','P2',115,35,3,True,value='10k',taper='linear',knob='Treble',order=2,set=5); s.wire((117,35),(119,35)); s.C('C14',121,35,'3.9n'); s.wire((123,35),(124,35),(124,25))
s.part('OPAMP','U2B',130,26,2,True,model='TL072',vcc='17',vee='-9'); s.wire((127,27),(127,29)); V(s,'4.5V',127,29); s.wire((126,25),(126,18),(128,18)); s.R('R24',130,18,'100k'); s.wire((132,18),(136,18),(136,26),(136,41)); s.wire((115,37),(115,41),(118,41)); s.R('R23',120,41,'4.7k'); s.wire((122,41),(136,41))
s.wire((133,26),(139,26)); s.C('C15',141,26,'4.7u'); s.wire((143,26),(144,26)); s.R('R25',146,26,'560'); s.wire((148,26),(151,26),(151,28)); s.part('POT','P3',151,30,3,True,value='10k',taper='linear',knob='Output',order=3,set=1); s.wire((151,32),(151,34)); s.gnd(151,34); s.wire((153,30),(163,30)); drop(s,'R','R28',159,30,'100k',None); s.part('OUT','OUT1',165,30,fs='2')
supply(s,56,('R29','27k'),('R30','27k'),('C18','47u'),'4.5V',('C17','47u'))
s.save('06 Klon Centaur.solder',OUT)

# ------------------------------------------------------------------ Nobels ODR-Mini 2
s=S('Nobels ODR-Mini 2','The small Nobels Natural Overdrive with a bass control. Diodes round the signal off inside the first op-amp\'s feedback, two more clip it to ground, and the unusual Spectrum knob moves the low mids and the highs together.\n\nBass cut works the way the Nobels manual describes: fully left the whole bass passes, to the right it\'s cut before the distortion.\n\nThere is no published schematic of the Mini 2 itself. This is the ODR-1 it\'s based on, from Aion FX\'s tracing, with the low cut from Aion\'s tracing of the Nordland ODR-C, the later version by the ODR-1\'s own designer. Which bass parts Nobels fitted is an assumption. The electronic bypass switch is left out: use the footswitch on the Pedals page.',pedal=True)
s.dy=4
s.part('IN','J1',4,24,rs='1k'); s.wire((6,24),(7,24)); s.R('R1',9,24,'33k'); s.wire((11,24),(16,24)); drop(s,'R','R2',13,24,'1M',None); s.part('JFET','Q1',18,24,model='2N5457'); s.wire((18,22),(18,20)); s.net(18,20,'9V'); s.wire((18,26),(18,27)); drop(s,'R','R3',18,27,'3.3k',None)
s.wire((18,27),(22,27)); s.C('C1',24,27,'68n'); s.wire((26,27),(27,27)); s.R('R4',29,27,'2.7k'); s.wire((31,27),(42,27)); drop(s,'R','R5',33,27,'10k','4.5V'); drop(s,'C','C2',38,27,'22n',None)
s.part('OPAMP','U1A',45,28,model='4558',vcc='9',vee='0'); s.wire((42,29),(41,29),(41,46),(42,46)); s.wire((48,28),(54,28)); s.wire((51,28),(51,48))
s.wire((41,35),(43,35)); s.C('C3',45,35,'120p'); s.wire((47,35),(51,35)); s.wire((41,38),(43,38)); s.part('D','D2',45,38,model='1N4148'); s.wire((47,38),(51,38)); s.wire((41,41),(43,41)); s.part('D','D3',45,41,2,model='1N4148'); s.wire((47,41),(51,41))
s.R('R6',44,46,'1.8k'); s.part('POT','P1',48,46,0,True,value='250k',taper='audio',mid='15',knob='Drive',order=1,set=3); s.wire((50,46),(51,46)); s.wire((48,48),(51,48))
s.wire((41,44),(34,44)); col(s,37,44,None,('R','R7','820'),('C','C4','82n')); s.C('C5',32,44,'220n'); s.wire((30,44),(26,44)); col(s,28,44,None,('R','R8','1.5k'),('C','C6','2.2u'))
s.part('POT','P4',24,44,2,True,value='25k',taper='linear',knob='Bass cut',order=3,set=3); s.wire((24,42),(24,40),(41,40)); s.wire((22,44),(19,44)); col(s,19,44,None,('R','R9','2.2k'),('C','C7','220n'))
s.C('C8',56,28,'2.2u'); s.wire((58,28),(59,28)); s.R('R10',61,28,'12k'); s.wire((63,28),(77,28)); drop(s,'C','C9',66,28,'2.7n',None); s.wire((70,28),(70,30)); s.part('D','D4',70,32,1,model='1N4148'); s.wire((70,34),(70,36),(76,36),(76,34)); s.wire((76,28),(76,30)); s.part('D','D5',76,32,3,model='1N4148'); s.wire((72,36),(72,37)); V(s,'4.5V',72,37)
s.R('R12',79,28,'39k'); s.wire((81,28),(91,28)); s.wire((84,28),(84,30)); s.C('C10',84,32,'82n',1); s.wire((84,34),(84,36)); drop(s,'C','C11',84,36,'1n',None); s.wire((84,36),(88,36)); drop(s,'R','R13',88,36,'12k',None)
s.R('R14',93,28,'10k'); s.wire((95,28),(123,28)); drop(s,'R','R22',98,28,'43k','4.5V'); s.wire((101,28),(101,16),(102,16)); s.wire((101,20),(102,20)); s.R('R15',104,20,'5.1k'); s.C('C13',104,16,'22n'); s.wire((106,16),(107,16),(107,20)); s.wire((106,20),(109,20))
s.part('POT','P2',111,20,2,value='30k',taper='linear',knob='Spectrum',order=2,set=5); s.wire((113,20),(115,20)); s.R('R21',117,20,'1.2k'); s.wire((119,20),(122,20),(124,20)); s.wire((111,18),(111,8),(96,8)); drop(s,'C','C14',98,8,'27n',None); s.C('C15',94,8,'100n'); s.wire((92,8),(88,8)); s.C('C16',86,8,'8.2n'); s.wire((84,8),(80,8))
s.part('BJT','Q2',78,8,0,True,model='2N5088'); s.wire((78,6),(78,4)); s.net(78,4,'9V'); s.wire((82,8),(82,6)); s.R('R19',82,4,'150k',1); s.wire((82,2),(82,1)); s.net(82,1,'4.5V'); s.wire((90,8),(90,13),(88,13)); s.R('R18',86,13,'2.2k'); s.wire((84,13),(78,13)); s.wire((78,10),(78,13)); drop(s,'R','R20',78,13,'3.3k',None)
s.part('OPAMP','U1B',126,27,2,True,model='4558',vcc='9',vee='0'); s.wire((123,26),(122,26),(122,12)); s.R('R29',122,10,'10k',1); s.wire((122,8),(122,7)); s.net(122,7,'4.5V'); s.R('R30',126,20,'20k'); s.wire((128,20),(132,20)); s.wire((122,15),(124,15)); s.C('C19',126,15,'560p'); s.wire((128,15),(132,15),(132,27)); s.wire((129,27),(134,27))
s.R('R31',136,27,'4.7k'); s.wire((138,27),(146,27)); drop(s,'C','C21',141,27,'8.2n',None); s.part('OPAMP','U2A',149,28,model='4558',vcc='9',vee='0'); s.wire((146,29),(145,29),(145,41),(147,41)); s.wire((152,28),(160,28)); s.net(160,28,'To Level',1); s.wire((158,28),(158,41),(156,41))
s.wire((145,35),(147,35)); s.C('C22',149,35,'4.7n'); s.wire((151,35),(158,35)); s.wire((145,38),(147,38)); s.R('R32',149,38,'22k'); s.wire((151,38),(158,38)); s.R('R33',149,41,'5.1k'); s.wire((151,41),(152,41)); s.C('C23',154,41,'82n'); col(s,145,41,None,('R','R34','1.2k'),('C','C24','1u'))
s.dx=-68; s.dy=36; s.net(158,28,'To Level',3); s.wire((158,28),(160,28)); s.C('C25',162,28,'2.2u'); s.wire((164,28),(167,28)); s.part('POT','P3',167,30,3,True,value='50k',taper='audio',mid='15',knob='Level',order=4,set=5.6); s.wire((167,32),(167,34)); V(s,'4.5V',167,34); s.wire((169,30),(171,30)); s.C('C26',173,30,'0.47u'); s.wire((175,30),(181,30)); drop(s,'R','R37',178,30,'150k','4.5V')
s.part('OPAMP','U2B',184,29,2,True,model='4558',vcc='9',vee='0'); s.wire((181,28),(181,25),(189,25),(189,29)); s.wire((187,29),(192,29)); s.C('C27',194,29,'3.3u'); s.wire((196,29),(203,29)); drop(s,'R','R40',199,29,'150k',None); s.part('OUT','OUT1',205,29,fs='2'); s.dx=0; s.dy=4
supply(s,62,('R38','15k'),('R39','15k'),('C28','47u'),'4.5V',('C29','100u'))
s.save('07 Nobels ODR-Mini 2.solder',OUT)

# ------------------------------------------------------------------ Rangemaster
s=S('Dallas Rangemaster','The treble booster of 1965: one germanium transistor in a box that sat on top of the amp. It has no distortion of its own to speak of at first; it makes the upper mids and treble much louder, so the amp distorts instead. Use it into an amp that is already close to breaking up.\n\nValues are from the published parts list (ElectroSmash). The small input capacitor, C1, is what removes the bass: 10n makes it a mid booster and 47n a full-range one. The OC44\'s gain of 100 is an estimate within the range usually recommended, and puts its collector near the usual -7 V.\n\nIts input loads the guitar heavily, and that\'s part of the sound. So the drawing includes the guitar: RP and LP are the resistance and inductance of a typical single-coil pickup, and Guitar is its volume knob. If a buffered pedal comes first, set RP to 100 and LP to 1u.\n\nBoost is louder than bypass on purpose.',pedal=True)
s.part('IN','J1',4,20,rs='100'); s.wire((6,20),(7,20)); s.R('RP',9,20,'6k'); s.wire((11,20),(12,20)); s.part('L','LP',14,20,value='2.5',r='1'); s.wire((16,20),(20,20),(20,21)); s.part('POT','GV',20,23,3,True,value='250k',taper='audio',mid='15',knob='Guitar',order=1,set=10); s.wire((20,25),(20,27)); s.gnd(20,27)
s.wire((22,23),(25,23)); s.C('C1',27,23,'5n'); s.wire((29,23),(38,23)); s.wire((33,23),(33,20)); s.R('R1',33,18,'470k',1); s.wire((33,16),(33,14)); s.net(33,14,'-9V'); drop(s,'R','R2',33,23,'68k',None)
s.part('BJT','Q1',40,23,model='OC44'); s.wire((40,25),(40,27)); drop(s,'R','R3',40,27,'3.9k',None); s.wire((40,27),(46,27)); drop(s,'C','C3',46,27,'47u',None)
s.wire((40,21),(40,19)); s.part('POT','P1',40,17,3,value='10k',taper='audio',mid='15',knob='Boost',order=2,set=4); s.wire((40,15),(40,13)); s.net(40,13,'-9V'); s.wire((42,17),(47,17)); s.C('C2',49,17,'10n'); s.wire((51,17),(59,17)); drop(s,'R','RL',55,17,'1M',None); s.part('OUT','OUT1',61,17,fs='2')
s.gnd(12,40); s.wire((12,40),(8,40),(8,42)); s.part('VDC','B1',8,44,value='9',rs='1'); s.wire((8,46),(8,49)); s.net(8,49,'-9V',2); s.wire((8,48),(15,48),(15,46)); s.C('C4',15,44,'47u',1); s.wire((15,42),(15,40),(12,40))
s.save('08 Dallas Rangemaster.solder',OUT)

# ------------------------------------------------------------------ Schaffer Replica
s=S('SoloDallas Schaffer Replica','The sound of the Schaffer-Vega wireless system that Angus Young used from the late 1970s, without the wireless. A booster with an optical limiter: loud notes light a lamp, the lamp lowers a light-dependent resistor, and that turns the first stage down.\n\nThis is the Storm, SoloDallas\'s pedal version of the Replica, from Aion FX\'s tracing of a 2019 unit. The larger Schaffer Replica used a compressor and expander chip instead; no schematic of that one has been published.\n\nThe LM386 output chip is drawn as an amplifier with the feedback it has inside (RF, RG) and its input resistance (RIN), on +4.5 and -4.5 V rather than 9 V and ground; C11 blocks the difference. The limiter\'s lamp and light-dependent resistor (NSL-32) are set from its data sheet, but it reacts faster here than the sheet says.\n\nBoost sets how hard it\'s driven, Limiter how much it holds loud notes back. Level starts at 1 because that\'s about as loud as bypass; all the way up it\'s some 25 dB louder.',pedal=True)
s.part('IN','J1',4,24,rs='1k'); s.wire((6,24),(7,24)); s.R('R1',9,24,'2k'); s.wire((11,24),(14,24),(14,25)); s.part('POT','P1',14,27,3,True,value='100k',taper='linear',knob='Boost',order=1,set=5); s.wire((14,29),(14,31)); s.gnd(14,31); s.wire((16,27),(20,27)); s.C('C2',22,27,'1u'); s.wire((24,27),(33,27)); drop(s,'R','R2',28,27,'1M','4.5V')
s.part('OPAMP','U1A',36,28,model='4558',vcc='9',vee='0'); s.wire((33,29),(32,29),(32,57),(55,57)); s.wire((39,28),(53,28)); s.wire((44,28),(44,54),(47,54)); s.wire((32,35),(36,35)); s.C('C4',38,35,'120p'); s.wire((40,35),(44,35)); s.wire((32,39),(36,39)); s.R('R4',38,39,'15k'); s.wire((40,39),(44,39)); s.wire((32,40),(25,40)); col(s,25,40,None,('R','R3','2k'),('C','C3','10u'))
drop(s,'R','R7',48,28,'10k',None); s.wire((44,40),(47,40)); s.R('R6',49,40,'10k'); s.wire((51,40),(54,40)); s.part('OPAMP','U1B',57,41,2,True,model='4558',vcc='9',vee='0'); s.wire((54,42),(54,44)); V(s,'4.5V',54,44); s.wire((53,40),(53,36),(55,36)); s.part('POT','P2',57,36,0,True,value='100k',taper='audio',mid='15',knob='Limiter',order=2,set=5); s.wire((59,36),(64,36)); s.wire((57,38),(61,38),(61,36)); s.wire((60,41),(64,41)); s.wire((64,36),(64,60))
s.wire((44,50),(47,50)); s.R('R5',49,50,'2k'); s.wire((51,50),(54,50)); s.R('R21',49,54,'2k'); s.wire((51,54),(53,54)); s.wire((53,50),(53,60),(54,60)); D=dict(model='BAT42'); s.part('D','D2',56,50,2,**D); s.wire((58,50),(60,50)); s.part('D','D3',62,50,0,**D); s.part('D','D5',56,60,0,**D); s.wire((58,60),(60,60)); s.part('D','D4',62,60,2,**D)
s.part('OPTO','OP1',57,55,0,True,rlit='1.1k',rdark='1M',rise='1.25k',strike='1.71',burn='1.5',rlamp='15'); s.wire((59,50),(59,53)); s.wire((59,57),(59,60)); s.wire((55,53),(55,52),(44,52))
s.C('C6',55,28,'1u'); s.wire((57,28),(59,28)); s.R('R8',61,28,'2k'); s.wire((63,28),(70,28)); drop(s,'C','C7',67,28,'1n',None); s.R('R9',72,28,'8.2k'); s.wire((74,28),(79,28)); drop(s,'R','R10',77,28,'2k',None); s.C('C8',81,28,'0.1u'); s.wire((83,28),(91,28)); drop(s,'R','RIN',86,28,'50k',None)
s.part('OPAMP','U2',94,29,model='LM386',vcc='4.5',vee='-4.5'); s.wire((91,30),(90,30),(90,36),(92,36)); s.R('RF',94,36,'28.5k'); s.wire((96,36),(100,36),(100,29)); drop(s,'R','RG',90,36,'1.5k',None); s.wire((97,29),(107,29)); col(s,104,29,None,('R','R11','10'),('C','C10','0.1u'))
s.C('C11',109,29,'10u'); s.wire((111,29),(112,29)); s.R('R12',114,29,'10'); s.wire((116,29),(119,29),(119,30)); s.part('POT','P3',119,32,3,True,value='1k',taper='linear',knob='Level',order=3,set=1); s.wire((119,34),(119,36)); s.gnd(119,36); s.wire((121,32),(125,32)); s.part('OUT','OUT1',127,32,fs='2')
supply(s,66,('R13','10k'),('R14','10k'),('C14','10u'),'4.5V',('C12','10u'))
s.save('09 SoloDallas Schaffer Replica.solder',OUT)

# ------------------------------------------------------------------ Boss NS-2
s=S('Boss NS-2 Noise Suppressor','A noise gate, 1987. It listens to the guitar and turns the volume down when the playing stops, so the hiss and hum of a high-gain sound don\'t fill the gaps. Put it first, before any distortion.\n\nThreshold is how loud the guitar has to be to open it: turn it up until the noise just disappears, no further, or it cuts off the ends of notes. Decay is how slowly it closes.\n\nThe upper row is the sound: buffers and one volume chip (U1), with the treble raised before it and lowered after it to hide the chip\'s own hiss. The lower row is the listener: a preamp whose gain is the Threshold knob, a full-wave rectifier, and C19, which remembers how loud the last peak was and empties through the Decay knob. U1 turns up in a straight line with the voltage on its control pin and U4B stops it at normal volume.\n\nValues are from Boss\'s own drawing (ET board 7510452000), and U1\'s behaviour from Mitsubishi\'s M5207L01 data sheet. The drawing doesn\'t say how sharp the zener D6 is or how U1 is phased; both are estimates. 2SK184 and 2SC1815 stand in for the 2SK117 and 2SC2240, and 1N34A for the 1S188FM.\n\nLeft out, because they change nothing you can hear and make it much lighter to simulate: the footswitch electronics with the Mute mode (use the footswitch on the Pedals page) and the buffer after them, the lights, the Send and Return jacks with their buffers, and a follower between D10 and D11. The 4.5 V and 5.55 V supplies are drawn as plain sources.',pedal=True)
def follower(s,q,x,y,re,rv,model='2SC1815'):
    """Emitter or source follower with its input at (x,y). The output is at (x+2,y+3)."""
    s.part('JFET' if model.startswith('2SK') else 'BJT',q,x+2,y,model=model); s.wire((x+2,y-2),(x+2,y-4)); s.net(x+2,y-4,'9V'); s.wire((x+2,y+2),(x+2,y+3)); drop(s,'R',re,x+2,y+3,rv,None)
# the sound
s.part('IN','J1',4,20,rs='1k'); s.wire((6,20),(7,20)); s.R('R4',9,20,'10k'); s.wire((11,20),(12,20)); s.C('C2',14,20,'0.047u'); s.wire((16,20),(20,20)); drop(s,'R','R6',18,20,'1M','4.5V'); follower(s,'Q1',20,20,'R56','4.7k','2SK184')
s.wire((22,23),(27,23)); s.wire((27,23),(30,23)); s.net(30,23,'Listen',1); s.dx=-27; s.wire((54,23),(54,26)); s.C('C9',56,26,'10u'); s.wire((58,26),(62,26)); s.R('R20',64,26,'47k'); s.wire((66,26),(75,26)); s.wire((60,26),(60,20),(62,20)); s.R('R19',64,20,'4.7k'); s.wire((66,20),(67,20)); s.C('C11',69,20,'0.0047u'); s.wire((71,20),(73,20),(73,26))
s.part('OPAMP','U2B',78,27,2,True,model='4558',vcc='9',vee='0'); s.wire((75,28),(74,28),(74,30)); V(s,'4.5V',74,30); s.wire((81,27),(85,27)); s.wire((73,20),(75,20)); s.R('R21',77,20,'47k'); s.wire((79,20),(83,20)); s.wire((73,20),(73,15),(75,15)); s.C('C16',77,15,'10p'); s.wire((79,15),(83,15),(83,20)); s.wire((83,20),(83,27))
s.C('C25',87,27,'10u'); s.wire((89,27),(90,27)); s.R('R18',92,27,'2.2k'); s.wire((94,27),(97,27)); s.part('VCA','U1',100,28,gain='0.5',full='1',zero='0.04',vcc='9',vee='0'); s.wire((97,29),(95,29),(95,32)); s.net(95,32,'Control',2); s.wire((103,29),(104,29),(104,31)); V(s,'4.5V',104,31)
s.wire((103,27),(114,27)); drop(s,'R','R15',107,27,'4.7k','4.5V'); s.wire((111,27),(111,29)); s.R('R16',111,31,'470',1); s.wire((111,33),(111,34)); s.C('C10',111,36,'0.047u',1); s.wire((111,38),(111,39)); s.gnd(111,39); follower(s,'Q9',114,27,'R17','4.7k')
s.wire((116,30),(119,30)); s.C('C26',121,30,'1u'); s.wire((123,30),(129,30)); drop(s,'R','R14',126,30,'330k','4.5V'); s.C('C3',131,30,'1u'); s.wire((133,30),(137,30)); drop(s,'R','R1',135,30,'100k',None); s.R('R3',139,30,'1k'); s.wire((141,30),(143,30)); s.part('OUT','OUT1',145,30,fs='2'); s.dx=0
# the listener: preamp
s.dy=40
s.net(6,20,'Listen',3); s.wire((6,20),(8,20)); s.C('C12',10,20,'0.047u'); s.wire((12,20),(17,20)); drop(s,'R','R22',14,20,'47k','4.5V'); s.part('OPAMP','U2A',20,21,model='4558',vcc='9',vee='0'); s.wire((17,22),(16,22),(16,33)); s.wire((23,21),(30,21))
s.wire((16,33),(18,33)); s.R('R24',20,33,'2.2k'); s.wire((22,33),(23,33)); s.part('POT','VR1',25,33,0,value='1M',taper='reverse audio',mid='85',knob='Threshold',order=1,set=8); s.wire((27,33),(29,33)); s.wire((25,35),(29,35),(29,33)); s.wire((29,33),(29,21)); s.wire((16,29),(20,29)); s.C('C14',22,29,'100p'); s.wire((24,29),(29,29))
s.wire((16,33),(16,36)); s.R('R23',16,38,'220',1); s.wire((16,40),(16,41)); s.C('C13',16,43,'10u',1); s.wire((16,45),(16,46)); s.gnd(16,46)
# full-wave rectifier
s.C('C15',32,21,'1u'); s.wire((34,21),(38,21)); s.R('R60',40,21,'10k'); s.wire((42,21),(48,21)); s.R('R26',50,21,'10k'); s.wire((52,21),(58,21)); s.R('R27',60,21,'10k'); s.wire((62,21),(67,21)); s.wire((36,21),(36,15),(48,15)); s.R('R25',50,15,'20k'); s.wire((52,15),(64,15),(64,21))
s.wire((44,21),(44,33),(45,33)); s.part('OPAMP','U3A',48,34,2,True,model='LM358',vcc='9',vee='-1.5'); s.wire((45,35),(44,35),(44,37)); V(s,'4.5V',44,37); s.wire((51,34),(55,34)); s.wire((55,21),(55,22)); s.part('D','D7',55,24,1,model='1N4148'); s.wire((55,26),(55,34)); s.wire((44,28),(47,28)); s.part('D','D8',49,28,2,model='1N4148'); s.wire((51,28),(55,28)); s.wire((44,31),(47,31)); s.C('C18',49,31,'47p'); s.wire((51,31),(55,31))
s.part('OPAMP','U3B',70,22,2,True,model='LM358',vcc='9',vee='-1.5'); s.wire((67,23),(66,23),(66,25)); V(s,'4.5V',66,25); s.wire((73,22),(80,22)); s.wire((64,15),(68,15)); s.R('R28',70,15,'100k'); s.wire((72,15),(76,15)); s.wire((64,15),(64,11),(68,11)); s.part('D','D6',70,11,model='RD3.0E'); s.wire((72,11),(76,11)); s.wire((64,11),(64,7),(68,7)); s.C('C17',70,7,'0.001u'); s.wire((72,7),(76,7),(76,11),(76,15)); s.wire((76,15),(76,22))
# peak memory and decay
s.part('D','D10',82,22,model='1N4148'); s.wire((84,22),(89,22)); drop(s,'R','R30',87,22,'47k',None); s.part('D','D11',91,22,model='1N4148'); s.wire((93,22),(101,22)); drop(s,'C','C19',97,22,'4.7u',None); s.part('D','D2',103,22,model='RD5.6E'); s.wire((105,22),(119,22),(119,23),(123,23)); s.wire((116,22),(116,9),(111,9)); s.part('POT','VR2',109,9,2,value='250k',taper='audio',mid='15',knob='Decay',order=2,set=1); s.wire((109,7),(109,5),(113,5),(113,9)); s.wire((107,9),(104,9)); s.R('R29',102,9,'4.7k',2); s.wire((100,9),(96,9)); s.part('D','D9',94,9,2,model='1N34A'); s.wire((92,9),(78,9),(78,22))
s.part('OPAMP','U4B',126,24,model='LM358',vcc='9',vee='-1.5'); s.wire((123,25),(122,25),(122,31),(139,31)); s.wire((129,24),(131,24)); s.part('D','D12',133,24,2,model='1N4148'); s.wire((135,24),(139,24)); s.wire((139,21),(139,31)); s.R('R35',139,19,'10k',1); s.wire((139,17),(139,15)); s.net(139,15,'5.55V'); s.wire((139,31),(139,33)); s.net(139,33,'Control',2)
# supplies
s.dy=92
for x,n,v in ((6,'B1','9'),(16,'VREF','4.5'),(26,'VMAX','5.55')): s.net(x,0,v+'V'); s.wire((x,0),(x,2)); s.part('VDC',n,x,4,value=v,rs='0'); s.wire((x,6),(x,8)); s.gnd(x,8)
s.dy=0
s.save('10 Boss NS-2 Noise Suppressor.solder',OUT)
