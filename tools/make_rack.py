#!/usr/bin/env python3
"""Draws the circuits of the effects rack. The 1176LN is from UREI's own drawing (serial number suffix K)."""
import os
from sheet import S
OUT=os.path.join(os.path.dirname(os.path.abspath(__file__)),'..','rack')

def drop(s,kind,name,x,y0,v,to=None,**k):
    """Vertical part from (x,y0) down to a net name or, with to=None, ground."""
    s.wire((x,y0),(x,y0+2)); s.part(kind,name,x,y0+4,1,value=v,**k); s.wire((x,y0+6),(x,y0+7)); s.net(x,y0+7,to,2) if to else s.gnd(x,y0+7)
def up(s,x,y0,y1,name): s.wire((x,y0),(x,y1)); s.net(x,y1,name)
def npn(s,name,x,y,bf): s.part('BJT',name,x,y,model='2N5088',tweak=f'bf={bf}')
A,B=300,250       # current gains of the 2N3391A and 2N3707, from the middle of their data sheets' ranges

NOTES='''The studio compressor, UREI's 1176LN. It plays after the cabinet, on the left and the right, and both follow the louder of the two, as two units do when their stereo connectors are joined.

There is no threshold knob: turn up Input for more compression and set the loudness with Output. Attack and Release are faster the further you turn them. The buttons choose the ratio. Press one, or hold Shift to press several: all four together is the famous trick that pumps and distorts, and with none pressed the sound only passes through the amplifier.

Follows UREI's drawing of the 1176LN with the K after the serial number, with the voltages an owner measured written on it (gyraf.dk). 0 dBFS is 8.7 V peak, so -18 dBFS is 0 dBu, as European broadcasters set their converters.

Input and Output follow the scale on the real panel: 12 o'clock is its 24, where the two together make unity gain while nothing is compressed. Start with Input around 2.5 and turn it up slowly, because every step adds about 5 dB. On short peaks the Release times are UREI's; after a loud passage it lets go more slowly, as the real one does.

Its distortion comes mostly from the FET, not from the output transformer. The trimmer that straightens the FET is set so that a 1 kHz tone turned down by 10 dB distorts as measured on a real one (Austin Moore, 2020): about 0.25 % at 4:1 and several times that with all buttons in. A fast Release adds more on low notes. The output stage and its transformer only join in when Output is turned far up, above digital full scale.

Not on the drawing and estimated: the taper of Attack and Release, the output transformer (its step-up is chosen for UREI's 45 dB of gain) and the FET, where UREI picked one that matched. The transistors and rectifier diodes are close relatives of the ones on the drawing. The other trimmers are set by the steps in UREI's manual.

Left out: the input stage, which only takes the balanced signal in; the meter's own amplifier, the needle shows the gain reduction as calculated; and the output stage's transistors, drawn here as an op-amp with two diodes (CL1 and CL2) that stop it where the transistors run out of voltage.'''
s=S('UREI 1176LN',NOTES,rack=('C27','Q1','R6'))

# ---- the sound: input knob, the FET that turns it down, preamp
s.part('IN','IN1',4,20,rs='50'); s.wire((6,20),(7,20)); s.C('C33',9,20,'6.8u'); s.wire((11,20),(14,20),(14,21)); s.part('POT','R5',14,23,3,True,value='10k',taper='audio',mid='8',knob='Input',order=1,set=2.5); s.wire((14,25),(14,26)); s.gnd(14,26)
s.wire((16,23),(17,23)); s.R('R6',19,23,'27k'); s.wire((21,23),(28,23)); s.wire((24,23),(24,25)); s.part('JFET','Q1',24,27,model='2N5457'); s.wire((22,27),(20,27)); s.net(20,27,'Gate',3); s.wire((24,29),(24,31)); drop(s,'R','R8',24,31,'10k')
s.wire((24,31),(30,31)); s.C('C2',32,31,'100u'); s.wire((34,31),(43,31)); s.C('C1',30,23,'1u'); s.wire((32,23),(33,23)); s.R('R10',35,23,'1k'); s.wire((37,23),(41,23)); s.wire((39,23),(39,22)); s.R('R11',39,20,'560k',1); up(s,39,18,17,'Bias')
npn(s,'Q2',43,23,A); s.wire((43,21),(43,19)); s.R('R12',43,17,'1M',1); up(s,43,15,13,'26V'); s.wire((43,25),(43,27)); s.R('R13',43,29,'180',1); s.R('R14',43,33,'180',1); s.wire((43,35),(43,36)); s.gnd(43,36)
s.wire((43,26),(46,26),(46,40),(47,40)); s.R('R15',49,40,'150'); s.wire((51,40),(54,40)); s.part('POT','R16',56,40,0,True,value='100',taper='linear',set=4.3); s.wire((56,42),(56,43),(60,43),(60,40)); s.wire((58,40),(62,40)); s.R('R21',64,40,'7.5k'); s.wire((66,40),(70,40),(70,19)); s.wire((61,40),(61,37)); s.net(61,37,'Straighten')
s.wire((43,19),(57,19)); npn(s,'Q3',59,19,A); s.R('R19',59,23,'82',1); s.wire((59,25),(59,27)); s.R('R20',59,29,'1.8k',1); s.wire((59,31),(59,32)); s.gnd(59,32); s.wire((59,27),(63,27)); s.C('C8',63,29,'100u',1); s.wire((63,31),(63,32)); s.gnd(63,32); s.wire((59,27),(55,27)); s.net(55,27,'Bias',3)
s.wire((59,17),(59,15)); s.R('R18',59,13,'22k',1); up(s,59,11,9,'26V'); s.wire((59,15),(66,15)); npn(s,'Q4',68,15,A); up(s,68,13,9,'30V'); s.wire((68,17),(68,19)); s.wire((68,19),(72,19))
# ---- output knob and line amp
s.C('C9',74,19,'47u'); s.wire((76,19),(82,19),(82,20)); s.wire((78,19),(78,16)); s.net(78,16,'Listen'); s.part('POT','R27',82,22,3,True,value='100k',taper='audio',mid='8',knob='Output',order=2,set=9); s.wire((82,24),(82,25)); s.gnd(82,25)
s.wire((84,22),(85,22)); s.C('C10',87,22,'1u'); s.wire((89,22),(95,22)); s.wire((92,22),(92,21)); s.R('R29',92,19,'1M',1); up(s,92,17,15,'30V'); drop(s,'R','R30',92,22,'200k')
s.part('OPAMP','A1',98,23,model='TL072',vcc='30',vee='0',limits='never reached'); s.wire((95,24),(94,24),(94,34),(97,34)); s.R('R34',99,34,'4.3k'); s.wire((101,34),(104,34),(104,23)); s.wire((101,23),(106,23)); s.wire((105,23),(105,21)); s.part('D','CL1',105,19,3,model='1N4148'); up(s,105,17,15,'Top'); s.wire((106,23),(106,25)); s.part('D','CL2',106,27,3,model='1N4148'); s.wire((106,29),(106,31)); s.net(106,31,'Bottom',2)
drop(s,'R','R32',94,34,'2k'); s.wire((94,34),(87,34)); s.R('R33',87,36,'11k',1); s.C('C13',87,40,'100u',1); s.wire((87,42),(87,43)); s.gnd(87,43)
s.C('C15',108,23,'470u'); s.wire((110,23),(112,23)); s.part('XFMR','T2',114,25,zp='95',zs='600',lp='0.3',ll='0.05m',rp='12',rs='40',cp='100p',watts='0.25',fsat='30'); s.wire((112,27),(112,28)); s.gnd(112,28); s.wire((116,27),(116,28)); s.gnd(116,28); s.wire((116,23),(126,23)); drop(s,'R','R84',119,23,'1k'); s.part('OUT','OUT1',128,23,fs='8.7')
# ---- ratio buttons, first pole: how much of the sound the detector hears
s.dy=52
s.net(4,10,'Listen',3); s.wire((4,10),(6,10)); s.R('R26',8,10,'56k'); s.wire((10,10),(14,10)); s.R('R25',16,10,'68k'); s.wire((18,10),(22,10)); s.R('R24',24,10,'56k'); s.wire((26,10),(30,10)); s.R('R22',32,10,'56k'); s.wire((34,10),(38,10)); s.R('R23',40,10,'47k'); s.wire((42,10),(44,10),(44,11)); s.gnd(44,11)
def buttons(pole):
    for x,n,k,o,on in ((12,'S4','20:1',8,0),(20,'S3','12:1',7,0),(28,'S2','8:1',6,0),(36,'S1','4:1',5,1)):
        s.wire((x,10),(x,11)); s.part('SW',n+pole,x,13,1,knob=k,order=o,set='closed' if on else 'open'); s.wire((x,15),(x,17))
    s.wire((12,17),(36,17))
