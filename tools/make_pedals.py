#!/usr/bin/env python3
"""Draws the factory pedals. Values: Tube Screamer and SD-1 from the factory drawings, RAT and Fuzz Face from published part lists."""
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
