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