buttons('B')
# ---- GR control amp: two copies of the sound, one upside down
s.wire((36,17),(46,17),(46,20),(47,20)); s.C('C17',49,20,'1u'); s.wire((51,20),(57,20)); drop(s,'R','R61',53,20,'470k'); s.wire((55,20),(55,19)); s.R('R60',55,17,'1M',1); s.wire((55,15),(55,14),(59,14)); npn(s,'Q12',59,20,B); s.wire((59,18),(59,13)); s.R('R62',59,11,'47k',1); up(s,59,9,8,'28V')
s.wire((59,16),(64,16)); npn(s,'Q13',66,16,B); up(s,66,14,10,'30V'); s.wire((66,18),(66,20)); s.R('R64',66,22,'2.4k',1); s.wire((66,24),(66,26)); s.R('R65',66,28,'270',1); s.wire((66,30),(66,31)); s.gnd(66,31)
s.wire((59,22),(59,36),(72,36)); s.wire((59,25),(60,25)); s.R('R63',62,25,'4.7k'); s.wire((64,25),(66,25)); s.R('R68',74,36,'47k'); s.wire((76,36),(92,36),(92,20))
s.wire((66,20),(70,20)); s.R('R66',72,20,'182k'); s.wire((74,20),(78,20)); s.wire((76,20),(76,21)); s.R('R67',76,23,'38.3k',1); s.wire((76,25),(76,27),(88,27)); npn(s,'Q14',80,20,B); s.R('R71',80,24,'7.68k',1); s.wire((80,26),(80,27)); s.wire((80,18),(80,15)); s.R('R69',80,13,'44.2k',1); up(s,80,11,9,'28V')
s.wire((80,16),(86,16)); npn(s,'Q15',88,16,B); up(s,88,14,10,'30V'); s.wire((88,18),(88,20)); s.R('R72',88,22,'2.4k',1); s.wire((88,24),(88,27)); s.R('R73',88,29,'180',1); s.wire((88,31),(88,32)); s.gnd(88,32)
# ---- rectifier, attack, release
s.wire((88,20),(95,20)); s.C('C19',97,20,'6.8u'); D=dict(model='1N4148',tweak='is=1e-12 n=1.32'); s.wire((99,20),(103,20)); s.part('D','CR3',105,20,**D); s.wire((69,20),(69,40),(95,40)); s.C('C20',97,40,'6.8u'); s.wire((99,40),(103,40)); s.part('D','CR4',105,40,**D); s.wire((107,40),(110,40),(110,20)); s.wire((107,20),(115,20))
s.wire((101,20),(101,24)); s.R('R74',101,26,'47k',1); s.wire((101,28),(101,33)); s.R('R75',101,35,'47k',1); s.wire((101,37),(101,40)); s.wire((101,29),(107,29)); s.net(107,29,'Threshold',1); s.wire((105,29),(105,30)); s.C('C21',105,32,'100u',1); s.wire((105,34),(105,35)); s.gnd(105,35)
s.part('POT','R77',117,20,0,True,value='25k',taper='reverse audio',mid='85',knob='Attack',order=3,set=3); s.wire((113,20),(113,30)); s.wire((113,26),(113,26)); s.R('R76',115,26,'470'); s.wire((117,22),(117,30)); s.C('C22',115,30,'0.022u')
s.wire((119,20),(134,20),(134,21)); s.wire((122,20),(122,17)); s.net(122,17,'Control'); drop(s,'C','C27',125,20,'0.22u')
s.part('POT','R78',134,23,3,True,value='5M',taper='reverse audio',mid='85',knob='Release',order=4,set=5); s.wire((136,23),(138,23)); s.R('R79',138,25,'270k',1); s.wire((138,27),(138,29),(134,29)); s.wire((134,25),(134,31)); s.net(134,31,'Q',2)
# ---- from the control voltage to the FET's gate
s.net(148,20,'Control',3); s.wire((148,20),(152,20)); s.R('R7',154,20,'2.2M'); s.wire((156,20),(164,20)); s.wire((150,20),(150,16),(152,16)); s.C('C3',154,16,'200p'); s.wire((156,16),(158,16),(158,20)); s.wire((160,20),(160,17)); s.net(160,17,'Gate'); s.R('R9',166,20,'2.2M'); s.wire((168,20),(172,20)); s.wire((162,20),(162,16),(164,16)); s.C('C4',166,16,'200p'); s.wire((168,16),(170,16),(170,20)); s.C('C5',174,20,'0.22u'); s.wire((176,20),(178,20)); s.net(178,20,'Straighten',1)
# ---- ratio buttons, second pole: how loud it has to be
s.dy=104
s.net(4,10,'-10V',3); s.wire((4,10),(6,10)); s.R('R45',8,10,'2.2k'); s.wire((10,10),(14,10)); s.R('R44',16,10,'1.5k'); s.wire((18,10),(22,10)); s.R('R43',24,10,'560'); s.wire((26,10),(30,10)); s.R('R42',32,10,'470'); s.wire((34,10),(42,10)); buttons('A'); s.wire((40,10),(40,11)); s.R('R46',40,13,'10M',1); s.wire((40,15),(40,17)); s.wire((36,17),(46,17)); s.net(46,17,'Threshold',1); s.R('R87',44,10,'150'); s.wire((46,10),(48,10)); s.net(48,10,'Q',1)
# ---- the FET's resting point, and the supplies
s.gnd(58,12); s.wire((58,12),(58,10)); s.part('POT','R81',60,10,value='2k',taper='linear',set=5.33); s.wire((60,12),(60,14)); s.net(60,14,'Q',2); s.wire((62,10),(68,10)); drop(s,'R','R83',65,10,'3.9k'); s.R('R82',70,10,'10k'); s.wire((72,10),(74,10)); s.net(74,10,'-10V',1)
def dc(x,name,n,v,rs='0.1'): s.net(x,6,n); s.wire((x,6),(x,8)); s.part('VDC',name,x,10,value=v,rs=rs); s.wire((x,12),(x,13)); s.gnd(x,13)
dc(86,'V1','30V','30'); dc(94,'V2','-10V','-10'); dc(136,'V3','Top','27.2','0.001'); dc(144,'V4','Bottom','4.1','0.001')
for x,r,rv,c,cv,n in ((104,'R17','6.8k','C7','100u','26V'),(118,'R70','4.7k','C18','47u','28V')):
    s.net(x,10,'30V',3); s.wire((x,10),(x+1,10)); s.R(r,x+3,10,rv); s.wire((x+5,10),(x+9,10)); s.net(x+9,10,n,1); drop(s,'C',c,x+7,10,cv)
s.dy=0
s.save('01 UREI 1176LN.solder',OUT)

# =====================================================================================================================
# Helpers for the units below
def dcsupply(s,x,name,n,v,rs='0.1'): s.net(x,6,n); s.wire((x,6),(x,8)); s.part('VDC',name,x,10,value=v,rs=rs); s.wire((x,12),(x,13)); s.gnd(x,13)
def rc(s,x,src,r,rv,c,cv,n):
    """A supply's next stage: from net src through a resistor to net n, with a capacitor to ground."""
    s.net(x,10,src,3); s.wire((x,10),(x+1,10)); s.R(r,x+3,10,rv); s.wire((x+5,10),(x+9,10)); s.net(x+9,10,n,1); drop(s,'C',c,x+7,10,cv)
def pot(s,name,x,y,v,**k):
    """Upright: top (x,y-2) is the clockwise end, bottom (x,y+2), wiper (x+2,y)."""
    s.part('POT',name,x,y,3,True,value=v,**k)

# =====================================================================================================================
NOTES='''The smooth one: Teletronix's LA-2A levelling amplifier. A glowing panel shines on a light-dependent resistor, and that resistor turns the sound down. It catches a note within about 10 milliseconds and lets go in two steps: half of the way at once, the rest over seconds, and more slowly the longer and harder it has been working. That is why it is hard to make it sound wrong.

Turn up Peak Reduction until the needle moves as much as you like, then set the loudness with Gain. Limit holds the peaks more tightly than Compress. Emphasis is the small screw on the real front: turned down, it makes the unit listen mostly to the treble. Engineers like it behind the 1176: that one catches the peaks, this one evens out the rest.

Follows Teletronix's drawing S-1014-1J of 1965, third revision (steampoweredradio.com), with the voltages printed on it. 0 dBFS is 8.7 V peak, so -18 dBFS is 0 dBu.

Not on the drawing and estimated: how much light the T4 cell's panel gives and how its resistor answers, set to the published 10 ms attack, 60 ms to half the release and 0.5 to 5 s for the rest, and to compression that begins near -30 dBu with Peak Reduction up; the two transformers, from their makers' ratings; and the Limit switch, which Teletronix added later and which here lets the detector hear some of the sound before it is turned down.

Left out: the needle's own circuit, the gain reduction shown is calculated. Left and right share the cells' light, as two units do when their stereo connectors are joined.'''
s=S('Teletronix LA-2A',NOTES,rack=('C9','T4A','R6'))
s.part('IN','IN1',4,20,rs='50'); s.wire((6,20),(8,20)); s.part('XFMR','T1',10,22,zp='600',zs='50k',lp='12',ll='0.4m',rp='35',rs='2.5k',cp='200p',watts='0.05',fsat='20'); s.wire((8,24),(8,25)); s.gnd(8,25); s.wire((12,24),(12,25)); s.gnd(12,25)
s.wire((12,20),(18,20)); drop(s,'R','R5',15,20,'68k'); s.wire((17,20),(17,17)); s.net(17,17,'Before'); s.R('R6',20,20,'68k'); s.wire((22,20),(26,20)); s.wire((24,20),(24,17)); s.net(24,17,'After'); s.R('R7',28,20,'2.7k'); s.wire((30,20),(40,20),(40,21))
s.part('CELL','T4A',33,25,0,True,rlit='18k',vlit='100',law='3.5',rdark='5M',attack='14m',release='42m',memory='1.6',rest='42'); s.wire((31,23),(31,20)); s.wire((31,27),(31,28)); s.gnd(31,28); s.wire((35,23),(36,23)); s.net(36,23,'Panel',1); s.wire((35,27),(35,28)); s.gnd(35,28)
pot(s,'R1',40,23,'100k',taper='audio',mid='8',knob='Gain',order=2,set=3.3); s.wire((40,25),(40,26)); s.gnd(40,26); s.wire((42,23),(44,23))
# ---- voltage amplifier
s.part('TRIODE','V1A',47,23,model='12AX7'); s.R('R9',47,16,'220k',1); s.wire((47,18),(47,20)); up(s,47,14,13,'B2'); s.wire((47,26),(47,28)); s.R('R10',47,30,'1.5k',1); s.wire((47,32),(47,33)); s.gnd(47,33)
s.wire((47,27),(50,27),(50,33),(51,33)); s.R('R11',53,33,'68k'); s.wire((55,33),(57,33)); s.net(57,33,'Feedback',1)
s.wire((47,19),(50,19)); s.C('C1',52,19,'0.02u'); s.wire((54,19),(56,19),(56,23),(57,23)); drop(s,'R','R12',56,23,'470k')
s.part('TRIODE','V1B',60,23,model='12AX7'); s.R('R13',60,16,'220k',1); s.wire((60,18),(60,20)); up(s,60,14,13,'B2'); s.wire((60,26),(60,28)); s.R('R14',60,30,'2.7k',1); s.wire((60,32),(60,33)); s.gnd(60,33)
# ---- output: one tube on top of the other
s.wire((60,19),(63,19)); s.C('C2',65,19,'0.1u'); s.wire((67,19),(71,19)); s.part('TRIODE','V2A',74,19,model='12BH7'); s.R('R17',74,12,'10k',1); s.wire((74,14),(74,16)); up(s,74,10,9,'B+'); s.wire((69,19),(69,21)); s.R('R15',69,23,'470k',1); s.wire((69,25),(69,26),(74,26)); s.R('R18',74,24,'1k',1); s.wire((74,26),(74,28))
s.part('TRIODE','V2B',74,31,model='12BH7'); s.R('R20',74,37,'1k',1); s.wire((74,34),(74,35)); s.wire((74,39),(74,40)); s.gnd(74,40); s.wire((74,15),(78,15)); s.C('C3',80,15,'0.1u'); s.wire((82,15),(84,15)); s.net(84,15,'Lower',1); s.net(66,31,'Lower',3); s.wire((66,31),(71,31)); drop(s,'R','R19',68,31,'470k')
s.wire((74,27),(82,27)); s.C('C5',84,27,'10u'); s.wire((86,27),(88,27)); s.part('XFMR','T2',90,29,zp='15k',zs='600',lp='150',ll='30m',rp='900',rs='40',cp='200p',watts='0.3',fsat='25'); s.wire((88,31),(88,32)); s.gnd(88,32); s.wire((92,31),(92,32)); s.gnd(92,32); s.wire((92,27),(104,27)); drop(s,'R','RL',97,27,'600'); s.part('OUT','OUT1',106,27,fs='8.7')
s.wire((78,27),(78,37),(80,37)); s.R('R21',82,37,'100k'); s.wire((84,37),(94,37)); s.net(94,37,'Feedback',1); drop(s,'R','R22',86,37,'33k'); drop(s,'C','C4',91,37,'130p')
# ---- the side chain: how loud is it, and light the panel with that
s.dy=52
s.net(4,10,'After',3); s.wire((4,10),(8,10)); s.part('POT','R37',10,10,0,True,value='1M',taper='linear',knob='Emphasis',order=4,set=10); s.wire((10,12),(10,13),(6,13),(6,10)); s.wire((7,10),(7,6),(8,6)); s.C('C12',10,6,'0.001u'); s.wire((12,6),(13,6),(13,10)); s.R('RS1',15,10,'10k'); s.wire((12,10),(13,10)); s.wire((17,10),(18,10),(18,11)); pot(s,'R2',18,13,'100k',taper='audio',mid='10',knob='Peak Reduction',order=1,set=3); s.wire((18,15),(18,16)); s.gnd(18,16)
s.net(4,3,'Before',3); s.wire((4,3),(6,3)); s.part('SW','S1',8,3,knob='Limit',order=3,set='open'); s.wire((10,3),(12,3)); s.R('RS2',14,3,'180k'); s.wire((16,3),(18,3),(18,10))
s.wire((20,13),(23,13)); s.part('TRIODE','V3',26,13,model='12AX7',par='2'); s.R('R33',26,6,'220k',1); s.wire((26,8),(26,10)); up(s,26,4,3,'B+'); s.wire((26,16),(26,18)); s.R('R31',26,20,'1k',1); s.wire((26,22),(26,23)); s.gnd(26,23); s.wire((26,17),(30,17),(30,18)); s.C('C8',30,20,'0.03u',1); s.wire((30,22),(30,23)); s.gnd(30,23)
s.wire((26,9),(31,9)); s.C('C9',33,9,'0.02u'); s.wire((35,9),(39,9),(39,13),(44,13)); drop(s,'R','R3',39,13,'1M')
s.part('PENTODE','V4',47,13,model='6AQ5'); s.R('R34',47,6,'22k',1); s.wire((47,8),(47,10)); up(s,47,4,3,'B+'); s.wire((47,16),(47,18)); s.R('R36',47,20,'1k',1); s.wire((47,22),(47,23)); s.gnd(47,23); s.wire((47,17),(51,17),(51,18)); s.C('C10',51,20,'50u',1); s.wire((51,22),(51,23)); s.gnd(51,23)
s.wire((50,13),(56,13)); s.wire((54,13),(54,10)); s.R('R35',54,8,'220k',1); up(s,54,6,3,'B+'); drop(s,'C','C7D',56,13,'30u')
s.wire((47,9),(50,9)); s.net(50,9,'Glow',1); s.net(58,6,'Glow',3); s.wire((58,6),(59,6)); s.C('C11',61,6,'0.01u'); s.wire((63,6),(66,6)); s.net(66,6,'Panel',1)
# ---- supply, behind the rectifier
dcsupply(s,80,'V5','HT','355','150'); rc(s,90,'HT','R29','4.7k','C7B','40u','B+'); rc(s,104,'B+','R16','68k','C7C','10u','B2')
s.dy=0
s.save('02 Teletronix LA-2A.solder',OUT)

# =====================================================================================================================
NOTES='''The studio equalizer, Pultec's EQP-1A. Coils, capacitors and resistors do the equalizing, without any amplifier, and lose a lot of level doing it. A tube amplifier then brings exactly that back, which is why people run sound through it with every knob at zero.

Low Boost and Low Atten both work at the Low Freq (20, 30, 60 or 100 Hz), but not on quite the same notes. Turned up together they thicken the lowest bass and clear out the low mids just above: the famous Pultec trick. High Boost makes a peak at the High Freq (3, 4, 5, 8, 10, 12 or 16 kHz), wide or narrow as Bandwidth says. High Atten takes the top off, from the Atten Freq upwards (5, 10 or 20 kHz).

Follows the drawing of the Pultec filter with its tube amplifier by Gyraf Audio (gyraf.dk, 2001), made from the original. 0 dBFS is 8.7 V peak, so -18 dBFS is 0 dBu.

Estimated: the coil for 8 kHz, which the drawing has as 6 kHz; the tapers; the transformers beyond their drawn ratios and resistances; and the output tubes' bias, set for about 9 mA each. The amplifier's feedback is set so that the unit gives back what the filter loses.

One coil with taps does all high frequencies, as in the real one. Left and right are set together.'''
s=S('Pultec EQP-1A',NOTES,rack=())
s.part('IN','IN1',4,20,rs='50'); s.wire((6,20),(8,20)); s.part('XFMR','T1',10,22,zp='600',zs='600',lp='12',ll='0.05m',rp='62',rs='62',cp='300p',watts='0.5',fsat='20'); s.wire((8,24),(8,25)); s.gnd(8,25); s.wire((12,24),(12,25)); s.gnd(12,25)
s.wire((12,20),(20,20),(20,21)); drop(s,'R','R1',15,20,'570'); pot(s,'P1',20,23,'10k',taper='audio',mid='25',knob='High Boost',order=4,set=0); s.wire((20,25),(20,31)); pot(s,'P2',20,33,'1k',taper='reverse audio',mid='80',knob='High Atten',order=7,set=0); s.wire((20,35),(20,41)); pot(s,'P3',20,43,'10k',taper='linear',knob='Low Boost',order=2,set=0); s.wire((20,45),(20,46)); s.gnd(20,46); s.wire((22,43),(23,43),(23,40),(20,40))
# the rheostat's caps: low boost
s.wire((20,38),(36,38)); s.net(36,38,'Foot',1)
def rotary(s,name,x,y,n,**k): s.part('ROTARY',name,x,y,positions=str(n),**k)
# ---- high boost: capacitor, coil with taps, bandwidth, in series. Each switch drops a capacitor or shorts a turn or two of the coil
s.wire((22,23),(28,23)); s.wire((26,23),(26,8),(28,8)); HF=dict(knob='High Freq',order=5,steps='7',pos='5',names='3k|4k|5k|8k|10k|12k|16k')
s.C('CH1',34,23,'3.3n'); s.wire((28,23),(32,23)); s.wire((36,23),(40,23))
for k,(c,v,pos) in enumerate((('CH2','3.5n',7),('CH3','3.2n',5),('CH4','5n',3))):
    y=18-5*k; s.wire((26,y),(28,y)) if y!=8 else None; s.part('SW','SH%d'%(k+1),30,y,**{**HF,'from':str(pos),'on':'open','set':'open'}); s.wire((32,y),(34,y)); s.C(c,36,y,v); s.wire((38,y),(40,y))
s.wire((40,8),(40,23))
s.wire((40,23),(42,23)); x=42
for k,(v,r,pos) in enumerate((('75m','30',2),('10m','5',3),('50m','20',4),('5m','3',5),('12m','6',6),('4m','2',7))):
    s.wire((x,23),(x+1,23)); s.part('L','LH%d'%(k+1),x+3,23,value=v,r=r); s.wire((x+5,23),(x+6,23)); s.wire((x,23),(x,18),(x+1,18)); s.part('SW','SL%d'%(k+1),x+3,18,**{**HF,'from':str(pos)}); s.wire((x+5,18),(x+6,18),(x+6,23)); x+=6
s.wire((x,23),(x+1,23)); s.part('L','LH7',x+3,23,value='19m',r='9'); s.wire((x+5,23),(x+7,23)); s.part('POT','P5',x+9,23,0,True,value='2k',taper='linear',knob='Bandwidth',order=6,set=5); s.wire((x+9,25),(x+9,26),(x+12,26),(x+12,23)); s.wire((x+11,23),(x+14,23)); s.net(x+14,23,'X',1)
# ---- high cut: capacitor from that knob's wiper to the foot
s.wire((22,33),(24,33)); s.R('R2',26,33,'75'); s.wire((28,33),(30,33)); s.part('ROTARY','SA',34,33,0,True,positions='3',knob='Atten Freq',order=8,set='2',names='5k|10k|20k'); s.wire((30,33),(31,33))
for k,(c,v) in enumerate((('CA1','150n'),('CA2','47n'),('CA3','22n'))): y=28+2*k; s.wire((37,y),(39,y)); s.C(c,41,y,v); s.wire((43,y),(45,y))
s.wire((45,28),(45,38)); s.wire((45,38),(43,38)); s.net(43,38,'Foot',3)
# ---- low cut, and the output of the filter
s.wire((20,28),(16,28),(16,52),(20,52)); s.wire((20,52),(20,53)); s.part('POT','P4',22,53,0,True,value='100k',taper='audio',mid='15',knob='Low Atten',order=3,set=0); s.wire((22,55),(22,56),(25,56),(25,53)); s.wire((24,53),(44,53)); LF=dict(positions='4',knob='Low Freq',order=1,set='3',names='20 Hz|30 Hz|60 Hz|100 Hz')
s.wire((18,52),(18,66),(20,66)); s.part('ROTARY','SB',34,66,**LF); s.wire((37,66),(40,66),(40,53))
for k,(c,v) in enumerate((('CC1','100n'),('CC2','47n'),('CC3','22n'),('CC4','15n'))): y=61+2*k; s.wire((20,y),(24,y)); s.C(c,26,y,v); s.wire((28,y),(31,y))
s.wire((20,61),(20,67)); s.R('R3',46,53,'1k'); s.wire((48,53),(60,53)); s.net(60,53,'X',1); s.wire((52,53),(52,55)); s.R('R4',52,57,'10k',1); s.wire((52,59),(52,60)); s.net(52,60,'Foot',2)
s.net(54,67,'Foot',3); s.wire((54,67),(55,67)); s.part('ROTARY','SC',58,67,0,True,**LF)
for k,(c,v) in enumerate((('CB1','2.2u'),('CB2','1u'),('CB3','0.47u'),('CB4','0.33u'))): y=62+2*k; s.wire((61,y),(64,y)); s.C(c,66,y,v); s.wire((68,y),(71,y))
s.wire((71,62),(71,70)); s.gnd(71,70)
# ---- the amplifier that makes up for it: push-pull all the way
s.dx=100
s.net(2,20,'X',3); s.wire((2,20),(5,20)); s.part('OT','T2',9,22,0,True,zp='40k',zs='10k',lp='1200',ll='2m',rp='1038',rs='637',cp='20p',watts='0.05',fsat='20'); s.wire((5,20),(7,20)); s.wire((7,24),(7,25)); s.gnd(7,25)
s.wire((11,22),(13,22),(13,23)); s.gnd(13,23); s.wire((11,19),(17,19),(17,14),(21,14)); s.wire((11,25),(17,25),(17,34),(21,34)); s.wire((16,19),(16,20)); s.R('R5',16,22,'15k',1); s.wire((16,24),(18,24)); s.C('C1',20,24,'100p'); s.wire((22,24),(22,25),(17,25))
for y,t,r,f in ((14,'A','R6',-1),(34,'B','R7',1)):
    s.part('TRIODE','V1'+t,24,y,model='12AX7'); s.R('R8'+t,24,y-7,'20k',1); s.wire((24,y-5),(24,y-3)); up(s,24,y-9,y-10,'B1'); s.wire((24,y+3),(24,y+4),(26,y+4)); s.R(r,28,y+4,'360'); s.wire((30,y+4),(33,y+4)); s.net(33,y+4,'F'+t,1)
    s.wire((24,y-4),(36,y-4)); s.C('C2'+t,38,y-4,'0.27u'); s.wire((40,y-4),(43,y-4),(43,y),(51,y)); s.wire((43,y),(43,y+2)); s.R('R9'+t,43,y+4,'1M',1); s.wire((43,y+6),(43,y+7)); s.net(43,y+7,'Bias',2)
    s.part('TRIODE','V2'+t,54,y,model='12AU7'); s.wire((54,y+3),(54,y+4)); s.R('R10'+t,54,y+6,'4.7k',1); s.wire((54,y+8),(54,y+9)); s.gnd(54,y+9); s.wire((54,y+4),(58,y+4)); s.net(58,y+4,'K'+t,1)
s.C('C3',64,26,'47u',1); up(s,64,24,23,'KA'); s.wire((64,28),(64,29)); s.net(64,29,'KB',2)
s.wire((54,11),(54,10),(68,10),(68,19),(72,19)); s.wire((54,31),(54,30),(68,30),(68,25),(72,25)); s.part('OT','T3',74,22,zp='20k',zs='600',lp='300',ll='4m',rp='500',rs='35',cp='50p',watts='1',fsat='20'); s.wire((72,22),(70,22)); s.net(70,22,'B+',3)
s.wire((76,24),(76,25)); s.gnd(76,25); s.wire((76,20),(96,20)); s.wire((80,20),(80,23)); s.R('R11',80,25,'1k',1); s.wire((80,27),(80,28)); s.C('C4',80,30,'3.3n',1); s.wire((80,32),(80,33)); s.gnd(80,33); drop(s,'R','RL',88,20,'600'); s.part('OUT','OUT1',98,20,fs='8.7')
s.wire((84,20),(84,40)); s.part('OT','T3F',88,42,0,True,zp='4.2',zs='600',lp='0.08',ll='0.2u',rp='24',rs='1',cp='0',watts='5',fsat='10'); s.wire((84,40),(86,40)); s.wire((86,44),(86,45)); s.gnd(86,45); s.wire((90,39),(93,39)); s.net(93,39,'FA',1); s.wire((90,45),(93,45)); s.net(93,45,'FB',1); s.wire((90,42),(97,42),(97,43)); s.R('R12',97,45,'1k',1); s.wire((97,47),(97,48)); s.gnd(97,48); s.R('R13',104,42,'820',1); up(s,104,40,39,'FA'); s.wire((104,44),(104,45)); s.net(104,45,'FB',2)
s.dy=52
dcsupply(s,10,'V4','B+','265','700'); rc(s,20,'B+','R14','22k','C5','39u','B1'); s.net(36,10,'B1',3); s.wire((36,10),(37,10)); s.R('R15',39,10,'470k'); s.wire((41,10),(50,10)); s.net(50,10,'Bias',1); drop(s,'R','R16',44,10,'100k')
s.dy=0; s.dx=0
s.save('03 Pultec EQP-1A.solder',OUT)

# =====================================================================================================================
def tr(s,name,x,y,bf,m='2N5088',**k): s.part('BJT',name,x,y,model=m,tweak=f'bf={bf}',**k)
def down(s,kind,name,x,y0,v,**k):
    """Vertical part right at (x,y0), then ground."""
    s.part(kind,name,x,y0+2,1,value=v,**k); s.wire((x,y0+4),(x,y0+5)); s.gnd(x,y0+5)
NOTES='''The tape echo of Jimmy Page, Brian May and Eddie Van Halen: Maestro's solid-state Echoplex EP-3. A loop of tape runs at one speed. Echo Delay slides the record head along it, so the delay glides when you move it, and new notes bend while it moves.

Echo Sustain sets how many repeats there are, and far up they feed themselves until they run away into a howl, limited by the tape. Echo Volume goes from the dry sound to the echo alone. The preamp colours the dry sound as well, with the unit in the rack and Echo Volume down. Record Level is the trimmer inside: higher is thicker and more distorted.

Follows the circuit in Maestro's service manual for serial numbers 9451 to 12960 (archive.org), with the voltages printed on it. Delay from 80 to 700 ms.

Estimated: what the heads give and when the tape is full, set so that the record amplifier runs out of room just after the tape does; the wobble, within the manual's 0.3 %; and the transistors, close relatives of the ones on the drawing.

Left out: the bias oscillator, the erase head, sound-on-sound and tape noise. A pad in front and a level at the end, which the real one doesn't have, fit its instrument level to the studio level in the rack.'''
s=S('Maestro Echoplex EP-3',NOTES,rack=())
s.part('IN','IN1',4,20,rs='50'); s.wire((6,20),(7,20)); s.R('PAD1',9,20,'10k'); s.wire((11,20),(15,20)); drop(s,'R','PAD2',13,20,'1.5k'); s.C('C1',17,20,'0.047u'); s.wire((19,20),(20,20)); s.R('R1',22,20,'100k'); s.wire((24,20),(34,20)); drop(s,'R','R2',27,20,'1M'); drop(s,'C','C2',31,20,'100p')
s.part('JFET','Q5',36,20,model='2N5457'); s.wire((36,18),(36,16)); s.R('R3',36,14,'22k',1); up(s,36,12,10,'VP'); s.wire((36,22),(36,23)); down(s,'R','R4',36,23,'3.3k')
s.wire((36,17),(39,17)); s.C('C3',41,17,'0.1u'); s.wire((43,17),(47,17)); s.wire((45,17),(45,15)); s.net(45,15,'Pre'); s.R('R5',49,17,'100k'); s.wire((51,17),(66,17)); s.wire((60,17),(60,19)); pot(s,'P3',60,21,'500k',taper='audio',mid='15',knob='Echo Volume',order=3,set=4.5); s.wire((62,21),(63,21),(63,22)); s.gnd(63,22)
s.wire((60,23),(60,25)); s.net(50,25,'Echo',3); s.wire((50,25),(52,25)); s.R('R6',54,25,'220k'); s.wire((56,25),(66,25)); drop(s,'C','C4',58,25,'470p'); drop(s,'R','R7',64,25,'100k'); s.R('R8',68,17,'100k'); s.R('R9',68,25,'100k'); s.wire((70,25),(73,25),(73,17)); s.wire((70,17),(78,17)); drop(s,'R','RL',76,17,'470k'); s.part('OUT','OUT1',80,17,fs='8.7',level='16')
s.net(88,17,'Echo',3); s.wire((88,17),(90,17),(90,19)); pot(s,'P2',90,21,'500k',taper='audio',mid='15',knob='Echo Sustain',order=2,set=5); s.wire((90,23),(90,24)); s.gnd(90,24); s.wire((92,21),(94,21)); s.net(94,21,'Sustain',1)
# ---- record amplifier
s.dy=40
s.net(4,10,'Pre',3); s.wire((4,10),(13,10)); s.wire((8,10),(8,11)); pot(s,'P4',8,13,'500k',taper='audio',mid='15',knob='Record Level',order=4,set=6); s.wire((8,15),(8,16)); s.gnd(8,16); s.wire((10,13),(13,13)); s.R('R10',15,13,'47k'); s.C('C5',15,10,'0.002u'); s.wire((17,10),(17,13)); s.wire((17,13),(30,13))
s.net(9,20,'Sustain',3); s.wire((9,20),(13,20)); drop(s,'C','C6',11,20,'100p'); s.C('C7',15,20,'0.0015u'); s.wire((17,20),(18,20)); s.R('R11',20,20,'470k'); s.wire((22,20),(24,20),(24,13))
s.C('C8',32,13,'0.1u'); s.wire((34,13),(42,13)); drop(s,'R','R12',37,13,'47k'); tr(s,'Q3',44,13,250); s.wire((44,11),(44,5)); s.R('R13',44,3,'22k',1); up(s,44,1,0,'VR'); s.R('R14',42,9,'470k'); s.wire((40,9),(40,13)); s.wire((44,15),(44,17)); down(s,'R','R15',44,17,'1k'); s.wire((44,16),(48,16),(48,17)); down(s,'C','C9',48,17,'100u')
s.wire((44,8),(50,8)); s.C('C10',52,8,'0.1u'); s.wire((54,8),(56,8)); s.R('R16',58,8,'22k'); s.wire((55,8),(55,4),(56,4)); s.C('C11',58,4,'0.002u'); s.wire((60,4),(61,4),(61,8)); s.wire((60,8),(70,8)); s.wire((64,8),(64,6)); s.R('R17',64,4,'4.7M',1); up(s,64,2,0,'VR'); s.wire((67,8),(67,9)); s.C('C12',67,11,'0.33u',1); s.wire((67,13),(67,14)); down(s,'R','R18',67,14,'10k')
tr(s,'Q4',72,8,175); s.wire((72,6),(72,4)); s.R('R19',72,2,'10k',1); up(s,72,0,-2,'VR'); s.wire((72,10),(72,12)); down(s,'R','R20',72,12,'2.2k'); s.wire((72,11),(76,11),(76,12)); s.C('C13',76,14,'0.003u',1); s.wire((76,16),(76,17)); s.part('L','L1',76,19,1,value='18m',r='40'); s.wire((76,21),(76,22)); s.gnd(76,22); s.wire((76,16),(80,16),(80,17)); down(s,'R','R21',80,17,'3.3k')
s.wire((72,5),(78,5)); s.C('C14',80,5,'1u'); s.wire((82,5),(84,5)); s.part('L','L2',86,5,value='18m',r='40'); s.wire((83,5),(83,1),(84,1)); s.C('C15',86,1,'200p'); s.wire((88,1),(89,1),(89,5)); s.wire((88,5),(93,5))
# ---- the tape
s.part('TAPE','TAPE1',97,7,d1='0',moves='the record head',slow='0.08',fast='0.7',rrec='70',full='0.22m',gain='5.65m',rplay='395',top='5.4k',wow='0.06',wowhz='0.9',flutter='0.07'); s.net(91,7,'Slide',3); s.wire((91,7),(93,7)); s.wire((93,9),(93,10)); s.gnd(93,10)
# ---- playback amplifier
s.wire((101,4),(104,4)); s.C('C16',106,4,'1u'); s.wire((108,4),(114,4)); s.wire((111,4),(111,6)); s.R('R22',111,8,'470k',1); s.wire((111,10),(111,11)); s.net(111,11,'E2',2); tr(s,'Q1',116,4,400); s.wire((116,2),(116,0)); s.R('R23',116,-2,'22k',1); up(s,116,-4,-6,'VQ')
s.wire((116,6),(116,7)); s.R('R24',116,9,'1k',1); s.wire((116,11),(116,12)); down(s,'R','R25',116,12,'100'); s.wire((116,7),(120,7)); s.C('C17',120,9,'100u',1); s.wire((116,11),(122,11)); s.net(122,11,'FBK',1)
s.wire((116,1),(123,1)); tr(s,'Q2',125,1,400); s.wire((125,-1),(125,-3)); s.R('R26',125,-5,'10k',1); up(s,125,-7,-9,'VP'); s.wire((125,3),(125,6)); down(s,'R','R27',125,6,'3.3k'); s.wire((125,5),(131,5)); s.net(131,5,'E2',1); s.wire((129,5),(129,6)); down(s,'C','C18',129,6,'100u')
s.wire((125,-2),(130,-2)); s.R('R28',132,-2,'18k'); s.wire((134,-2),(135,-2)); s.C('C19',137,-2,'0.003u'); s.wire((139,-2),(141,-2)); s.net(141,-2,'FBK',1); s.wire((128,-2),(128,-5),(130,-5)); s.C('C20',132,-5,'0.02u'); s.wire((134,-5),(136,-5)); s.net(136,-5,'Echo',1)
# ---- supplies, and the slide
s.dy=76
dcsupply(s,10,'V1','VR','22','20'); rc(s,20,'VR','R29','1k','C21','35u','VP'); rc(s,36,'VP','R30','10k','C22','35u','VQ')
dcsupply(s,60,'V2','Ref','1','1'); s.net(70,8,'Ref'); s.wire((70,8),(70,9)); pot(s,'P1',70,11,'10k',taper='linear',knob='Echo Delay',order=1,set=4.5); s.wire((70,13),(70,14)); s.gnd(70,14); s.wire((72,11),(75,11)); s.net(75,11,'Slide',1)
s.dy=0
s.save('05 Maestro Echoplex EP-3.solder',OUT)

# =====================================================================================================================
def contact(s,name,x,y,rot=0,**k): s.part('SW',name,x,y,rot,**k)
NOTES='''The echo of Hank Marvin, David Gilmour and Syd Barrett: Binson's Echorec 2, model T7E. Instead of tape, a steel wire wound on the rim of a heavy drum passes the record head and four playback heads, 75 milliseconds apart.

Heads chooses who plays: one head alone (1 to 4), two together (5 is 1 and 2, 6 is 2 and 3, 7 is 3 and 4, 8 is 1 and 3, 9 is 2 and 4), three (10 is 1, 2 and 3; 11 is 2, 3 and 4), or all four (12). Mode: Echo plays each once, Repeat feeds the chosen heads back into the drum, Swell feeds back all four, which builds up to something like a reverb. Swell sets how long that lasts, and Input how hard the drum is driven.

Follows the T7E circuit as drawn and measured by Effectrode (effectrode.com), with its voltages. Ten of its tube sections are simulated.

Estimated: what the heads give, when the wire is full and how much treble survives (about 10 kHz with the later heads); the trimmers' positions; and the drum's small wobble, once for every turn. Motor is not on the original, whose drum always turns at one speed (the middle of the knob). It is a well-known modification.

Left out: the magic eye, the bias oscillator, the erase head and noise. The pad in front and the level at the end fit it to the studio level in the rack.'''
s=S('Binson Echorec T7E',NOTES,rack=())
def stage(s,name,x,y,rp,supply,rk=None,ck=None,model='12AX7',n=''):
    """A triode at (x,y) with plate resistor and, unless its cathode is grounded, cathode resistor and capacitor."""
    s.part('TRIODE',name,x,y,model=model); s.wire((x,y-3),(x,y-5)); s.R('RP'+n,x,y-7,rp,1); up(s,x,y-9,y-10,supply)
    if rk is None: s.wire((x,y+3),(x,y+4)); s.gnd(x,y+4); return
    s.wire((x,y+3),(x,y+4)); down(s,'R','RK'+n,x,y+4,rk)
    if ck: s.wire((x,y+4),(x+4,y+4)); down(s,'C','CK'+n,x+4,y+4,ck)
s.part('IN','IN1',4,20,rs='50'); s.wire((6,20),(7,20)); s.R('PAD1',9,20,'47k'); s.wire((11,20),(15,20)); drop(s,'R','PAD2',13,20,'3.3k'); s.C('C1',17,20,'0.047u'); s.wire((19,20),(20,20)); s.R('R1',22,20,'47k'); s.wire((24,20),(31,20)); drop(s,'R','R2',27,20,'1M')
stage(s,'V4A',34,20,'100k','B160',n='1'); s.wire((34,16),(37,16)); s.C('C2',39,16,'0.047u'); s.wire((41,16),(44,16)); s.net(44,16,'Pre',1)
s.net(50,18,'Pre',3); s.wire((50,18),(52,18),(52,19)); pot(s,'P1',52,21,'500k',taper='audio',mid='15',knob='Input',order=3,set=5); s.wire((52,23),(52,24)); s.gnd(52,24); s.wire((54,21),(56,21)); s.C('C3',58,21,'0.01u'); s.wire((60,21),(66,21)); drop(s,'R','R3',63,21,'1M')
s.part('TRIODE','V5A',69,21,model='12AX7'); s.wire((69,24),(69,25)); down(s,'R','R4',69,25,'560'); s.net(74,21,'Back',3); s.wire((74,21),(75,21)); s.C('C4',77,21,'0.01u'); s.wire((79,21),(87,21)); drop(s,'R','R5',81,21,'1M'); drop(s,'C','C5',85,21,'470p'); s.part('TRIODE','V5B',90,21,model='12AX7'); s.wire((90,24),(90,25)); down(s,'R','R6',90,25,'560')
s.wire((69,18),(69,16),(90,16),(90,18)); s.wire((78,16),(78,15)); s.R('R7',78,13,'47k',1); up(s,78,11,10,'B220'); s.wire((90,16),(94,16)); s.C('C6',96,16,'0.047u'); s.wire((98,16),(100,16)); s.net(100,16,'Record',1)
# ---- record amplifier and drum
s.dy=36
s.net(4,12,'Record',3); s.wire((4,12),(7,12)); s.R('R8',9,12,'330k'); s.wire((6,12),(6,8),(7,8)); s.C('C7',9,8,'150p'); s.wire((11,8),(12,8),(12,12)); s.wire((11,12),(23,12)); s.wire((15,12),(15,13)); s.R('R9',15,15,'120k',1); s.wire((15,17),(15,18)); down(s,'R','R10',15,18,'560k'); s.wire((15,18),(19,18)); down(s,'C','C8',19,18,'0.01u')
stage(s,'V6A',26,12,'47k','B280','1.5k','0.022u','12AU7',n='2'); s.wire((26,8),(30,8)); s.C('C9',32,8,'0.047u'); s.wire((34,8),(35,8)); s.R('R11',37,8,'27k'); s.wire((39,8),(42,8))
s.part('TAPE','DRUM',46,10,d1='75m',d2='150m',d3='225m',d4='300m',slow='0.6',fast='1.4',rrec='400',full='0.16m',gain='117m',rplay='600',top='5.7k',wow='0.08',wowhz='1.1',flutter='0.04'); s.net(40,10,'Motor',3); s.wire((40,10),(42,10)); s.wire((42,12),(42,13)); s.gnd(42,13)
for k in range(4): s.wire((50,7+2*k),(52,7+2*k)); s.net(52,7+2*k,'H%d'%(k+1),1)
for k in range(4):       # one tube for each playback head
    x=62+36*k; n=str(k+3); q=str(k+1)
    s.net(x,12,'H'+q,3); s.wire((x,12),(x+3,12)); drop(s,'C','CA'+q,x+1,12,'220p'); s.C('CB'+q,x+5,12,'0.0022u'); s.wire((x+7,12),(x+11,12)); drop(s,'R','RA'+q,x+8,12,'10M'); stage(s,'V%d'%(k+7),x+14,12,'47k','B160',n=n)
    s.wire((x+14,8),(x+22,8)); down(s,'C','CC'+q,x+18,8,'330p'); s.C('CD'+q,x+21,10,'0.022u',1); down(s,'R','RB'+q,x+21,12,'2.2k'); s.C('CE'+q,x+24,8,'0.01u'); s.wire((x+26,8),(x+28,8),(x+28,9)); pot(s,'T4'+q,x+28,11,'500k',taper='linear',set=5); s.wire((x+28,13),(x+28,14)); s.gnd(x+28,14); s.wire((x+30,11),(x+31,11)); s.net(x+31,11,'L'+q,1)
# ---- which heads play, and what goes back to the drum
s.dy=70
HD=dict(knob='Heads',order=1,steps='12',pos='4',names='1|2|3|4|1+2|2+3|3+4|1+3|2+4|1 to 3|2 to 4|All')
for k,at in enumerate(('1 5 8 10 12','2 5 6 9 10 11 12','3 6 7 8 10 11 12','4 7 9 11 12')):
    y=10+4*k; q=str(k+1); s.net(4,y,'L'+q,3); s.wire((4,y),(6,y)); contact(s,'SA'+q,8,y,at=at,**HD); s.wire((10,y),(13,y)); s.net(22,y,'L'+q,3); s.wire((22,y),(23,y)); s.R('RC'+q,25,y,'330k'); s.wire((27,y),(29,y))
s.wire((13,10),(13,22)); s.wire((13,16),(15,16)); s.net(15,16,'Bus',1); s.wire((29,10),(29,22)); MO=dict(knob='Mode',order=2,steps='3',pos='2',names='Echo|Repeat|Swell')
s.wire((29,22),(29,23)); contact(s,'SB3',29,25,1,at='1 2',**MO); s.wire((29,27),(29,30)); s.gnd(29,30); s.wire((29,16),(33,16)); contact(s,'SB2',35,16,at='3',**MO); s.wire((37,16),(40,16)); s.net(23,33,'Bus',3); s.wire((23,33),(28,33)); s.R('R12',30,33,'150k'); s.wire((32,33),(33,33),(33,26)); contact(s,'SB1',35,26,at='2',**MO); s.wire((37,26),(40,26),(40,16)); s.wire((40,20),(42,20)); s.R('R13',44,20,'22k'); s.wire((46,20),(48,20),(48,21)); pot(s,'P2',48,23,'250k',taper='audio',mid='20',knob='Swell',order=4,set=5); s.wire((48,25),(48,26)); s.gnd(48,26); s.wire((50,23),(51,23)); s.R('R14',53,23,'47k'); s.wire((55,23),(57,23)); s.net(57,23,'Back',1)
# ---- tone, volume, and the mix with the dry sound
s.net(64,16,'Bus',3); s.wire((64,16),(73,16)); drop(s,'R','R15',68,16,'1M'); stage(s,'V3A',76,16,'47k','B220','1.5k','0.022u',n='7'); s.wire((76,12),(81,12)); s.C('C10',83,12,'0.022u'); s.wire((85,12),(86,12)); s.R('R16',88,12,'47k'); s.wire((90,12),(102,12),(102,13)); s.wire((94,12),(94,13)); s.C('C11',94,15,'0.0022u',1); s.wire((94,17),(94,18)); s.part('POT','P3',94,20,1,False,value='1M',taper='audio',mid='15',knob='Tone',order=6,set=7); s.wire((92,20),(91,20),(91,22),(94,22)); s.wire((94,22),(94,23)); s.gnd(94,23)
pot(s,'P4',102,15,'500k',taper='audio',mid='20',knob='Volume',order=5,set=5); s.wire((102,17),(102,18)); s.gnd(102,18); s.wire((104,15),(106,15)); s.R('R17',108,15,'470k'); s.wire((110,15),(120,15)); s.net(102,8,'Pre',3); s.wire((102,8),(106,8)); s.R('R18',108,8,'680k'); s.wire((110,8),(113,8),(113,15)); drop(s,'R','R19',116,15,'47k')
s.C('C12',122,15,'0.01u'); s.wire((124,15),(129,15)); s.part('TRIODE','V4B',132,15,model='12AX7'); up(s,132,12,10,'B160'); s.wire((132,18),(132,20)); s.R('R20',132,22,'1.5k',1); s.wire((132,24),(132,26)); down(s,'R','R21',132,26,'47k'); s.wire((126,15),(126,18)); s.R('R22',126,20,'1M',1); s.wire((126,22),(126,25),(132,25)); s.wire((132,19),(136,19)); s.C('C13',138,19,'0.27u'); s.wire((140,19),(148,19)); drop(s,'R','RL',144,19,'47k'); s.part('OUT','OUT1',150,19,fs='8.7',level='16')
s.dy=108
dcsupply(s,10,'VA','B280','280','500'); dcsupply(s,20,'VB','B220','220','500'); dcsupply(s,30,'VC','B160','160','500'); dcsupply(s,44,'VM','Ref','1','1'); s.net(54,8,'Ref'); s.wire((54,8),(54,9)); pot(s,'P5',54,11,'10k',taper='linear',knob='Motor',order=7,set=5); s.wire((54,13),(54,14)); s.gnd(54,14); s.wire((56,11),(59,11)); s.net(59,11,'Motor',1)
s.dy=0
s.save('06 Binson Echorec T7E.solder',OUT)

# =====================================================================================================================
NOTES='''The echo of reggae, dub and Radiohead: Roland's RE-201 Space Echo. A loose loop of tape runs past a record head and three playback heads, and the motor's speed sets the time, so the repeats already on the tape bend in pitch when you turn Repeat Rate.

Mode is the big switch: 1 to 3 play one head each, 4 heads 2 and 3; 5 to 11 are heads 1, 2, 3, 1+2, 2+3, 1+3 and all three, each with the spring reverb; 12 is the reverb alone. Intensity is the number of repeats, and past about 6 it feeds itself and takes off. Bass and Treble only change the echo. Input drives the preamp and the tape.

Follows the circuit in Roland's service notes for the RE-101 and RE-201 (archive.org), with the voltages and signal levels printed on it. The heads are 69, 131 and 189 ms away at the fastest speed and 177, 337 and 489 ms at the slowest, as Universal Audio gives for the real one.

Estimated: what the heads give and when the tape is full, set to the levels on the drawing; the wobble; the reverb's driver chip, drawn here as an ideal amplifier, and its springs; and the transistors, close relatives of the ones on the drawing.

Left out: the microphone inputs, the level meter, the bias oscillator, the erase head and noise. The pad in front and the level at the end fit it to the studio level in the rack.'''
s=S('Roland RE-201 Space Echo',NOTES,rack=())
def pnp(s,name,x,y,bf): s.part('BJT',name,x,y,2,True,model='2N3906',tweak=f'bf={bf}')       # emitter on top
def preamp(s,x,y,p,q,inn,out,fb,boot=False):
    """Roland's three-transistor amplifier. p: a letter for its parts, q: its transistors."""
    s.net(x,y,inn,3); s.wire((x,y),(x+1,y)); s.C('C1'+p,x+3,y,'1u'); s.wire((x+5,y),(x+6,y)); s.R('R1'+p,x+8,y,'1k'); s.wire((x+10,y),(x+20,y)); s.wire((x+13,y),(x+13,y+1)); s.R('R2'+p,x+13,y+3,'47k',1); down(s,'R','R3'+p,x+13,y+5,'56k'); s.R('R4'+p,x+7,y+5,'82k'); s.wire((x+9,y+5),(x+13,y+5)); s.wire((x+5,y+5),(x+4,y+5)); s.net(x+4,y+5,'VF',3)
    tr(s,q[0],x+22,y,500); s.wire((x+17,y),(x+17,y-3),(x+18,y-3)); s.C('C2'+p,x+20,y-3,'100p'); s.wire((x+22,y-2),(x+22,y-5)); s.R('R5'+p,x+22,y-7,'15k',1); up(s,x+22,y-9,y-10,'V15'); s.wire((x+22,y+2),(x+22,y+5)); down(s,'R','R6'+p,x+22,y+5,'39k'); s.wire((x+22,y+4),(x+27,y+4),(x+27,y+5)); s.C('C3'+p,x+27,y+7,'22u' if boot else '100u',1); down(s,'R','R7'+p,x+27,y+9,'270'); s.wire((x+27,y+9),(x+30,y+9)); s.net(x+30,y+9,'F'+p,1)
    if boot: s.wire((x+13,y+5),(x+16,y+5)); s.C('C4'+p,x+18,y+5,'47u'); s.wire((x+20,y+5),(x+22,y+5))
    s.wire((x+22,y-4),(x+30,y-4)); pnp(s,q[1],x+32,y-4,250); s.wire((x+32,y-6),(x+32,y-7)); s.R('R8'+p,x+32,y-9,'180',1); s.wire((x+32,y-11),(x+32,y-12)); s.R('R9'+p,x+32,y-14,'1.5k',1); up(s,x+32,y-16,y-18,'V15'); s.wire((x+32,y-12),(x+36,y-12)); s.C('C5'+p,x+36,y-14,'100u',1); s.wire((x+36,y-16),(x+32,y-16))
    s.wire((x+32,y-2),(x+32,y+2)); down(s,'R','R10'+p,x+32,y+2,'10k'); s.wire((x+32,y+1),(x+36,y+1),(x+36,y+2)); down(s,'C','C6'+p,x+36,y+2,'470p'); s.wire((x+32,y),(x+40,y)); tr(s,q[2],x+42,y,500); up(s,x+42,y-2,y-4,'V15'); s.wire((x+42,y+2),(x+42,y+4)); down(s,'R','R11'+p,x+42,y+4,'5.6k'); s.wire((x+42,y+3),(x+48,y+3)); s.net(x+48,y+3,out,1)
    s.net(x+50,y-8,'F'+p,3); s.wire((x+50,y-8),(x+51,y-8)); s.part(*fb[:2],x+53,y-8,value=fb[2]); s.wire((x+55,y-8),(x+57,y-8)); s.net(x+57,y-8,out,1)
s.part('IN','IN1',4,24,rs='50'); s.wire((6,24),(7,24)); s.R('PAD1',9,24,'10k'); s.wire((11,24),(16,24),(16,25)); drop(s,'R','PAD2',13,24,'820'); pot(s,'P8',16,27,'10k',taper='linear',knob='Input',order=8,set=5); s.wire((16,29),(16,30)); s.gnd(16,30); s.wire((18,27),(20,27)); s.R('R3',22,27,'47k'); s.wire((24,27),(30,27)); s.net(30,27,'Mic',1); drop(s,'R','R1',27,27,'2.35k')
preamp(s,38,24,'a',('Q1','Q12','Q2'),'Mic','Dry',('R','R33','120k'))
# ---- record amplifier
s.net(104,24,'Dry',3); s.wire((104,24),(105,24)); s.C('C30',107,24,'10u'); s.wire((109,24),(112,24)); s.wire((110,24),(110,20)); s.net(110,20,'J'); s.R('R35',114,24,'27k'); s.wire((116,24),(119,24)); s.wire((117,24),(117,20)); s.net(117,20,'Mix'); s.C('C31',121,24,'1u'); s.wire((123,24),(124,24)); s.R('R36',126,24,'1k'); s.wire((128,24),(136,24)); drop(s,'R','R37',131,24,'470k'); s.wire((134,24),(134,18)); tr(s,'Q3',138,24,500)
s.wire((138,22),(138,16)); s.R('R39',138,14,'10k',1); up(s,138,12,10,'V17'); s.R('R38',136,18,'1M'); s.C('C32',136,21,'100p'); s.wire((138,26),(138,27)); down(s,'R','R40',138,27,'1k')
s.wire((138,20),(142,20)); s.C('C33',144,20,'10u'); s.wire((146,20),(148,20),(148,21)); s.part('POT','VR11',148,23,3,True,value='20k',taper='linear',set=5); down(s,'R','R41',148,25,'22k'); s.wire((150,23),(151,23)); s.R('R42',153,23,'27k'); s.wire((155,23),(156,23)); s.C('C34',158,23,'1u'); s.wire((160,23),(168,23)); drop(s,'R','R44',163,23,'22k'); s.wire((163,23),(163,21)); s.R('R43',163,19,'150k',1); up(s,163,17,15,'V17'); tr(s,'Q4',170,23,500); s.wire((170,21),(170,19)); s.R('R45',170,17,'4.7k',1); up(s,170,15,13,'V17'); s.wire((170,25),(170,27)); down(s,'R','R47',170,27,'1k'); s.wire((170,26),(174,26),(174,27)); down(s,'C','C35',174,27,'0.068u')
s.wire((170,20),(175,20)); s.C('C36',177,20,'1u'); s.wire((179,20),(180,20)); s.R('R48',182,20,'6.8k'); s.wire((184,20),(185,20)); s.part('L','L21',187,20,value='14m',r='60'); s.wire((185,20),(185,16)); s.C('C37',187,16,'470p'); s.wire((189,16),(189,20)); s.wire((189,20),(193,20))
s.part('TAPE','TAPE1',197,22,d1='177m',d2='337m',d3='489m',slow='1',fast='2.565',rrec='600',full='0.3m',gain='25.6m',rplay='600',top='3.35k',wow='0.06',wowhz='1.3',flutter='0.09'); s.net(191,22,'Motor',3); s.wire((191,22),(193,22)); s.wire((193,24),(193,25)); s.gnd(193,25)
MO=dict(knob='Mode',order=1,steps='12',pos='2',names='1|2|3|2+3|1 R|2 R|3 R|1+2 R|2+3 R|1+3 R|All R|Reverb')
for k,at in enumerate(('1 5 8 10 11','2 4 6 8 9 11','3 4 7 9 10 11')): y=19+2*k; X=205+6*k; s.wire((201,y),(X,y)) ; s.wire((X,y),(X,y+6-2*k)); contact(s,'S1'+'bcd'[k],X,27,1,at=at,**MO); s.wire((X,25),(X,y+6-2*k)); s.wire((X,29),(X,31))
s.wire((205,31),(221,31)); s.net(221,31,'Play',1)
# ---- playback amplifier, and back to the tape
s.dy=40
preamp(s,4,24,'b',('Q5','Q13','Q6'),'Play','Heard',('C','C59','0.0068u'),True)
s.net(68,24,'Heard',3); s.wire((68,24),(69,24)); s.C('C56',71,24,'0.1u'); s.wire((73,24),(90,24),(90,25)); s.wire((76,24),(76,22)); s.part('R','VR12',76,20,1,value='15k'); s.wire((76,18),(76,17)); s.R('R73',76,15,'10k',1); s.wire((76,13),(76,12),(80,12)); drop(s,'C','C61',78,12,'0.0022u'); s.net(80,12,'Again',1)
s.net(84,10,'Mix',3); s.wire((84,10),(86,10),(86,11)); pot(s,'P2',86,13,'20k',taper='linear',knob='Intensity',order=3,set=3); s.wire((86,15),(86,16)); s.gnd(86,16); s.wire((88,13),(90,13)); s.net(90,13,'Again',1)
pot(s,'P3',90,27,'20k',taper='linear',knob='Echo Volume',order=4,set=5); s.wire((90,29),(90,30)); s.gnd(90,30); s.wire((92,27),(93,27)); s.R('R74',95,27,'1k'); s.wire((97,27),(98,27)); s.C('C62',100,27,'0.47u'); s.wire((102,27),(112,27)); drop(s,'C','C63',105,27,'0.0047u'); drop(s,'R','R76',109,27,'100k'); s.wire((109,27),(109,24)); s.R('R75',109,22,'47k',1); up(s,109,20,18,'V17'); tr(s,'Q7',114,27,500); up(s,114,25,18,'V17'); s.wire((114,29),(114,31)); down(s,'R','R77',114,31,'39k'); s.wire((114,30),(118,30)); s.C('C64',120,30,'1u'); s.wire((122,30),(128,30)); drop(s,'R','R79',125,30,'1M')
# ---- bass and treble, in the feedback of Q8
s.wire((128,14),(128,44)); s.wire((128,14),(129,14)); s.R('R78',131,14,'10k'); s.wire((133,14),(136,14)); s.part('POT','P6',138,14,value='100k',taper='linear',knob='Bass',order=6,set=5); s.wire((140,14),(143,14)); s.R('R82',145,14,'10k'); s.wire((147,14),(164,14)); s.wire((134,14),(134,18)); s.C('C65',136,18,'0.039u'); s.C('C66',140,18,'0.039u'); s.wire((142,18),(142,14)); s.wire((138,16),(138,25)); s.R('R80',138,27,'10k',1); s.wire((138,29),(138,30)); s.R('R83',138,32,'4.7k',1); s.wire((138,34),(138,38)); s.C('C67',138,40,'0.0039u',1)
s.wire((128,44),(136,44)); s.part('POT','P7',138,44,2,True,value='100k',taper='linear',knob='Treble',order=7,set=5); s.wire((140,44),(164,44)); s.wire((138,30),(143,30)); s.C('C68',145,30,'4.7u'); s.wire((147,30),(150,30)); tr(s,'Q8',152,30,500); drop(s,'R','R85',148,30,'27k'); s.wire((148,30),(148,29)); s.R('R84',148,27,'68k',1); up(s,148,25,23,'V17'); s.wire((152,28),(152,27)); s.R('R87',152,25,'3.9k',1); up(s,152,23,21,'V17'); s.wire((152,32),(152,34)); down(s,'R','R88',152,34,'2.2k'); s.wire((152,33),(157,33),(157,34)); down(s,'C','C70',157,34,'47u')
s.wire((152,27),(158,27)); s.C('C69',160,27,'4.7u'); s.wire((162,27),(167,27)); s.wire((164,14),(164,27),(164,44)); s.R('R86',169,27,'22k'); s.wire((171,27),(182,27)); s.net(173,21,'Sum'); s.wire((173,21),(173,27)); s.C('C71',184,27,'1u'); s.wire((186,27),(192,27)); drop(s,'R','R90',189,27,'220k'); s.wire((189,27),(189,25)); s.R('R89',189,23,'220k',1); up(s,189,21,19,'V17'); tr(s,'Q9',194,27,500); up(s,194,25,19,'V17'); s.wire((194,29),(194,31)); down(s,'R','R91',194,31,'4.7k'); s.wire((194,30),(198,30)); s.C('C72',200,30,'10u'); s.wire((202,30),(203,30)); s.R('R92',205,30,'1.5k'); s.wire((207,30),(215,30)); drop(s,'R','R93',210,30,'5.36k'); s.part('OUT','OUT1',217,30,fs='8.7',level='23.5')
# ---- the dry sound
s.dy=90
s.net(4,24,'J',3); s.wire((4,24),(5,24)); s.R('R94',7,24,'220k'); s.wire((9,24),(10,24)); s.C('C73',12,24,'1u'); s.wire((14,24),(22,24)); drop(s,'R','R95',16,24,'47k'); tr(s,'Q11',24,24,500); s.wire((20,24),(20,14)); s.R('R96',22,18,'220k'); s.C('C74',22,14,'47p'); s.wire((24,22),(24,13)); s.R('R8',24,11,'27k',1); up(s,24,9,7,'V17'); s.wire((24,26),(24,27)); down(s,'R','R97',24,27,'560'); s.wire((24,27),(28,27)); down(s,'C','C75',28,27,'10u'); s.wire((24,20),(29,20)); s.C('C76',31,20,'0.47u'); s.wire((33,20),(34,20)); s.R('R9',36,20,'27k'); s.wire((38,20),(44,20)); s.net(44,20,'Sum',1); s.wire((41,20),(41,21)); s.R('R98',41,23,'15k',1); down(s,'C','C77',41,25,'0.33u')
# ---- spring reverb
RV=dict(knob='Mode',order=1,steps='12',pos='2',names=MO['names'])
s.net(54,20,'J',3); s.wire((54,20),(55,20)); contact(s,'S1e',57,20,at='5 6 7 8 9 10 11 12',**RV); s.wire((59,20),(60,20)); s.R('R50',62,20,'330k'); s.wire((64,20),(67,20)); drop(s,'R','R51',66,20,'22k'); s.part('OPAMP','IC1',70,21,model='TL072',vcc='12',vee='-12',limits='never reached')
s.wire((67,22),(67,28),(69,28)); s.wire((67,28),(67,29)); down(s,'R','R52',67,29,'1k'); s.R('R53',71,28,'10k'); s.wire((73,28),(75,28),(75,21)); s.wire((73,21),(79,21)); s.C('C78',81,21,'47u'); s.wire((83,21),(84,21)); s.part('SPRING','Z3F',87,22,zin='600',zout='2250',decay='2',gain='3.5'); s.wire((84,23),(84,24)); s.gnd(84,24); s.wire((90,23),(90,24)); s.gnd(90,24)
s.wire((90,21),(92,21)); s.C('C79',94,21,'4.7u'); s.wire((96,21),(103,21)); drop(s,'R','R55',99,21,'120k'); s.wire((99,21),(99,19)); s.wire((99,19),(99,18),(100,18)); s.R('R54',102,18,'390k'); tr(s,'Q10',105,21,500); s.wire((105,19),(105,17)); s.R('R56',105,15,'10k',1); up(s,105,13,11,'V17'); s.wire((105,23),(105,25)); down(s,'R','R57',105,25,'1k'); s.wire((105,24),(109,24),(109,25)); down(s,'C','C80',109,25,'47u')
s.wire((104,18),(105,18),(112,18)); s.C('C81',114,18,'4.7u'); s.wire((116,18),(119,18),(119,19)); pot(s,'P9',119,21,'50k',taper='audio',mid='15',knob='Reverb',order=5,set=5); s.wire((119,23),(119,24)); s.gnd(119,24); s.wire((121,21),(123,21)); s.R('R58',125,21,'27k'); s.wire((127,21),(129,21)); s.net(129,21,'Sum',1)
# ---- the motor and the supplies
s.dy=128
dcsupply(s,10,'V1','V17','17','1'); dcsupply(s,20,'V2','V15','15','20'); dcsupply(s,30,'V3','VF','12.3','100'); dcsupply(s,40,'V4','Ref','1','1'); s.net(52,8,'Ref'); s.wire((52,8),(52,9)); pot(s,'P1',52,11,'10k',taper='linear',knob='Repeat Rate',order=2,set=5); s.wire((52,13),(52,14)); s.gnd(52,14); s.wire((54,11),(57,11)); s.net(57,11,'Motor',1)
s.dy=0
s.save('07 Roland RE-201 Space Echo.solder',OUT)

# =====================================================================================================================
NOTES='''The legend: Fairchild's 670, twenty tubes and 30 kg, on the Beatles' drums and voices and on most records cut in the sixties. It has no part that turns the sound down. The amplifier's own tubes do it: their grids are wound unevenly, so their gain falls smoothly as the control voltage pushes them further down, and it takes more and more of it.

Turn up Input Gain or Threshold for more limiting. DC Threshold decides how: turned down it starts early and softly, at about 2:1, turned up it waits and then holds tightly. Time Constant goes from quick to slow: 1 lets go in 0.3 seconds, 2 in 0.8, 3 in 2 and 4 in 5. 5 and 6 recover quickly after a single peak and slowly, over 10 to 25 seconds, after a long loud passage.

Follows Fairchild's drawing of the 660, which is one channel of the 670, in its manual (archive.org). The equation of the 6386 tube is the one Peter Raffensperger fitted to General Electric's curves (DAFx 2012). 0 dBFS is 8.7 V peak, so -18 dBFS is 0 dBu.

Not on the drawing and estimated: most of the transformers; the supply of the side chain and the resting points of its tubes; how the DC Threshold control is wired in detail. The four tube pairs of each channel are drawn as one pair (par=4).

Output is not on the original, which has no such control. Left out: the meter, whose needle here shows the gain reduction as calculated, the balance trimmers, and the switch that links the channels: here left and right always turn down together. So is its other mode, which limits the middle and the sides of a stereo record instead of left and right.'''
s=S('Fairchild 670',NOTES,rack=('C7','V1','R3'))
s.part('IN','IN1',4,20,rs='50'); s.wire((6,20),(8,20),(8,21)); pot(s,'P1',8,23,'1k',taper='audio',mid='32',knob='Input Gain',order=1,set=7); s.wire((8,25),(8,26)); s.gnd(8,26); s.wire((10,23),(14,23))
s.part('OT','T1',16,25,0,True,zp='48.6k',zs='600',lp='143',ll='20m',rp='1.5k',rs='30',cp='40p',watts='0.3',fsat='20'); s.wire((14,27),(14,28)); s.gnd(14,28)
s.wire((18,22),(18,14),(29,14)); s.wire((18,28),(18,36),(29,36)); s.wire((18,25),(26,25)); s.net(26,25,'Control',1)
s.wire((22,14),(22,17)); s.R('R1',22,19,'100k',1); s.wire((22,21),(22,25),(22,29)); s.R('R2',22,31,'100k',1); s.wire((22,33),(22,36))
for n,y,r,q,o in (('V1',14,'R4','R6',-5),('V2',36,'R5','R7',-5)):
    s.part('TRIODE',n,32,y,model='6386',par='4'); s.wire((32,y+3),(32,y+4)); s.R(r,32,y+6,'1.8k',1); s.wire((32,y+8),(32,y+9)); s.net(32,y+9,'Tail',2)
    s.wire((32,y-3),(32,y-4),(36,y-4)); s.R(q,38,y-4,'30')
s.wire((32,18),(34,18)); s.R('R3',36,18,'500'); s.wire((38,18),(39,18)); s.net(39,18,'K2',1); s.wire((32,40),(35,40)); s.net(35,40,'K2',1); s.wire((40,10),(46,10),(46,22)); s.wire((40,32),(46,32),(46,28)); s.part('OT','T2',48,25,zp='8k',zs='300',lp='40',ll='8m',rp='150',rs='25',cp='200p',watts='2',fsat='25'); s.wire((46,25),(43,25)); s.net(43,25,'B240',3); s.wire((50,27),(50,28)); s.gnd(50,28)
s.wire((50,23),(62,23),(62,24)); drop(s,'R','RL',54,23,'600'); s.wire((57,23),(57,20)); s.net(57,20,'Line'); pot(s,'P2',62,26,'10k',taper='audio',mid='32',knob='Output',order=5,set=7.5); s.wire((62,28),(62,29)); s.gnd(62,29); s.wire((64,26),(68,26)); s.part('OUT','OUT1',70,26,fs='8.7',level='0')
# ---- the side chain: a push-pull amplifier of its own
s.dy=54
s.net(4,12,'Line',3); s.wire((4,12),(8,12)); s.part('XFMR','T7',10,14,zp='600',zs='173k',lp='5.7',ll='0.5m',rp='20',rs='3k',cp='0',watts='1',fsat='25'); s.wire((8,16),(8,17)); s.gnd(8,17)
s.wire((12,12),(12,8),(14,8)); s.R('R8',16,8,'24k'); s.wire((18,8),(22,8),(22,9)); s.wire((12,16),(12,31),(14,31)); s.R('R9',16,31,'24k'); s.wire((18,31),(22,31),(22,33))
TH=dict(taper='audio',mid='15',knob='Threshold',order=2,set=5)
for n,y in (('R10A',11),('R10B',35)): pot(s,n,22,y,'180k',**TH); s.wire((22,y+2),(22,y+3)); s.net(22,y+3,'Mid',2); s.wire((24,y),(27,y))
for a,b,y,rp,c,g,rp2,rk,rf,w,c2,g2,rs2,p in (('V5A','V6A',11,'R12','C3','R17','R19','R21','R23','W1','C5','R25','R27','V7'),('V5B','V6B',35,'R13','C4','R18','R20','R22','R24','W2','C6','R26','R28','V8')):
    s.part('TRIODE',a,30,y,model='12AX7'); s.wire((30,y-3),(30,y-5)); s.R(rp,30,y-7,'100k',1); up(s,30,y-9,y-10,'B2'); s.wire((30,y+3),(30,y+4)); s.net(30,y+4,'K',2)
    s.wire((30,y-4),(34,y-4)); s.C(c,36,y-4,'0.05u'); s.wire((38,y-4),(40,y-4),(40,y),(44,y)); drop(s,'R',g,40,y,'1M'); s.part('TRIODE',b,47,y,model='12BH7'); s.wire((47,y-3),(47,y-5)); s.R(rp2,47,y-7,'100k',1); up(s,47,y-9,y-10,'B2'); s.wire((47,y+3),(47,y+5)); down(s,'R',rk,47,y+5,'1k'); s.wire((47,y+4),(50,y+4)); s.R(rf,52,y+4,'2.7k'); s.wire((54,y+4),(56,y+4)); s.net(56,y+4,w,1)
    s.wire((47,y-4),(52,y-4)); s.C(c2,54,y-4,'0.1u'); s.wire((56,y-4),(60,y-4),(60,y),(64,y)); drop(s,'R',g2,60,y,'330k','Bias'); s.part('PENTODE',p,67,y,model='6V6GT'); s.wire((67,y+3),(67,y+4)); s.gnd(67,y+4); s.wire((70,y),(71,y)); s.R(rs2,73,y,'560'); s.wire((75,y),(76,y)); s.net(76,y,'B3',1)
s.wire((67,8),(67,6),(82,6),(82,20)); s.wire((67,32),(67,29),(82,29),(82,26)); s.net(79,4,'PA'); s.wire((79,4),(79,6)); s.net(79,31,'PB',2); s.wire((79,31),(79,29)); s.part('OT','T3',84,23,zp='8k',zs='130',lp='20',ll='15m',rp='250',rs='3',cp='200p',watts='12',fsat='30'); s.wire((82,23),(80,23)); s.net(80,23,'B3',3)
s.wire((86,21),(94,21)); s.net(94,21,'A1',1); s.wire((86,25),(94,25)); s.net(94,25,'A2',1); s.R('R31',90,23,'3.9k',1)
s.net(86,33,'PA',3); s.wire((86,33),(88,33)); s.net(86,37,'PB',3); s.wire((86,37),(88,37)); s.part('XFMR','T3F',90,35,zp='200k',zs='600',lp='500',ll='100m',rp='500',rs='20',cp='0',watts='5',fsat='20'); s.net(94,33,'W1',1); s.wire((92,33),(94,33)); s.net(94,37,'W2',1); s.wire((92,37),(94,37))
# ---- rectifier, time constants
s.dy=106
for n,x,a,b in (('D1',10,'Control','A1'),('D2',22,'Control','A2'),('D3',34,'A1','Rest'),('D4',46,'A2','Rest')): s.net(x-3,8,a,3); s.wire((x-3,8),(x-2,8)); s.part('D',n,x,8,model='1N4007'); s.wire((x+2,8),(x+3,8)); s.net(x+3,8,b,1)
s.net(6,14,'Control',3); s.wire((6,14),(64,14)); s.net(6,28,'Rest',3); s.wire((6,28),(64,28))
s.wire((8,14),(8,16)); s.C('C7',8,18,'2u',1); s.wire((8,20),(8,28)); s.wire((14,14),(14,16)); s.R('R32',14,18,'220k',1); s.wire((14,20),(14,28))
TC=dict(knob='Time Constant',order=4,steps='6',pos='2',names='0.3 s|0.8 s|2 s|5 s|Auto|Auto slow')
for k,(at,parts) in enumerate((('1',(('R','R33','68k'),)),('2',(('R','R34','470k'),)),('3 4 5',(('C','C8','2u'),)),('4',(('C','C9','4u'),)),('5 6',(('R','R35','100k'),('C','C10','8u'))),('6',(('R','R36','100k'),('C','C11','20u'))))):
    x=22+8*k; s.wire((x,14),(x,15)); contact(s,'S1'+'abcdef'[k],x,17,1,at=at,**TC); y=19
    for kind,n,v in parts: s.part(kind,n,x,y+2,1,value=v); y+=4
    s.wire((x,y),(x,28))
# ---- how the detector rests, and the supplies
s.net(74,14,'K',3); s.wire((74,14),(75,14)); s.R('R14',77,14,'18k'); s.wire((79,14),(82,14));
s.part('POT','P3',84,14,1,value='100k',taper='linear',knob='DC Threshold',order=3,set=3); s.wire((84,12),(84,11)); s.R('R15',84,9,'1M',1); up(s,84,7,6,'B2'); s.wire((84,16),(84,17)); s.gnd(84,17); s.net(74,20,'Mid',3); s.wire((74,20),(76,20)); drop(s,'R','R11',76,20,'24k')
dcsupply(s,94,'VA','B240','240','33'); dcsupply(s,104,'VB','Rest','-7.2','10'); dcsupply(s,114,'VC','Tail','-3.1','1'); dcsupply(s,124,'VD','Bias','-14','1k'); dcsupply(s,134,'VE','B2','240','100'); dcsupply(s,144,'VF','B3','240','100')
s.dy=0
s.save('04 Fairchild 670.solder',OUT)
