"""Draws the factory presets. Each amp's notes say which drawing its component values come from."""
import os
OUT=os.path.join(os.path.dirname(__file__),'..','presets')
PINS={'R':[(-2,0),(2,0)],'POT':[(-2,0),(0,2),(2,0)]}
from sheet import S

def cathode_rc(s,x,y,r,c,rn,cn):
    """cathode pin at (x,y): R down from y+3, bypass cap 4 to the right; joined bottom at y+8. Returns bottom y."""
    s.wire((x,y),(x,y+3)); s.R(rn,x,y+5,r,1); s.wire((x,y+2),(x+4,y+2),(x+4,y+3)); s.C(cn,x+4,y+5,c,1); s.wire((x+4,y+7),(x+4,y+8),(x,y+8)); s.wire((x,y+7),(x,y+8))
    return y+8

def input_and_v1a(s,v1='7025'):
    s.part('IN','J1',4,20,rs='1k'); s.wire((6,20),(10,20)); s.R('R1',8,24,'1M',1); s.wire((8,20),(8,22)); s.wire((8,26),(8,28)); s.gnd(8,28)
    s.R('R2',13,18,'68k'); s.R('R3',13,22,'68k'); s.wire((10,18),(10,22)); s.wire((10,18),(11,18)); s.wire((10,22),(11,22)); s.wire((15,18),(16,18),(16,22),(15,22)); s.wire((16,20),(19,20))
    s.part('TRIODE','V1A',22,20,model=v1); s.R('R4',22,12,'100k',1); s.wire((22,8),(22,10)); s.wire((22,14),(22,17))
    b=cathode_rc(s,22,23,'1.5k','25u','R5','C1'); s.wire((22,b),(22,b+1)); s.gnd(22,b+1)
def tone_volume(s):
    s.wire((22,16),(32,16),(32,18)); s.wire((32,16),(32,12),(36,12)); s.C('C2',38,12,'250p'); s.R('R6',32,20,'100k',1)
    s.wire((32,22),(36,22)); s.C('C3',38,22,'0.1u'); s.wire((32,22),(32,30),(36,30)); s.C('C4',38,30,'0.047u')
    s.part('POT','P1',44,16,3,True,value='250k',taper='audio',mid='15',knob='Treble',order=2,set=6)
    s.wire((40,12),(44,12),(44,14)); s.wire((44,18),(44,24)); s.wire((40,22),(44,22))
    s.part('POT','P2',44,26,3,True,value='250k',taper='audio',mid='15',knob='Bass',order=3,set=4)
    s.wire((46,26),(46,23),(44,23)); s.wire((44,28),(44,32)); s.wire((40,30),(44,30)); s.R('R7',44,34,'6.8k',1); s.wire((44,36),(44,38)); s.gnd(44,38)
    s.part('POT','P3',50,20,3,True,value='1M',taper='audio',mid='15',knob='Volume',order=1,set=4)
    s.wire((46,16),(50,16),(50,18)); s.wire((50,22),(50,25)); s.gnd(50,25); s.wire((52,20),(57,20))
def output_stage(s,dx,pi,v3,v4,nf,plateR='56k',spk={}):
    """phase inverter triode at (78+dx,20) onwards"""
    X=lambda x:x+dx
    s.part('TRIODE',pi,X(78),20,model='12AX7'); s.R('R12',X(78),12,'56k',1); s.wire((X(78),8),(X(78),10)); s.wire((X(78),14),(X(78),17))
    s.R('R11',X(72),25,'1M',1); s.wire((X(72),20),(X(72),23)); s.wire((X(72),27),(X(72),29),(X(78),29)); s.wire((X(78),23),(X(78),24)); s.R('R13',X(78),26,'1k',1); s.wire((X(78),28),(X(78),31)); s.R('R14',X(78),33,'56k',1); s.wire((X(78),35),(X(78),37)); s.gnd(X(78),37)
    s.wire((X(78),16),(X(82),16),(X(82),12),(X(84),12)); s.C('C7',X(86),12,'0.1u'); s.wire((X(88),12),(X(95),12))
    s.wire((X(78),24),(X(82),24),(X(82),32),(X(84),32)); s.C('C8',X(86),32,'0.1u'); s.wire((X(88),32),(X(95),32))
    s.R('R15',X(91),16,'220k',1); s.wire((X(91),12),(X(91),14)); s.R('R16',X(91),28,'220k',1); s.wire((X(91),30),(X(91),32)); s.wire((X(91),18),(X(91),26)); s.wire((X(88),22),(X(91),22)); s.net(X(88),22,'BIAS',3)
    s.part('PENTODE',v3,X(98),12,model='6V6GT'); s.part('PENTODE',v4,X(98),32,model='6V6GT')
    s.wire((X(98),15),(X(98),17)); s.gnd(X(98),17); s.wire((X(98),35),(X(98),37)); s.gnd(X(98),37)
    s.wire((X(98),9),(X(98),7),(X(106),7),(X(106),19),(X(110),19)); s.wire((X(98),29),(X(98),27),(X(106),27),(X(106),25),(X(110),25))
    s.wire((X(101),12),(X(103),12)); s.wire((X(101),32),(X(103),32)); s.wire((X(103),10),(X(103),32)); s.net(X(103),10,'A')
    s.part('OT','T2',X(112),22,zp='7k',zs='8',lp='8',ll='20m',rp='300',rs='0.6',cp='400p',watts='15',fsat='70')
    s.wire((X(108),22),(X(110),22)); s.net(X(108),22,'B+',3)
    s.wire((X(114),20),(X(118),20),(X(118),21),(X(122),21)); s.wire((X(114),24),(X(118),24),(X(118),23),(X(122),23)); s.wire((X(118),24),(X(118),26)); s.gnd(X(118),26)
    s.part('SPK','LS1',X(124),22); s.wire((X(118),20),(X(118),14),(X(122),14)); s.part('OUT','OUT1',X(124),14,fs='25')
    s.wire((X(120),21),(X(120),42),(nf+2,42)); s.R('R10',nf,42,'2.7k')
def tremolo(s,osc):
    s.part('TRIODE',osc,30,62,model='12AX7'); s.R('R20',30,54,'220k',1); s.net(30,50,'A'); s.wire((30,50),(30,52)); s.wire((30,56),(30,59))
    b=cathode_rc(s,30,65,'3.3k','25u','R21','C15'); s.wire((30,b),(30,b+1)); s.gnd(30,b+1)
    s.wire((30,58),(26,58)); s.C('C10',24,58,'0.02u'); s.wire((22,58),(16,58)); s.C('C11',14,58,'0.01u'); s.wire((12,58),(3,58),(3,60))
    s.part('SW','S1',3,62,1,knob='Vibrato',order=6,set='closed',on='open'); s.wire((3,64),(3,66)); s.gnd(3,66)
    s.wire((10,58),(10,78),(12,78)); s.wire((10,66),(12,66)); s.C('C12',14,66,'0.01u'); s.wire((16,66),(24,66),(24,62),(27,62)); s.wire((24,66),(24,68)); s.R('R22',24,70,'1M',1); s.wire((24,72),(24,74)); s.gnd(24,74)
    s.R('R23',14,78,'1M'); s.wire((16,78),(38,78),(38,67),(34,67))
    s.part('POT','P4',18,52,3,True,value='3M',taper='reverse audio',mid='15',knob='Speed',order=4,set=5); s.wire((18,54),(18,58)); s.wire((20,52),(20,56),(18,56))
    s.R('R24',18,46,'100k',1); s.wire((18,48),(18,50)); s.wire((18,44),(22,44),(22,46)); s.gnd(22,46)
    s.wire((30,58),(36,58)); s.R('R25',38,58,'1M'); s.wire((40,58),(45,58)); s.C('C13',42,62,'0.02u',1); s.wire((42,58),(42,60)); s.wire((42,64),(42,66)); s.gnd(42,66); s.C('C14',47,58,'0.1u'); s.wire((49,58),(52,58))
    s.part('POT','P5',54,58,value='250k',taper='linear',knob='Intensity',order=5,set=5); s.wire((56,58),(58,58),(58,72)); s.wire((54,60),(54,62)); s.net(54,62,'BIAS',2)
def supply(s,rect,rbias,last):
    s.R('R26',58,74,rbias,1); s.wire((58,76),(58,78)); s.gnd(58,78); s.wire((58,70),(66,70)); s.wire((62,70),(62,72)); s.C('C16',62,74,'25u',1); s.wire((62,76),(62,78)); s.gnd(62,78)
    s.part('D','D1',68,70,model='1N4007'); s.wire((70,70),(72,70)); s.R('R27',74,70,'100k'); s.wire((76,70),(78,70)); s.net(78,70,'HT',1)
    s.part('PT','T1',84,62,value='340',rs='160' if last=='B' else '110',freq='60'); s.wire((86,59),(88,59),(88,52)); s.net(88,52,'HT'); s.wire((88,54),(95,54),(95,57)); s.wire((86,65),(90,65),(90,55),(97,55),(97,57)); s.wire((86,62),(88,62)); s.gnd(88,62)
    s.part('RECT','V5' if last=='B' else 'V7',96,60,model=rect); s.wire((96,63),(96,66),(105,66))
    for i,(x,n) in enumerate([(102,'B+'),(112,'A'),(122,None),(132,last)]):
        s.C(f'C{20+i}',x,70,'20u',1); s.wire((x,66),(x,68)); s.wire((x,72),(x,74)); s.gnd(x,74)
        if n: s.wire((x,64),(x,66)); s.net(x,64,n)
    s.R('R30',107,66,'1k'); s.wire((109,66),(115,66)); s.R('R31',117,66,'18k'); s.wire((119,66),(125,66)); s.R('R32',127,66,'18k'); s.wire((129,66),(132,66))

# ---------------------------------------------------------------- blocks shared by the bigger amps
def follower(s,X,a,b,rp,rk,rf,rail,rn):
    """gain stage at (X,20) direct-coupled to a cathode follower at (X+10,16); output node at (X+10,22)"""
    s.part('TRIODE',a,X,20,model='12AX7'); s.R(rn[0],X,12,rp,1); s.wire((X,8),(X,10)); s.wire((X,14),(X,17)); s.wire((X,23),(X,26)); s.R(rn[1],X,28,rk,1); s.wire((X,30),(X,32)); s.gnd(X,32)
    s.wire((X,16),(X+7,16)); s.part('TRIODE',b,X+10,16,model='12AX7'); s.wire((X,8),(X+10,8),(X+10,13)); s.net(X+5,8,rail); s.wire((X+10,19),(X+10,24)); s.R(rn[2],X+10,26,rf,1); s.wire((X+10,28),(X+10,30)); s.gnd(X+10,30)
def tmb(s,X,v,n,knobs,out):
    """treble/bass/middle stack fed from (X-7,22), slope resistor at X. v: treble cap, slope R, bass cap, mid cap, pots"""
    ct,rs,cb,cm,pt,pb,pm=v; o=knobs
    s.wire((X-7,22),(X-3,22),(X-3,16),(X,16),(X,18)); s.wire((X,16),(X,12),(X+4,12)); s.C(n[0],X+6,12,ct); s.R(n[1],X,20,rs,1); s.wire((X,22),(X+4,22)); s.C(n[2],X+6,22,cb); s.wire((X,22),(X,34),(X+4,34)); s.C(n[3],X+6,34,cm)
    s.part('POT',n[4],X+12,16,3,True,value=pt,taper='linear',knob='Treble',order=o[0],set=6); s.wire((X+8,12),(X+12,12),(X+12,14)); s.wire((X+12,18),(X+12,24)); s.wire((X+8,22),(X+12,22))
    s.part('POT',n[5],X+12,26,3,True,value=pb,taper='audio',mid='15',knob='Bass',order=o[1],set=5); s.wire((X+14,26),(X+14,23),(X+12,23)); s.wire((X+12,28),(X+12,32))
    s.part('POT',n[6],X+12,34,1,value=pm,taper='linear',knob='Middle',order=o[2],set=6); s.wire((X+8,34),(X+10,34)); s.wire((X+12,36),(X+12,38)); s.gnd(X+12,38)
    s.wire((X+14,16),(X+out,16))
def ltp(s,src,rail,t,cin,r1,r2,rk,n,leaks=('1M','1M'),model='12AX7'):
    """long-tailed pair: grids at (17,60) and (46,60), tail node at (31,71), outputs at y=44 (first tube) and y=56 (second)"""
    s.net(8,60,src,3); s.wire((8,60),(10,60)); s.C(n[0],12,60,cin); s.wire((14,60),(19,60)); s.part('TRIODE',t[0],22,60,model=model); s.part('TRIODE',t[1],40,60,0,True,model=model)
    s.R(n[1],22,52,r1,1); s.R(n[2],40,52,r2,1); s.wire((22,50),(22,48),(40,48),(40,50)); s.net(27,48,rail); s.wire((22,54),(22,57)); s.wire((40,54),(40,57)); s.wire((22,63),(22,65),(40,65),(40,63))
    s.R(n[3],31,68,rk,1); s.wire((31,65),(31,66)); s.wire((31,70),(31,71)); s.wire((31,71),(31,73)); s.wire((17,60),(17,64)); s.R(n[4],17,66,leaks[0],1); s.wire((17,68),(17,71),(46,71),(46,68)); s.R(n[5],46,66,leaks[1],1); s.wire((43,60),(52,60),(52,68)); s.wire((46,60),(46,64))
    s.wire((22,56),(33,56),(33,44),(56,44)); s.wire((40,56),(56,56))
def grids(s,c,cn,rn,bias):
    s.C(cn[0],58,44,c); s.wire((60,44),(76,44)); s.C(cn[1],58,56,c); s.wire((60,56),(76,56)); s.wire((67,44),(67,45)); s.R(rn[0],67,47,'220k',1); s.wire((67,49),(67,51)); s.R(rn[1],67,53,'220k',1); s.wire((67,55),(67,56)); s.wire((67,50),(71,50))
    if bias=='gnd': s.gnd(71,50)
    else: s.net(71,50,bias,1)
def quad(s,tubes,model,stop,screen,ot,spk,fs,cathode='gnd',shared=None,sn='R4'):
    """four output tubes into a push-pull transformer; upper pair drives P2, so its phase matches S1"""
    if shared:
        for y,yy,r in ((44,(34,46),shared[0]),(56,(58,70),shared[1])): s.wire((76,y),(77,y)); s.R(r,79,y,stop); s.wire((81,y),(83,y)); s.wire((83,yy[0]),(83,yy[1])); s.wire((83,yy[0]),(87,yy[0])); s.wire((83,yy[1]),(87,yy[1])); s.wire((83,min(y,yy[0])),(83,max(y,yy[0])))
    else: s.wire((76,34),(76,46)); s.wire((76,56),(76,70))
    for (v,rg,rs),y in zip(tubes,(34,46,58,70)):
        if not shared: s.wire((76,y),(79,y)); s.R(rg,81,y,stop); s.wire((83,y),(87,y))
        s.part('PENTODE',v,90,y,model=model); s.wire((90,y+3),(90,y+4)); s.gnd(90,y+4) if cathode=='gnd' else s.net(90,y+4,cathode,2)
        s.wire((90,y-3),(90,y-4),(106,y-4)); s.wire((93,y),(95,y)); s.R(rs,97,y,screen); s.wire((99,y),(102,y))
    s.wire((102,27),(102,70)); s.net(102,27,'HT2'); s.part('OT','T2',112,48,2,True,**ot)
    s.wire((106,30),(106,45),(110,45)); s.wire((106,66),(106,51),(110,51)); s.wire((108,48),(110,48)); s.net(108,48,'HT1',3)
    s.part('SPK','LS1',126,48,2,True,**spk); s.wire((114,50),(120,50),(120,49),(124,49)); s.wire((114,46),(118,46),(118,47),(124,47)); s.wire((118,46),(118,42),(121,42),(121,43)); s.gnd(121,43); s.wire((120,50),(120,58),(124,58)); s.part('OUT','OUT1',126,58,fs=fs)
def tube_psu(s,volts,rs,rect,rn,caps,choke):
    """PT + rectifier tube, reservoir caps on HT1, choke, first cap on HT2. Returns x of the HT2 cap; rail at y=66."""
    s.part('PT','T1',8,62,value=volts,rs=rs,freq='60'); s.wire((10,59),(12,59),(12,54),(19,54),(19,57)); s.wire((10,65),(14,65),(14,55),(21,55),(21,57)); s.wire((10,62),(12,62)); s.gnd(12,62); s.part('RECT',rn,20,60,model=rect); s.wire((20,63),(20,66),(27,66))
    x=27
    for i,(n,c) in enumerate(caps[:-1]):
        s.wire((x,66),(x,68)); s.C(n,x,70,c,1); s.wire((x,72),(x,74)); s.gnd(x,74)
        if i==0: s.wire((x,64),(x,66)); s.net(x,64,'HT1')
        s.wire((x,66),(x+7,66)); x+=7
    s.part('L',choke[0],x+2,66,value=choke[1],r=choke[2]); s.wire((x+4,66),(x+8,66)); x+=8; n,c=caps[-1]; s.wire((x,66),(x,68)); s.C(n,x,70,c,1); s.wire((x,72),(x,74)); s.gnd(x,74); s.wire((x,64),(x,66)); s.net(x,64,'HT2'); return x
def dropper(s,x,rn,r,cn,c,net):
    """series resistor from the rail at (x,66) to a new filtered node 10 to the right"""
    s.wire((x,66),(x+3,66)); s.R(rn,x+5,66,r); s.wire((x+7,66),(x+10,66)); x+=10; s.wire((x,66),(x,68)); s.C(cn,x,70,c,1); s.wire((x,72),(x,74)); s.gnd(x,74); s.wire((x,64),(x,66)); s.net(x,64,net); return x
def marshall_psu(s,drop,rp):
    """full-wave bridge, choke, dropper to X, then W; bias supply on BIAS"""
    s.part('VAC','V20',10,104,value='345',rs='14',freq='60'); s.wire((10,102),(10,100),(20,100)); s.wire((10,106),(14,106),(14,102),(28,102)); s.wire((20,99),(20,105)); s.wire((28,99),(28,105))
    for n,x,y in (('D2',20,97),('D3',28,97),('D4',20,107),('D5',28,107)): s.part('D',n,x,y,3,model='1N4007')
    s.wire((20,95),(20,94),(28,94),(28,95)); s.wire((20,109),(20,111),(28,111),(28,109)); s.wire((24,111),(24,112)); s.gnd(24,112)
    s.wire((28,94),(50,94)); s.part('L','T3',52,94,value='4',r='100'); s.wire((54,94),(71,94)); s.R('R29',73,94,drop); s.wire((75,94),(85,94)); s.R('R8',87,94,'10k'); s.wire((89,94),(94,94))
    for n,x,l in (('C23A',38,'HT1'),('C23B',45,None),('C22A',60,'HT2'),('C22B',67,None),('C21A',81,'X'),('C21B',94,'W')):
        s.wire((x,94),(x,98)); s.C(n,x,100,'50u',1); s.wire((x,102),(x,104)); s.gnd(x,104)
        if l: s.wire((x,91),(x,94)); s.net(x,91,l)
    s.part('VAC','V21',136,98,value='99',rs='50',freq='60'); s.wire((136,96),(136,94),(132,94)); s.wire((136,100),(136,102)); s.gnd(136,102); s.R('R30',130,94,'27k'); s.wire((128,94),(126,94)); s.part('D','D1',124,94,model='1N4007'); s.wire((122,94),(116,94)); s.C('C20',119,100,'10u',1); s.wire((119,94),(119,98)); s.wire((119,102),(119,104)); s.gnd(119,104)
    s.R('R27',114,94,'15k'); s.wire((112,94),(108,94),(103,94),(103,96)); s.wire((108,91),(108,94),(108,98)); s.net(108,91,'BIAS'); s.C('C19',108,100,'10u',1); s.wire((108,102),(108,104)); s.gnd(108,104); s.R('R26',103,98,rp,1); s.wire((103,100),(103,103)); s.part('POT','RV1',103,105,3,True,value='22k',taper='linear',set=5); s.wire((105,105),(105,108),(103,108)); s.wire((103,107),(103,110)); s.gnd(103,110)
def two_channels(s,v,rp,ck,names,vol,coupling,rail):
    """two triodes sharing a cathode network, one per channel; S1 feeds the guitar to both. Volume pot tops at (36,16) and (36,44)."""
    s.part('IN','J1',4,20,rs='1k'); s.wire((6,20),(10,20)); s.net(7,17,'GTR'); s.wire((7,17),(7,20)); s.R(names['leak'][0],8,24,'1M',1); s.wire((8,20),(8,22)); s.wire((8,26),(8,28)); s.gnd(8,28)
    s.net(1,48,'GTR',3); s.wire((1,48),(2,48)); s.part('SW','S1',4,48,knob='Link channels',order=20,set='open'); s.wire((6,48),(10,48)); s.R(names['leak'][1],8,52,'1M',1); s.wire((8,48),(8,50)); s.wire((8,54),(8,56)); s.gnd(8,56)
    for y,t,stops,rn,cn in ((20,v[1],names['s1'],names['rp'][0],names['c'][0]),(48,v[2],names['s2'],names['rp'][1],names['c'][1])):
        s.R(stops[0],13,y-2,'68k'); s.R(stops[1],13,y+2,'68k'); s.wire((10,y-2),(10,y+2)); s.wire((10,y-2),(11,y-2)); s.wire((10,y+2),(11,y+2)); s.wire((15,y-2),(16,y-2),(16,y+2),(15,y+2)); s.wire((16,y),(19,y))
        s.part('TRIODE',t,22,y,model=v[0]); s.R(rn,22,y-8,rp,1); s.wire((22,y-12),(22,y-10)); s.net(22,y-12,rail); s.wire((22,y-6),(22,y-3)); s.wire((22,y-4),(26,y-4)); s.C(cn,28,y-4,coupling[0 if y==20 else 1]); s.wire((30,y-4),(36,y-4),(36,y-2))
    b=cathode_rc(s,22,23,ck[0],ck[1],ck[2],ck[3]); s.wire((22,b),(22,b+1)); s.gnd(22,b+1); s.wire((22,25),(19,25)); s.net(19,25,'KV1',3); s.wire((22,51),(22,53)); s.net(22,53,'KV1',2)
    for y,(n,knob,o,st) in ((20,vol[0]),(48,vol[1])): s.part('POT',n,36,y,3,True,value=vol[2],taper='audio',mid='15',knob=knob,order=o,set=st); s.wire((36,y+2),(36,y+5)); s.gnd(36,y+5)

# ---------------------------------------------------------------- Princeton AA964
s=S('Fender Princeton AA964','1964-67 blackface Princeton: 7025 preamp, split-load phase inverter, two 6V6GT, GZ34 rectifier, bias-shift tremolo.\n\nEvery component value is from Fender\'s AA964 schematic. The factory test voltages (B+ 420 V, screens 415 V, preamp supply 290 V, preamp plates 190 V, phase inverter plate 220 V, bias -34 V) are what the live readings should land near; Fender allows +/-20%.\n\nNot on Fender\'s drawing, so estimated: transformer internals (T1, T2). The speaker is a Jensen C10R from its published data.')
input_and_v1a(s); tone_volume(s)
s.part('TRIODE','V1B',60,20,model='7025'); s.R('R8',60,12,'100k',1); s.wire((60,8),(60,10)); s.wire((60,14),(60,17)); b=cathode_rc(s,60,23,'1.5k','25u','R9','C5')
s.wire((60,b),(60,33)); s.R('R17',60,35,'47',1); s.wire((60,37),(60,39)); s.gnd(60,39); s.wire((60,32),(68,32),(68,42),(74,42))
s.wire((60,16),(67,16)); s.C('C6',69,16,'0.022u'); s.wire((71,16),(72,16),(72,20),(75,20))
s.wire((22,8),(78,8)); s.net(50,8,'B')
output_stage(s,0,'V2B','V3','V4',76); tremolo(s,'V2A'); supply(s,'GZ34','27k','B')
s.save('01 Fender Princeton AA964.solder',OUT)

# ---------------------------------------------------------------- Princeton Reverb AA1164
s=S('Fender Princeton Reverb AA1164','1964-67 blackface Princeton Reverb: a third gain stage plus tube-driven spring reverb, 5U4GB rectifier.\n\nEvery component value is from Fender\'s AA1164 schematic. Factory test voltages: B+ 420 V, screens 400 V, preamp supply 240 V, preamp plates 160 V, phase inverter plate 200 V, bias -34 V; Fender allows +/-20%.\n\nNot on Fender\'s drawing, so estimated: transformer internals (T1, T2, T3) and the reverb tank.')
input_and_v1a(s); tone_volume(s)
s.part('TRIODE','V1B',60,20,model='7025'); s.R('R8',60,12,'100k',1); s.wire((60,8),(60,10)); s.wire((60,14),(60,17)); b=cathode_rc(s,60,23,'1.5k','25u','R9','C5'); s.wire((60,b),(60,b+1)); s.gnd(60,b+1)
s.wire((60,16),(65,16)); s.C('C6',67,16,'0.02u'); s.wire((69,16),(76,16)); s.R('R18',78,16,'3.3M'); s.wire((74,16),(74,13),(76,13)); s.C('C9',78,13,'10p'); s.wire((80,13),(82,13),(82,20)); s.wire((80,16),(82,16)); s.wire((82,20),(85,20))
s.part('TRIODE','V3B',88,20,model='12AX7'); s.R('R19',88,12,'100k',1); s.wire((88,8),(88,10)); s.wire((88,14),(88,17)); b=cathode_rc(s,88,23,'1.5k','25u','R33','C17'); s.wire((88,b),(88,33)); s.R('R17',88,35,'47',1); s.wire((88,37),(88,39)); s.gnd(88,39); s.wire((88,32),(96,32),(96,42),(102,42))
s.wire((88,16),(95,16)); s.C('C18',97,16,'0.02u'); s.wire((99,16),(100,16),(100,20),(103,20))
s.wire((22,8),(106,8)); s.net(50,8,'D')
output_stage(s,28,'V4B','V6','V5',104); tremolo(s,'V4A'); supply(s,'5U4GB','22k','D')
# reverb, along the bottom
Y=94
s.wire((72,16),(72,24)); s.net(72,24,'DRY',2)
s.net(8,Y,'DRY',3); s.wire((8,Y),(10,Y)); s.C('C30',12,Y,'500p'); s.wire((14,Y),(23,Y)); s.R('R40',18,Y+4,'1M',1); s.wire((18,Y),(18,Y+2)); s.wire((18,Y+6),(18,Y+8)); s.gnd(18,Y+8)
s.part('TRIODE','V2',26,Y,model='12AT7',par='2'); b=cathode_rc(s,26,Y+3,'2.2k','25u','R41','C31'); s.wire((26,b),(26,b+1)); s.gnd(26,b+1)
s.part('XFMR','T3',36,Y-6,zp='22.8k',zs='8',lp='20',ll='100m',rp='1.2k',rs='0.8',cp='100p',watts='3.5',fsat='120')
s.wire((26,Y-3),(26,Y-4),(34,Y-4)); s.wire((34,Y-8),(31,Y-8),(31,Y-10)); s.net(31,Y-10,'A'); s.wire((38,Y-8),(42,Y-8),(42,Y-7),(47,Y-7)); s.wire((38,Y-4),(42,Y-4),(42,Y-5),(47,Y-5)); s.wire((42,Y-4),(42,Y-2)); s.gnd(42,Y-2)
s.part('SPRING','RV1',50,Y-6,zin='8',zout='2250',decay='2.2',gain='0.15'); s.wire((53,Y-5),(55,Y-5),(55,Y-2)); s.gnd(55,Y-2); s.wire((53,Y-7),(58,Y-7),(58,Y),(65,Y)); s.R('R42',61,Y+4,'220k',1); s.wire((61,Y),(61,Y+2)); s.wire((61,Y+6),(61,Y+8)); s.gnd(61,Y+8)
s.part('TRIODE','V3A',68,Y,model='12AX7'); s.R('R43',68,Y-8,'100k',1); s.net(68,Y-12,'D'); s.wire((68,Y-12),(68,Y-10)); s.wire((68,Y-6),(68,Y-3)); b=cathode_rc(s,68,Y+3,'1.5k','25u','R44','C32'); s.wire((68,b),(68,b+1)); s.gnd(68,b+1)
s.wire((68,Y-4),(74,Y-4)); s.C('C33',76,Y-4,'0.003u'); s.wire((78,Y-4),(82,Y-4),(82,Y-2)); s.part('POT','P6',82,Y,3,True,value='100k',taper='linear',knob='Reverb',order=3.5,set=3); s.wire((82,Y+2),(82,Y+4)); s.gnd(82,Y+4)
s.wire((84,Y),(88,Y)); s.R('R45',90,Y,'470k'); s.wire((92,Y),(95,Y)); s.net(95,Y,'WET',1); s.net(82,24,'WET',2); s.wire((82,20),(82,24))
s.save('02 Fender Princeton Reverb AA1164.solder',OUT)

# ---------------------------------------------------------------- Tweed Champ 5F1
s=S('Fender Champ 5F1','1956-64 tweed Champ: one 12AX7, one 6V6GT in single-ended class A, 5Y3GT rectifier, one knob.\n\nComponent values are from Fender\'s 5F1 schematic. Not on the drawing, so estimated: the HT voltage and transformer internals (T1, T2) and the 8-inch speaker (LS1).')
s.part('IN','J1',4,20,rs='1k'); s.wire((6,20),(10,20)); s.R('R1',8,24,'1M',1); s.wire((8,20),(8,22)); s.wire((8,26),(8,28)); s.gnd(8,28)
s.R('R2',13,18,'68k'); s.R('R3',13,22,'68k'); s.wire((10,18),(10,22)); s.wire((10,18),(11,18)); s.wire((10,22),(11,22)); s.wire((15,18),(16,18),(16,22),(15,22)); s.wire((16,20),(19,20))
s.part('TRIODE','V1A',22,20,model='12AX7'); s.R('R4',22,12,'100k',1); s.wire((22,8),(22,10)); s.wire((22,14),(22,17)); s.wire((22,23),(22,26)); s.R('R5',22,28,'1.5k',1); s.wire((22,30),(22,32)); s.gnd(22,32)
s.wire((22,16),(27,16)); s.C('C1',29,16,'0.02u'); s.wire((31,16),(35,16),(35,18)); s.part('POT','P1',35,20,3,True,value='1M',taper='audio',mid='15',knob='Volume',order=1,set=6); s.wire((35,22),(35,25)); s.gnd(35,25); s.wire((37,20),(43,20))
s.part('TRIODE','V1B',46,20,model='12AX7'); s.R('R6',46,12,'100k',1); s.wire((46,8),(46,10)); s.wire((46,14),(46,17)); s.wire((46,23),(46,26)); s.R('R7',46,28,'1.5k',1); s.wire((46,30),(46,32)); s.gnd(46,32)
s.wire((46,16),(51,16)); s.C('C2',53,16,'0.02u'); s.wire((55,16),(59,16),(59,20),(63,20)); s.R('R9',59,24,'220k',1); s.wire((59,20),(59,22)); s.wire((59,26),(59,28)); s.gnd(59,28)
s.part('PENTODE','V2',66,20,model='6V6GT'); b=cathode_rc(s,66,23,'470','25u','R10','C3'); s.wire((66,b),(66,b+1)); s.gnd(66,b+1)
s.wire((69,20),(72,20)); s.net(72,20,'C',1); s.wire((66,17),(66,14),(76,14)); s.part('XFMR','T2',78,16,zp='5k',zs='4',lp='8',ll='20m',rp='300',rs='0.4',cp='300p',watts='5',fsat='90')
s.wire((76,18),(74,18),(74,20)); s.net(74,20,'B+',2); s.wire((80,14),(84,14),(84,15),(88,15)); s.wire((80,18),(84,18),(84,17),(88,17)); s.wire((84,18),(84,20)); s.gnd(84,20)
s.part('SPK','LS1',90,16,re='3.3',le='0.25m',fs='115',qms='6',qes='1.5'); s.wire((84,14),(84,9),(88,9)); s.part('OUT','OUT1',90,9,fs='9'); s.wire((86,15),(86,38),(68,38)); s.R('R8',66,38,'22k'); s.wire((64,38),(51,38),(51,25),(46,25))
s.wire((22,8),(46,8)); s.net(34,8,'D')
s.part('PT','T1',8,52,value='325',rs='180',freq='60'); s.wire((10,49),(18,49),(18,46),(23,46),(23,48)) if False else None
s.wire((10,49),(12,49),(12,44),(21,44),(21,47)); s.wire((10,55),(14,55),(14,45),(23,45),(23,47)); s.wire((10,52),(12,52)); s.gnd(12,52)
s.part('RECT','V3',22,50,model='5Y3GT'); s.wire((22,53),(22,56),(31,56))
for i,(x,n,c) in enumerate([(28,'B+','16u'),(38,'C','8u'),(48,'D','8u')]):
    s.C(f'C{4+i}',x,60,c,1); s.wire((x,56),(x,58)); s.wire((x,62),(x,64)); s.gnd(x,64); s.wire((x,54),(x,56)); s.net(x,54,n)
s.R('R11',33,56,'10k'); s.wire((35,56),(41,56)); s.R('R12',43,56,'22k'); s.wire((45,56),(48,56))
s.save('03 Fender Champ 5F1.solder',OUT)

# ---------------------------------------------------------------- Marshall JCM800 2203
s=S('Marshall JCM800 2203','The 100 W master volume head: three cascaded gain stages with a cold-biased second stage, a cathode follower driving the tone stack, long-tailed-pair phase inverter and four EL34s.\n\nComponent values are from Marshall\'s own 2203 drawings (preamp issue 4 and output stage issue 6, 1988). This is the High input.\n\nNot on the drawings, so estimated: transformer, choke and speaker internals, winding voltages (V20, V21), and the bias trimmer setting (RV1). The feedback comes off the 4 ohm tap, so the 16 ohm 4x12 is drawn at its 4 ohm equivalent, which loads the tubes identically.',2)
s.part('IN','J1',4,20,rs='1k'); s.wire((6,20),(11,20)); s.R('R2',9,24,'1M',1); s.wire((9,20),(9,22)); s.wire((9,26),(9,28)); s.gnd(9,28); s.R('R3',13,20,'68k'); s.wire((15,20),(19,20))
s.part('TRIODE','V1A',22,20,model='12AX7'); s.R('R4',22,12,'100k',1); s.wire((22,8),(22,10)); s.wire((22,14),(22,17)); b=cathode_rc(s,22,23,'2.7k','0.68u','R1','C1'); s.wire((22,b),(22,b+1)); s.gnd(22,b+1)
s.wire((22,16),(29,16)); s.wire((28,16),(28,18)); s.C('C2',28,20,'100p',1); s.wire((28,22),(28,25),(26,25)); s.C('C3',31,16,'0.022u'); s.wire((33,16),(37,16),(37,18))
s.R('R5',37,20,'470k',1); s.wire((37,17),(42,17),(42,18)); s.C('C4',42,20,'470p',1); s.wire((42,22),(42,24)); s.wire((42,23),(37,23)); s.wire((37,22),(37,24))
s.part('POT','VR1',37,26,3,True,value='1M',taper='audio',mid='15',knob='Preamp',order=6,set=7); s.wire((37,28),(37,31)); s.gnd(37,31); s.C('C5',42,26,'1n',1); s.wire((39,26),(40,26),(40,29),(42,29),(42,28)); s.wire((42,29),(47,29),(47,20),(49,20))
s.part('TRIODE','V1B',52,20,model='12AX7'); s.R('R7',52,12,'100k',1); s.wire((52,8),(52,10)); s.wire((52,14),(52,17)); s.wire((52,23),(52,26)); s.R('R6',52,28,'10k',1); s.wire((52,30),(52,32)); s.gnd(52,32); s.wire((22,8),(52,8)); s.net(37,8,'W')
s.wire((52,16),(56,16)); s.C('C7',58,16,'0.022u'); s.wire((60,16),(64,16),(64,18)); s.R('R10',64,20,'470k',1); s.wire((64,17),(69,17),(69,18)); s.C('C8',69,20,'470p',1); s.wire((69,22),(69,23),(64,23)); s.wire((64,22),(64,26)); s.R('R11',64,28,'470k',1); s.wire((64,30),(64,32)); s.gnd(64,32); s.wire((64,25),(73,25),(73,20),(75,20))
follower(s,78,'V2A','V2B','100k','820','100k','X',('R12','R9','R13'))
tmb(s,95,('470p','33k','0.022u','0.022u','220k','1M','22k'),('C10','R15','C11','C12','VR3','VR5','VR4'),(4,2,3),22); s.wire((117,16),(117,18)); s.part('POT','VR2',117,20,3,True,value='1M',taper='audio',mid='15',knob='Master',order=5,set=4); s.wire((117,22),(117,25)); s.gnd(117,25); s.wire((119,20),(122,20)); s.net(122,20,'Y',1)
# phase inverter
s.dy=16
ltp(s,'Y','X',('V3A','V3B'),'0.022u','82k','100k','470',('C9','R18','R21','R16','R17','R19'))
s.R('R20',31,75,'10k',1); s.wire((31,77),(31,80)); s.R('R23',31,82,'4.7k',1); s.wire((31,84),(31,86)); s.gnd(31,86); s.C('C15',52,70,'0.1u',1); s.wire((52,72),(52,78)); s.wire((31,78),(56,78)); s.R('R22',58,78,'100k')
s.wire((31,78),(24,78)); s.C('C17',22,78,'0.1u'); s.wire((20,78),(14,78),(14,80)); s.part('POT','VR6',14,82,3,True,value='22k',taper='linear',knob='Presence',order=1,set=4); s.wire((16,82),(16,85),(14,85)); s.wire((14,84),(14,87)); s.gnd(14,87)
grids(s,'0.022u',('C14','C16'),('R24','R25'),'BIAS'); s.wire((62,44),(62,48)); s.C('C18',62,50,'47p',1); s.wire((62,52),(62,56))
quad(s,(('V4','R31','R35'),('V5','R33','R37'),('V6','R32','R36'),('V7','R34','R38')),'EL34','5.6k','1k',dict(zp='1.7k',zs='4',lp='8.8',ll='5m',rp='32',rs='0.08',cp='1n',watts='100',fsat='55'),dict(re='3.23',le='0.3m',fs='110',qms='6',qes='1.1'),'32')
s.wire((120,58),(120,78),(60,78))
marshall_psu(s,'10k','47k')
s.save('04 Marshall JCM800 2203.solder',OUT)

# ---------------------------------------------------------------- Vox AC30 Top Boost
s=S('Vox AC30 Top Boost','Four cathode-biased EL84s with no negative feedback, and the Top Boost treble/bass circuit in the Brilliant channel. Link channels sends the guitar into both channels, like jumpering the inputs.\n\nComponent values are from the Vox Sound AC30 Top Boost circuit diagram of February 1971. It gives 10 V across the shared cathode resistor at idle and 12.5 V at 30 W.\n\nThe Vib-Trem channel is left out. Not on the drawing, so estimated: transformer internals (T1, T2) and most of the speaker data beyond its published resistance and resonance.',3)
two_channels(s,('12AX7','V1A','V1B'),'220k',('1.5k','25u','R4','C1'),dict(leak=('R3','R14'),s1=('R1','R2'),s2=('R12','R13'),rp=('R5','R6'),c=('C3','C2')),(('VR2','Brilliant',2,5),('VR1','Normal',1,3),'470k'),('500p','0.047u'),'D')
s.wire((38,20),(45,20)); s.wire((41,20),(41,21)); s.C('C13',41,23,'100p',1); s.wire((41,25),(41,26)); s.gnd(41,26); s.wire((38,48),(42,48)); s.R('R7',44,48,'220k'); s.wire((46,48),(49,48)); s.net(49,48,'MIX',1)
s.part('TRIODE','V11A',48,20,model='12AX7'); s.R('R74',48,12,'100k',1); s.wire((48,8),(48,10)); s.wire((48,14),(48,17)); b=cathode_rc(s,48,23,'1.5k','25u','R76','C42'); s.wire((48,b),(48,b+1)); s.gnd(48,b+1)
s.wire((48,16),(56,16)); s.part('TRIODE','V11B',59,16,model='12AX7'); s.wire((48,8),(59,8),(59,13)); s.net(53,8,'TB'); s.wire((59,19),(59,24)); s.R('R77',59,26,'56k',1); s.wire((59,28),(59,30)); s.gnd(59,30)
s.wire((59,22),(63,22),(63,16),(66,16),(66,18)); s.wire((66,16),(66,12),(70,12)); s.C('C43',72,12,'47p'); s.R('R78',66,20,'100k',1); s.wire((74,12),(78,12),(78,14)); s.part('POT','VR6',78,16,3,True,value='1M',taper='audio',mid='15',knob='Treble',order=3,set=6)
s.wire((66,22),(70,22)); s.C('C44',72,22,'0.022u'); s.wire((74,22),(78,22)); s.wire((78,18),(78,25)); s.part('POT','VR7',78,27,3,True,value='1M',taper='audio',mid='15',knob='Bass',order=4,set=5); s.wire((78,29),(78,30)); s.gnd(78,30)
s.wire((66,22),(66,35),(70,35)); s.C('C45',72,35,'0.022u'); s.wire((74,35),(82,35),(82,27),(80,27)); s.wire((78,35),(78,37)); s.R('R79',78,39,'10k',1); s.wire((78,41),(78,43)); s.gnd(78,43)
s.wire((80,16),(84,16)); s.R('R9',86,16,'220k'); s.wire((88,16),(91,16)); s.net(91,16,'MIX',1)
s.dy=22
ltp(s,'MIX','P',('V2A','V2B'),'0.047u','100k','100k','1.2k',('C5','R18','R19','R16','R8','R17')); s.R('R15',31,75,'47k',1); s.wire((31,77),(31,79)); s.gnd(31,79); s.C('C7',52,70,'0.047u',1); s.wire((52,72),(52,74)); s.gnd(52,74)
grids(s,'0.15u',('C6','C9'),('R21','R20'),'gnd'); s.wire((62,44),(62,45)); s.part('POT','VR4',62,47,3,True,value='250k',taper='audio',mid='15',knob='Cut',order=5,set=4); s.wire((64,47),(64,49),(62,49)); s.wire((62,49),(62,50)); s.C('C10',62,52,'0.0047u',1); s.wire((62,54),(62,56))
quad(s,(('V3','R22','R25'),('V5','R27','R29'),('V4','R23','R26'),('V6','R28','R30')),'EL84','1.5k','100',dict(zp='4k',zs='16',lp='12',ll='12m',rp='120',rs='0.6',cp='600p',watts='30',fsat='60'),dict(re='12.8',le='1.1m',fs='75',qms='8',qes='0.9'),'34',cathode='K')
s.dy=50
x=tube_psu(s,'280','35','GZ34','V10',(('C39','32u'),('C40','32u')),('CH1','15','250'))
x1=dropper(s,x,'R11','22k','C8','8u','P')
for r,rv,c,cv,n in (('R75','10k','C46','32u','TB'),('R10','22k','C4','8u','D')):
    x1+=8; s.net(x1,66,'HT2',3); x1=dropper(s,x1,r,rv,c,cv,n)
x1+=10; s.net(x1,64,'K'); s.wire((x1,64),(x1,68)); s.R('R24',x1,70,'47',1); s.wire((x1,72),(x1,74)); s.gnd(x1,74); s.wire((x1,66),(x1+5,66),(x1+5,68)); s.C('C11',x1+5,70,'250u',1); s.wire((x1+5,72),(x1+5,73),(x1,73))
s.save('05 Vox AC30 Top Boost.solder',OUT)

# ---------------------------------------------------------------- Fender Twin 5F8-A
s=S('Fender Twin 5F8-A','The 1958-60 "high-powered" tweed Twin: 12AY7 input, cathode-follower tone stack with a middle control, long-tailed-pair phase inverter, four 5881s, GZ34. Link channels sends the guitar into both channels, like jumpering the inputs.\n\nComponent values are from Fender\'s 5F8-A schematic. Factory test voltages: B+ 397 V, screens 395 V, phase inverter supply 355 V, preamp supply 295 V, first stage plates 145 V, second stage plate and follower 165 V, phase inverter plates 230 and 225 V, bias -41 V; Fender allows +/-20%.\n\nNot on the drawing, so estimated: transformer and choke internals and the bias tap voltage (V20). The speakers are two Jensen P12Ns in parallel, from published data.',3)
two_channels(s,('12AY7','V1A','V1B'),'100k',('820','250u','R3','C1'),dict(leak=('R1','R2'),s1=('R4','R5'),s2=('R6','R7'),rp=('R8','R9'),c=('C2','C3')),(('P1','Bright',2,6),('P2','Normal',1,4),'1M'),('0.02u','0.02u'),'W')
s.wire((36,16),(41,16)); s.C('C4',41,18,'100p',1); s.wire((38,20),(44,20)); s.R('R10',46,20,'270k'); s.wire((48,20),(55,20)); s.wire((51,20),(51,23)); s.net(51,23,'MIX',2); s.wire((38,48),(42,48)); s.R('R11',44,48,'270k'); s.wire((46,48),(49,48)); s.net(49,48,'MIX',1)
follower(s,58,'V2A','V2B','100k','820','100k','W',('R12','R13','R14'))
tmb(s,75,('250p','56k','0.02u','0.02u','250k','1M','25k'),('C5','R15','C6','C7','P3','P4','P5'),(3,4,5),17); s.net(92,16,'Y',1)
s.dy=22
ltp(s,'Y','P',('V3A','V3B'),'0.02u','82k','100k','470',('C8','R16','R17','R18','R19','R20')); s.R('R21',31,75,'10k',1); s.wire((31,77),(31,80)); s.part('POT','P6',31,82,3,True,value='5k',taper='linear',knob='Presence',order=6,set=4); s.wire((31,84),(31,87)); s.gnd(31,87); s.wire((33,82),(37,82),(37,83)); s.C('C9',37,85,'0.1u',1); s.wire((37,87),(37,88)); s.gnd(37,88)
s.C('C10',52,70,'0.1u',1); s.wire((52,72),(52,78)); s.wire((31,78),(56,78)); s.R('R22',58,78,'56k')
s.wire((33,56),(34,56)); s.C('C11',36,56,'47p'); s.wire((38,56),(40,56))
grids(s,'0.1u',('C12','C13'),('R23','R24'),'BIAS')
quad(s,(('V4','','R27'),('V5','','R28'),('V6','','R29'),('V7','','R30')),'5881','1.5k','470',dict(zp='2k',zs='4',lp='8',ll='6m',rp='50',rs='0.1',cp='900p',watts='80',fsat='55'),dict(re='3.0',le='0.43m',fs='90',qms='4.36',qes='0.94'),'32',shared=('R25','R26'))
s.wire((120,58),(120,78),(60,78))
s.dy=50
x=tube_psu(s,'312','10','GZ34','V8',(('C14','20u'),('C15','20u'),('C16','20u')),('L1','2.5','60'))
x=dropper(s,x,'R31','4.7k','C17','20u','P'); x=dropper(s,x,'R32','10k','C18','8u','W')
x+=9; s.net(x,64,'BIAS'); s.wire((x,64),(x,68)); s.R('R33',x,70,'56k',1); s.wire((x,72),(x,74)); s.gnd(x,74); s.wire((x,66),(x+8,66)); s.wire((x+5,66),(x+5,68)); s.C('C19',x+5,70,'8u',1); s.wire((x+5,72),(x+5,74)); s.gnd(x+5,74); s.R('R34',x+10,66,'15k'); s.wire((x+12,66),(x+18,66)); s.wire((x+15,66),(x+15,68)); s.C('C20',x+15,70,'8u',1); s.wire((x+15,72),(x+15,74)); s.gnd(x+15,74)
s.part('D','D1',x+20,66,model='1N4007'); s.wire((x+22,66),(x+26,66),(x+26,68)); s.part('VAC','V20',x+26,70,value='38.2',rs='60',freq='60'); s.wire((x+26,72),(x+26,74)); s.gnd(x+26,74)
s.save('06 Fender Twin 5F8-A.solder',OUT)

# ---------------------------------------------------------------- Marshall 1959 with the S.I.R. #34 / #36 mods
s=S('Marshall 1959 Slash S.I.R. #34/#36','A Super Lead (1959) with the Frank Levi mods from the Studio Instrument Rentals amps linked to Slash. The #36 stage switch picks the circuit: off is #34 (three gain stages), on is #36 (a fourth triode, V0, with its own Gain 2 knob).\n\nPower amp and tone circuit: Marshall\'s 1959 drawing of July 1970, with the supply dropper from the 1967 100 W drawing (460 / 375 / 300 / 270 V). Mod values: the published #34 instructions, which record what was measured in Slash\'s own amp: 220 pF across the first plate resistor, 2200 pF treble peaker, 0.1 uF across the 10k cathode, 0.47 uF across the 820 ohm cathode, 22k tail and 0.68 uF presence cap. Builders also report the 150k from the Gain wiper to ground.\n\n#36 has no verified schematic. People who worked on these amps disagree about the values. This follows the most common account: #34 plus one extra 10k / 0.1 uF stage, fed through 10k and 47 uF. Treat it as a starting point and edit V0, R40 and C40 to taste.\n\nThe original #34 was a JCM800 2203 and #36 a 1959; here both sit in one 1959. The mod takes over the second half of V1, so there is no Normal channel. Transformer and speaker internals are estimated.',2)
s.part('IN','J1',4,20,rs='1k'); s.wire((6,20),(10,20)); s.R('R1',8,24,'1M',1); s.wire((8,20),(8,22)); s.wire((8,26),(8,28)); s.gnd(8,28); s.R('R2',13,18,'68k'); s.R('R3',13,22,'68k'); s.wire((10,18),(10,22)); s.wire((10,18),(11,18)); s.wire((10,22),(11,22)); s.wire((15,18),(16,18),(16,22),(15,22)); s.wire((16,20),(19,20))
s.part('TRIODE','V1A',22,20,model='12AX7'); s.R('R4',22,12,'100k',1); s.wire((22,8),(22,10)); s.wire((22,14),(22,17)); b=cathode_rc(s,22,23,'2.7k','0.68u','R5','C1'); s.wire((22,b),(22,b+1)); s.gnd(22,b+1)
s.C('C2',27,12,'220p',1); s.wire((27,8),(27,10)); s.wire((27,14),(27,16)); s.wire((22,16),(29,16)); s.C('C3',31,16,'0.022u'); s.wire((33,16),(37,16),(37,18))
s.R('R6',37,20,'470k',1); s.wire((37,17),(42,17),(42,18)); s.C('C4',42,20,'2200p',1); s.wire((42,22),(42,24)); s.wire((42,23),(37,23)); s.wire((37,22),(37,24))
s.part('POT','VR1',37,26,3,True,value='1M',taper='audio',mid='15',knob='Gain',order=7,set=6); s.wire((37,28),(37,31)); s.gnd(37,31); s.C('C5',42,26,'1n',1); s.wire((39,26),(40,26),(40,29),(42,29),(42,28)); s.wire((42,29),(47,29),(47,20),(49,20)); s.wire((47,29),(47,31)); s.R('R7',47,33,'150k',1); s.wire((47,35),(47,37)); s.gnd(47,37)
s.part('TRIODE','V1B',52,20,model='12AX7'); s.R('R8A',52,12,'100k',1); s.wire((52,8),(52,10)); s.wire((52,14),(52,17)); b=cathode_rc(s,52,23,'10k','0.1u','R9','C6'); s.wire((52,b),(52,b+1)); s.gnd(52,b+1); s.wire((22,8),(52,8)); s.net(37,8,'W')
s.wire((52,16),(56,16)); s.C('C7',58,16,'0.022u'); s.wire((60,16),(68,16),(68,18)); s.part('POT','VR7',68,20,3,True,value='1M',taper='audio',mid='15',knob='Gain 2',order=6,set=4); s.wire((68,22),(68,25)); s.gnd(68,25); s.wire((70,20),(79,20))
s.part('TRIODE','V0',82,20,model='12AX7'); s.R('R41',82,12,'100k',1); s.wire((82,8),(82,10)); s.net(82,8,'E'); s.wire((82,14),(82,17)); b=cathode_rc(s,82,23,'10k','0.1u','R40','C40'); s.wire((82,b),(82,b+1)); s.gnd(82,b+1)
s.wire((82,16),(86,16)); s.C('C41',88,16,'0.022u'); s.wire((90,16),(92,16)); s.part('SW','S2',94,16,knob='#36 stage',order=20,set='closed'); s.wire((96,16),(100,16))
s.wire((63,16),(63,40),(92,40)); s.part('SW','S1',94,40,knob='#36 stage',order=20,on='open',set='open'); s.wire((96,40),(99,40),(99,16))
s.dx=36; s.wire((64,16),(64,18)); s.R('R10',64,20,'470k',1); s.wire((64,17),(69,17),(69,18)); s.C('C8',69,20,'470p',1); s.wire((69,22),(69,23),(64,23)); s.wire((64,22),(64,26)); s.R('R11',64,28,'470k',1); s.wire((64,30),(64,32)); s.gnd(64,32); s.wire((64,25),(73,25),(73,20),(75,20))
follower(s,78,'V2A','V2B','100k','820','100k','X',('R12','R13','R14')); s.wire((78,26),(82,26)); s.C('C9',82,28,'0.47u',1); s.wire((82,30),(78,30))
tmb(s,95,('500p','33k','0.022u','0.022u','220k','1M','25k'),('C10','R15','C11','C12','VR2','VR3','VR4'),(4,2,3),22); s.wire((117,16),(117,18)); s.part('POT','VR5',117,20,3,True,value='1M',taper='audio',mid='15',knob='Master',order=5,set=4); s.wire((117,22),(117,25)); s.gnd(117,25); s.wire((119,20),(122,20)); s.net(122,20,'Y',1)
s.dx=0; s.dy=22
ltp(s,'Y','X',('V3A','V3B'),'0.022u','82k','100k','470',('C13','R16','R17','R18','R19','R20'))
s.R('R21',31,75,'22k',1); s.wire((31,77),(31,80)); s.part('POT','VR6',31,82,3,True,value='5k',taper='linear',knob='Presence',order=1,set=4); s.wire((31,84),(31,87)); s.gnd(31,87); s.wire((33,82),(37,82),(37,83)); s.C('C14',37,85,'0.68u',1); s.wire((37,87),(37,88)); s.gnd(37,88)
s.C('C15',52,70,'0.1u',1); s.wire((52,72),(52,78)); s.wire((31,78),(56,78)); s.R('R22',58,78,'47k')
grids(s,'0.022u',('C16','C17'),('R23','R24'),'BIAS'); s.wire((62,44),(62,48)); s.C('C18',62,50,'47p',1); s.wire((62,52),(62,56))
quad(s,(('V4','R31','R35'),('V5','R33','R37'),('V6','R32','R36'),('V7','R34','R38')),'EL34','5.6k','1k',dict(zp='1.7k',zs='4',lp='8.8',ll='5m',rp='32',rs='0.08',cp='1n',watts='100',fsat='55'),dict(re='3.23',le='0.3m',fs='110',qms='6',qes='1.1'),'32')
s.wire((120,58),(120,78),(60,78))
marshall_psu(s,'8.2k','47k'); s.net(144,94,'X',3); s.wire((144,94),(147,94)); s.R('R42',149,94,'10k'); s.wire((151,94),(155,94),(155,98)); s.wire((155,91),(155,94)); s.net(155,91,'E'); s.C('C42',155,100,'47u',1); s.wire((155,102),(155,104)); s.gnd(155,104)
s.save('07 Marshall 1959 Slash SIR 34-36.solder',OUT)

# ---------------------------------------------------------------- '65 Deluxe Reverb AB763
s=S("Fender '65 Deluxe Reverb AB763",'The blackface Deluxe Reverb of 1963-67, the amp the \'65 reissue copies: two channels, spring reverb, two 6V6GT at about 20 W, GZ34 rectifier. The tremolo is a neon lamp shining on a light-dependent resistor, which turns the Vibrato channel down on every flash.\n\nThe guitar goes into the Vibrato channel. The Normal channel switch moves it to the other one, which has its own knobs and no reverb or tremolo.\n\nComponent values are from Fender\'s AB763 schematic. Factory test voltages: plates 415 V, screens 415 V, phase inverter supply 325 V, preamp supply 280 V, preamp plates 170 to 180 V, phase inverter plates 170 and 180 V, bias -35 V; Fender allows +/-20%. The reissue\'s parts list has the same circuit with larger supply capacitors (47 and 22 uF for 32 and 16) and 0.022 uF for 0.02.\n\nNot on the drawing, so estimated: transformer and choke internals, the bias tap voltage (V20), the bias trimmer setting (RV2, set for -35 V), the reverb tank, the lamp and resistor inside the optocoupler (OP1), and the speaker, a typical American 12-inch ceramic.',1)
def ab763_channel(s,v1,v2,n,knob,order,on,inp):
    """one preamp channel: input switch, gain stage, tone stack, volume, second stage. n: number of the first R, C and P"""
    R=lambda k: f'R{n+k}'; C=lambda k: f'C{n+k}'; P=lambda k: f'P{n+k}'
    s.net(1,20,'GTR',3); s.wire((1,20),(2,20)); s.part('SW',inp,4,20,knob='Normal channel',order=8,on=on,set='open' if on=='closed' else 'closed'); s.wire((6,20),(10,20)); s.R(R(0),8,24,'1M',1); s.wire((8,20),(8,22)); s.wire((8,26),(8,28)); s.gnd(8,28)
    s.R(R(1),13,18,'68k'); s.R(R(2),13,22,'68k'); s.wire((10,18),(10,22)); s.wire((10,18),(11,18)); s.wire((10,22),(11,22)); s.wire((15,18),(16,18),(16,22),(15,22)); s.wire((16,20),(19,20))
    s.part('TRIODE',v1,22,20,model='7025'); s.R(R(3),22,12,'100k',1); s.wire((22,8),(22,10)); s.wire((22,14),(22,17)); b=cathode_rc(s,22,23,'1.5k','25u',R(4),C(0)); s.wire((22,b),(22,b+1)); s.gnd(22,b+1)
    s.wire((22,16),(32,16),(32,18)); s.wire((32,16),(32,12),(36,12)); s.C(C(1),38,12,'250p'); s.R(R(5),32,20,'100k',1); s.wire((32,22),(36,22)); s.C(C(2),38,22,'0.1u'); s.wire((32,22),(32,30),(36,30)); s.C(C(3),38,30,'0.047u')
    s.part('POT',P(0),44,16,3,True,value='250k',taper='audio',mid='15',knob=knob('treble'),order=order+1,set=6); s.wire((40,12),(44,12),(44,14)); s.wire((44,18),(44,24)); s.wire((40,22),(44,22))
    s.part('POT',P(1),44,26,3,True,value='250k',taper='audio',mid='15',knob=knob('bass'),order=order+2,set=4); s.wire((46,26),(46,23),(44,23)); s.wire((44,28),(44,32)); s.wire((40,30),(44,30)); s.R(R(6),44,34,'6.8k',1); s.wire((44,36),(44,38)); s.gnd(44,38)
    s.part('POT',P(2),50,20,3,True,value='1M',taper='audio',mid='15',knob=knob('volume'),order=order,set=4); s.wire((46,16),(50,16),(50,18)); s.wire((50,22),(50,25)); s.gnd(50,25); s.wire((52,20),(57,20))
    s.part('TRIODE',v2,60,20,model='7025'); s.R(R(7),60,12,'100k',1); s.wire((60,8),(60,10)); s.wire((60,14),(60,17)); s.wire((22,8),(60,8)); s.net(40,8,'D'); s.wire((60,16),(65,16))
s.part('IN','J1',4,4,rs='1k'); s.wire((6,4),(9,4)); s.net(9,4,'GTR',1)
ab763_channel(s,'V1A','V1B',1,lambda k:'Normal '+k,9,'closed','S1'); s.wire((60,23),(60,26)); s.net(60,26,'KA',2)
s.C('C5',67,16,'0.047u'); s.wire((69,16),(71,16)); s.R('R9',73,16,'220k'); s.wire((75,16),(77,16)); s.net(77,16,'MIX',1)
# Vibrato channel, and the stage that adds the reverb
s.dy=42
ab763_channel(s,'V2A','V2B',11,str.capitalize,1,'open','S2'); s.C('C15',54,18,'47p',1); s.wire((50,16),(54,16)); b=cathode_rc(s,60,23,'820','25u','R19','C16'); s.wire((60,b),(60,b+1)); s.gnd(60,b+1); s.wire((60,25),(57,25)); s.net(57,25,'KA',3)
s.C('C17',67,16,'0.02u'); s.wire((69,16),(76,16)); s.wire((72,16),(72,20)); s.net(72,20,'DRY',2); s.R('R20',78,16,'3.3M'); s.wire((74,16),(74,13),(76,13)); s.C('C18',78,13,'10p'); s.wire((80,13),(82,13),(82,24)); s.wire((80,16),(82,16)); s.wire((82,20),(85,20)); s.R('R21',82,26,'220k',1); s.wire((82,28),(82,30)); s.gnd(82,30); s.wire((82,22),(79,22)); s.net(79,22,'WET',3)
s.part('TRIODE','V4B',88,20,model='7025'); s.R('R22',88,12,'100k',1); s.wire((88,8),(88,10)); s.net(88,8,'D'); s.wire((88,14),(88,17)); s.wire((88,23),(88,26)); s.net(88,26,'KE',2)
s.wire((88,16),(92,16)); s.C('C19',94,16,'0.1u'); s.wire((96,16),(101,16)); s.wire((98,16),(98,20)); s.net(98,20,'TREM',2); s.R('R23',103,16,'220k'); s.wire((105,16),(107,16)); s.net(107,16,'MIX',1)
# Spring reverb, top right
s.dy=0; s.dx=82; Y=20
s.net(8,Y,'DRY',3); s.wire((8,Y),(10,Y)); s.C('C30',12,Y,'500p'); s.wire((14,Y),(23,Y)); s.R('R40',18,Y+4,'1M',1); s.wire((18,Y),(18,Y+2)); s.wire((18,Y+6),(18,Y+8)); s.gnd(18,Y+8)
s.part('TRIODE','V3',26,Y,model='12AT7',par='2'); b=cathode_rc(s,26,Y+3,'2.2k','25u','R41','C31'); s.wire((26,b),(26,b+1)); s.gnd(26,b+1)
s.part('XFMR','T3',36,Y-6,zp='22.8k',zs='8',lp='20',ll='100m',rp='1.2k',rs='0.8',cp='100p',watts='3.5',fsat='120')
s.wire((26,Y-3),(26,Y-4),(34,Y-4)); s.wire((34,Y-8),(31,Y-8),(31,Y-10)); s.net(31,Y-10,'HT2'); s.wire((38,Y-8),(42,Y-8),(42,Y-7),(47,Y-7)); s.wire((38,Y-4),(42,Y-4),(42,Y-5),(47,Y-5)); s.wire((42,Y-4),(42,Y-2)); s.gnd(42,Y-2)
s.part('SPRING','RV1',50,Y-6,zin='8',zout='2250',decay='2.2',gain='0.15'); s.wire((53,Y-5),(55,Y-5),(55,Y-2)); s.gnd(55,Y-2); s.wire((53,Y-7),(58,Y-7),(58,Y),(65,Y)); s.R('R42',61,Y+4,'220k',1); s.wire((61,Y),(61,Y+2)); s.wire((61,Y+6),(61,Y+8)); s.gnd(61,Y+8)
s.part('TRIODE','V4A',68,Y,model='7025'); s.R('R43',68,Y-8,'100k',1); s.net(68,Y-12,'D'); s.wire((68,Y-12),(68,Y-10)); s.wire((68,Y-6),(68,Y-3)); b=cathode_rc(s,68,Y+3,'820','25u','R44','C32'); s.wire((68,b),(68,b+1)); s.gnd(68,b+1); s.wire((68,Y+5),(65,Y+5)); s.net(65,Y+5,'KE',3)
s.wire((68,Y-4),(74,Y-4)); s.C('C33',76,Y-4,'0.003u'); s.wire((78,Y-4),(82,Y-4),(82,Y-2)); s.part('POT','P20',82,Y,3,True,value='100k',taper='linear',knob='Reverb',order=4,set=3); s.wire((82,Y+2),(82,Y+4)); s.gnd(82,Y+4); s.wire((84,Y),(88,Y)); s.R('R45',90,Y,'470k'); s.wire((92,Y),(95,Y)); s.net(95,Y,'WET',1)
# Tremolo, below it: oscillator, lamp driver, optocoupler
s.dx=114; s.dy=46
s.wire((12,12),(14,12)); s.R('R50',16,12,'1M'); s.wire((18,12),(22,12)); s.wire((20,12),(20,10)); s.net(20,10,'OSC'); s.C('C40',24,12,'0.01u'); s.wire((26,12),(28,12)); s.wire((20,12),(20,15)); s.C('C41',20,17,'0.01u',1); s.wire((20,19),(20,22)); s.wire((12,12),(12,25)); s.wire((12,22),(14,22)); s.R('R51',16,22,'1M'); s.wire((18,22),(31,22))
s.wire((12,17),(10,17)); s.part('SW','S3',8,17,knob='Vibrato',order=7,set='open'); s.wire((6,17),(4,17),(4,19)); s.gnd(4,19); s.R('R52',12,27,'2.2M',1); s.wire((12,29),(12,31)); s.net(12,31,'NEG',2)
s.part('POT','P21',27,6,3,True,value='3M',taper='reverse audio',mid='15',knob='Speed',order=5,set=5); s.wire((27,8),(27,12)); s.wire((29,6),(29,9),(27,9)); s.wire((27,4),(27,2),(25,2)); s.R('R53',23,2,'100k'); s.wire((21,2),(18,2),(18,3)); s.gnd(18,3)
s.C('C42',30,12,'0.02u'); s.wire((32,12),(34,12)); s.part('TRIODE','V5A',34,22,model='12AX7'); s.wire((34,10),(34,19)); s.R('R54',34,8,'220k',1); s.wire((34,4),(34,6)); s.net(34,4,'HT2'); b=cathode_rc(s,34,25,'2.7k','25u','R55','C43'); s.wire((34,b),(34,b+1)); s.gnd(34,b+1)
s.net(45,22,'OSC',3); s.wire((45,22),(47,22)); s.part('TRIODE','V5B',50,22,model='12AX7'); b=cathode_rc(s,50,25,'100k','25u','R56','C44'); s.wire((50,b),(50,b+1)); s.gnd(50,b+1); s.wire((50,10),(50,19)); s.wire((50,14),(56,14)); s.R('R57',50,8,'10M',1); s.wire((50,6),(50,4),(56,4)); s.R('R58',56,6,'100k',1); s.wire((56,2),(56,4)); s.net(56,2,'HT2'); s.wire((56,8),(56,10))
s.part('OPTO','OP1',58,12); s.wire((60,10),(63,10),(63,11)); s.gnd(63,11); s.wire((60,14),(66,14)); s.part('POT','P22',68,14,1,value='50k',taper='reverse audio',mid='15',knob='Intensity',order=6,set=5); s.wire((68,9),(68,12)); s.net(68,9,'TREM'); s.wire((68,16),(68,18)); s.gnd(68,18)
# Phase inverter and output stage
s.dx=0; s.dy=48
ltp(s,'MIX','C',('V6A','V6B'),'0.001u','82k','100k','470',('C50','R60','R61','R62','R63','R64'),model='12AT7'); s.R('R65',31,75,'22k',1); s.wire((31,77),(31,81)); s.R('R66',31,83,'47',1); s.wire((31,85),(31,87)); s.gnd(31,87); s.C('C51',52,70,'0.1u',1); s.wire((52,72),(52,79)); s.wire((31,79),(56,79)); s.R('R67',58,79,'820')
grids(s,'0.1u',('C52','C53'),('R68','R69'),'BIAS'); s.wire((76,42),(76,44)); s.wire((76,56),(76,60))
for v,y,g,sc in (('V7',42,'R70','R72'),('V8',60,'R71','R73')):
    s.wire((76,y),(78,y)); s.R(g,80,y,'1.5k'); s.wire((82,y),(87,y)); s.part('PENTODE',v,90,y,model='6V6GT'); s.wire((90,y+3),(90,y+4)); s.gnd(90,y+4); s.wire((93,y),(95,y)); s.R(sc,97,y,'470'); s.wire((99,y),(102,y))
s.wire((102,42),(102,63)); s.net(102,63,'HT2',2); s.wire((90,39),(90,38),(106,38),(106,45),(110,45)); s.wire((90,57),(90,55),(106,55),(106,51),(110,51)); s.part('OT','T2',112,48,2,True,zp='6.6k',zs='8',lp='12',ll='18m',rp='250',rs='0.5',cp='450p',watts='22',fsat='65'); s.wire((108,48),(110,48)); s.net(108,48,'HT1',3)
s.part('SPK','LS1',126,48,2,True,re='6.4',le='0.6m',fs='95',qms='8',qes='1.1'); s.wire((114,50),(120,50),(120,49),(124,49)); s.wire((114,46),(118,46),(118,47),(124,47)); s.wire((118,46),(118,42),(121,42),(121,43)); s.gnd(121,43); s.wire((120,50),(120,58),(124,58)); s.part('OUT','OUT1',126,58,fs='28'); s.wire((120,58),(120,79),(60,79))
# Supplies
s.dy=90
x=tube_psu(s,'330','75','GZ34','V9',(('C60','16u'),('C61','16u'),('C62','16u')),('L1','4','100')); x=dropper(s,x,'R80','10k','C63','16u','C'); x=dropper(s,x,'R81','10k','C64','16u','D')
x+=22; s.net(x,64,'NEG'); s.wire((x,64),(x,66),(x,68)); s.C('C65',x,70,'25u',1); s.wire((x,72),(x,74)); s.gnd(x,74); s.wire((x-9,68),(x-9,66),(x,66),(x+3,66)); s.part('POT','RV2',x-9,70,3,True,value='10k',taper='linear',set='3.6'); s.wire((x-7,70),(x-5,70)); s.net(x-5,70,'BIAS',1); s.wire((x-9,72),(x-9,74)); s.R('R82',x-9,76,'10k',1); s.wire((x-9,78),(x-9,80)); s.gnd(x-9,80)
s.part('D','D1',x+5,66,model='1N4007'); s.wire((x+7,66),(x+9,66)); s.R('R83',x+11,66,'470'); s.wire((x+13,66),(x+17,66),(x+17,68)); s.part('VAC','V20',x+17,70,value='44',rs='30',freq='60'); s.wire((x+17,72),(x+17,74)); s.gnd(x+17,74)
s.save('09 Fender 65 Deluxe Reverb AB763.solder',OUT)

# ---------------------------------------------------------------- Vox AC4
s=S('Vox AC4','Early-1960s 4 W practice amp, single-ended Class A: one EL84 driven straight from an EF86 pentode, with no phase inverter and no negative feedback. EZ80 rectifier.\n\nVibrato (really tremolo) feeds the oscillator\'s signal into the EF86\'s cathode through R9. The same current sets the EF86\'s bias, even with Vibrato off.\n\nComponent values are from Vox drawing V-1-1, the US version. Its voltages: supplies 270 and 260 V, EF86 plate 215 V and cathode 2.7 V, EL84 cathode 8.5 V, oscillator plate 145-165 V and cathode 1.7 V.\n\nEstimated: transformer internals (T1, T2), pot tapers and speaker (LS1). T1 is set to give the printed 270 V. The drawing marks the footswitch\'s grounded side ON, but grounding it stops the oscillator, so here ON opens it.')
s.part('IN','J1',4,20,rs='1k'); s.wire((6,20),(9,20)); s.R('R1',11,20,'100k'); s.wire((13,20),(19,20)); s.R('R4',16,24,'1M',1); s.wire((16,20),(16,22)); s.wire((16,26),(16,28)); s.gnd(16,28)
s.part('PENTODE','V2',22,20,model='EF86'); s.R('R6',22,12,'220k',1); s.wire((22,8),(22,10)); s.wire((22,14),(22,17)); b=cathode_rc(s,22,23,'1.5k','25u','R7','C3'); s.wire((22,b),(22,b+1)); s.gnd(22,b+1); s.wire((22,25),(19,25),(19,27)); s.net(19,27,'VIB',2)
s.wire((25,20),(33,20)); s.R('R8',33,12,'5.6M',1); s.wire((22,8),(33,8),(33,10)); s.net(27,8,'PRE'); s.wire((33,14),(33,22)); s.C('C4',33,24,'0.1u',1); s.wire((33,26),(33,28)); s.gnd(33,28)
s.wire((22,16),(37,16)); s.C('C6',39,16,'0.047u'); s.wire((41,16),(56,16),(56,18)); s.wire((47,16),(47,18)); s.C('C8',47,20,'0.001u',1); s.wire((47,22),(47,24)); s.part('POT','R11',47,26,3,value='1M',taper='audio',mid='15',knob='Tone',order=2,set=7); s.wire((49,26),(49,29),(47,29)); s.wire((47,28),(47,31)); s.gnd(47,31)
s.part('POT','R13',56,20,3,True,value='1M',taper='audio',mid='15',knob='Volume',order=1,set=8); s.wire((56,22),(56,25)); s.gnd(56,25); s.wire((58,20),(62,20)); s.R('R16',64,20,'6.8k'); s.wire((66,20),(69,20))
s.part('PENTODE','V4',72,20,model='EL84'); b=cathode_rc(s,72,23,'150','25u','R20','C12'); s.wire((72,b),(72,b+1)); s.gnd(72,b+1); s.wire((72,17),(72,14),(82,14)); s.part('XFMR','T2',84,16,zp='5k',zs='3',lp='8',ll='20m',rp='300',rs='0.3',cp='300p',watts='5',fsat='90')
s.wire((75,20),(80,20)); s.wire((82,18),(80,18),(80,20)); s.net(80,20,'B+',2); s.wire((86,14),(90,14),(90,15),(94,15)); s.wire((86,18),(90,18),(90,17),(94,17)); s.wire((90,18),(90,20)); s.gnd(90,20)
s.part('SPK','LS1',96,16,re='2.6',le='0.2m',fs='110',qms='6',qes='1.5'); s.wire((90,14),(90,9),(94,9)); s.part('OUT','OUT1',96,9,fs='8')
# vibrato: phase-shift oscillator V3B, cathode follower V3A
s.dx=6
s.part('TRIODE','V3B',30,54,model='12AX7'); s.R('R10',30,46,'220k',1); s.wire((30,42),(30,44)); s.wire((30,48),(30,51)); b=cathode_rc(s,30,57,'3.3k','25u','R12','C7'); s.wire((30,b),(30,b+1)); s.gnd(30,b+1)
s.part('TRIODE','V3A',44,50,model='12AX7'); s.wire((30,50),(41,50)); s.wire((30,42),(44,42),(44,47)); s.net(37,42,'B+'); s.wire((44,53),(44,55)); s.R('R9',44,57,'100k',1); s.wire((44,59),(44,61)); s.net(44,61,'VIB',2)
s.wire((30,50),(24,50)); s.C('C9',22,50,'0.02u'); s.wire((20,50),(13,50)); s.C('C10',11,50,'0.01u'); s.wire((9,50),(4,50),(-2,50),(-2,52))
s.part('POT','R15',15,54,3,True,value='1M',taper='linear',knob='Speed',order=4,set=6); s.wire((15,50),(15,52)); s.wire((15,56),(15,58)); s.gnd(15,58); s.wire((17,54),(20,54),(20,55)); s.R('R14',20,57,'220k',1); s.wire((20,59),(20,60)); s.gnd(20,60)
s.part('SW','SW2',-2,54,1,knob='Vibrato',order=3,set='closed',on='open'); s.wire((-2,56),(-2,58)); s.gnd(-2,58); s.R('R18',4,46,'10M',1); s.wire((4,42),(4,44)); s.net(4,42,'PRE'); s.wire((4,48),(4,52)); s.R('R19',4,54,'1M',1); s.wire((4,56),(4,58)); s.gnd(4,58)
s.wire((9,50),(9,64),(11,64)); s.C('C11',13,64,'0.01u'); s.wire((15,64),(25,64)); s.wire((27,54),(25,54),(25,66)); s.R('R17',25,68,'1M',1); s.wire((25,70),(25,72)); s.gnd(25,72)
# supply
s.dx=56
s.part('PT','T1',8,52,value='284',rs='125',freq='60'); s.wire((10,49),(12,49),(12,44),(21,44),(21,47)); s.wire((10,55),(14,55),(14,45),(23,45),(23,47)); s.wire((10,52),(12,52)); s.gnd(12,52)
s.part('RECT','V1',22,50,model='EZ80'); s.wire((22,53),(22,56),(31,56))
for i,x,n,c in ((1,28,'HT1','32u'),(2,38,'B+','32u'),(5,48,'PRE','8u')): s.C(f'C{i}',x,60,c,1); s.wire((x,56),(x,58)); s.wire((x,62),(x,64)); s.gnd(x,64); s.wire((x,54),(x,56)); s.net(x,54,n)
s.R('R3',33,56,'1k'); s.wire((35,56),(41,56)); s.R('R5',43,56,'22k'); s.wire((45,56),(48,56))
s.save('10 Vox AC4.solder',OUT)

# ---------------------------------------------------------------- Mesa/Boogie Mark IIC+
def rheostat(s,n,x,y,v,taper,**k):
    """vertical pot used as a variable resistor: more resistance clockwise. Ends at (x,y-2) and (x,y+2)."""
    s.part('POT',n,x,y,3,True,value=v,taper=taper,**({'mid':'15'} if taper=='audio' else {}),**k); s.wire((x+2,y),(x+2,y-3),(x,y-3)); s.wire((x,y-3),(x,y-2))
def shunt(s,x,y,*parts):
    """parts side by side from the node wire at height y down to one ground; parts: (kind,name,value), 4 apart"""
    for i,(k,n,v) in enumerate(parts): X=x+4*i; s.wire((X,y),(X,y+2)); getattr(s,k)(n,X,y+4,v,1); s.wire((X,y+6),(X,y+7))
    if len(parts)>1: s.wire((x,y+7),(x+4*(len(parts)-1),y+7))
    s.gnd(x,y+7)
def switched_bypass(s,x,y,c,r,sw,**k):
    """cathode cap to ground through a resistor that a switch shorts out; top at (x,y)"""
    s.wire((x,y),(x,y+1)); s.C(c[0],x,y+3,c[1],1); s.wire((x,y+5),(x,y+7)); s.R(r[0],x,y+9,r[1],1); s.wire((x,y+6),(x+5,y+6),(x+5,y+7)); s.part('SW',sw,x+5,y+9,1,**k); s.wire((x+5,y+11),(x+5,y+12),(x,y+12)); s.wire((x,y+11),(x,y+12)); s.gnd(x,y+12)
s=S('Mesa Boogie Mark IIC+','The 1984-85 100 W head with graphic EQ and no reverb. Lead switches in the extra gain channel (V3B, V4A) between the first two stages and the third, as the optocouplers in the amp do. All five EQ sliders are flat at 5; the starting setting is the usual V shape.\n\nMesa\'s factory drawing is reported to have errors, so the values are from owners\' schematics traced from real amps ("Mark IIC+ Schematic FINAL", boogieforum.com). Where it lists several, this uses the RP10A board and the 100 W parts: 91k at R9, 5.6k supply droppers, 20 pF at C10, no C27. Other amps have 1k droppers.\n\nThe rest of the pull switches are on the schematic with no panel name, because the panel holds 16 controls: S1 bass shift, LDR1 treble shift, S2 Volume 1 bright, S4 lead bright. Click one to close it, or give it a panel name.\n\nSimplified: the EQ\'s three-transistor amplifier is one op-amp (U1) on the same supply, the rectifier is drawn as a full-wave pair instead of a bridge, and the optocouplers are plain switches.\n\nNot on the drawing, so estimated: transformer, choke and speaker internals, winding voltages (T1, V21, V22), bias resistor R98 (set for the drawing\'s -52 V), EQ slider value and coil resistances, transistor types and pot tapers.',2)
# rhythm channel
s.part('IN','J1',4,20,rs='1k'); s.wire((6,20),(19,20)); shunt(s,9,20,('R','R1','1M'))
s.part('TRIODE','V1A',22,20,model='12AX7'); s.R('R4',22,12,'150k',1); s.net(22,8,'D+'); s.wire((22,8),(22,10)); s.wire((22,14),(22,17)); s.wire((22,23),(22,25)); s.wire((22,25),(31,25))
shunt(s,22,25,('R','R2','1.5k'),('C','C1','0.47u')); switched_bypass(s,31,25,('C2','22u'),('R3','15k'),'S1',set='open')
s.wire((22,16),(44,16),(44,18)); s.R('R5',44,20,'100k',1); s.wire((44,16),(44,6),(48,6)); s.wire((44,12),(48,12)); s.C('C6',50,6,'750p'); s.C('C5',50,12,'250p')
s.wire((52,6),(60,6),(60,7)); s.wire((55,6),(55,7)); s.R('R6',55,9,'10M',1); s.wire((55,11),(55,12)); s.part('SW','LDR1',60,9,1,set='open'); s.wire((60,11),(60,12),(58,12)); s.wire((52,12),(58,12),(58,14))
s.part('POT','P1',58,16,3,True,value='250k',taper='audio',mid='15',knob='Treble',order=2,set=7); s.wire((58,18),(58,23)); s.wire((44,22),(48,22)); s.C('C4',50,22,'0.1u'); s.wire((52,22),(58,22)); rheostat(s,'P2',58,26,'250k','audio',knob='Bass',order=3,set=2)
s.wire((58,28),(58,31)); s.wire((44,22),(44,30),(48,30)); s.C('C3',50,30,'0.047u'); s.wire((52,30),(58,30)); rheostat(s,'P3',58,34,'10k','linear',knob='Middle',order=4,set=5); s.wire((58,36),(58,38)); s.gnd(58,38)
s.part('POT','P4',66,20,3,True,value='1M',taper='audio',mid='15',knob='Volume 1',order=1,set=7); s.wire((60,16),(66,16),(66,18)); s.wire((66,22),(66,25)); s.gnd(66,25); s.wire((68,20),(79,20))
s.wire((66,16),(66,13),(67,13)); s.part('SW','S2',69,13,set='open'); s.wire((71,13),(72,13)); s.C('C8',74,13,'180p'); s.wire((76,13),(77,13),(77,20))
s.part('TRIODE','V1B',82,20,model='12AX7'); s.R('R8',82,12,'100k',1); s.net(82,8,'D+'); s.wire((82,8),(82,10)); s.wire((82,14),(82,17)); b=cathode_rc(s,82,23,'1.5k','22u','R7','C13'); s.wire((82,b),(82,b+1)); s.gnd(82,b+1)
s.wire((82,16),(88,16)); s.C('C7',90,16,'0.1u'); s.wire((92,16),(100,16)); s.net(96,12,'TO LEAD'); s.wire((96,12),(96,16)); shunt(s,96,16,('R','R9','91k'))
s.R('R10',102,16,'3.3M'); s.wire((100,16),(100,12)); s.C('C10',102,12,'20p'); s.wire((104,12),(104,16)); s.wire((104,16),(106,16),(106,20)); s.net(106,12,'FROM LEAD'); s.wire((106,12),(106,16)); s.wire((106,20),(113,20)); shunt(s,106,20,('R','R11','680k'),('C','C11','47p'))
s.part('TRIODE','V2B',116,20,model='12AX7'); s.R('R13',116,12,'100k',1); s.net(116,8,'D'); s.wire((116,8),(116,10)); s.wire((116,14),(116,17)); s.wire((116,23),(116,25)); shunt(s,116,25,('R','R16','1.5k'))
s.wire((116,16),(120,16)); s.R('R105',122,16,'47k'); s.wire((124,16),(126,16)); s.C('C9',128,16,'0.047u'); s.wire((130,16),(142,16)); s.wire((134,16),(134,17)); rheostat(s,'P5',134,20,'250k','audio',knob='Lead Master',order=7,set=2); s.wire((134,22),(134,24)); s.part('SW','LDR4',134,26,1,knob='Lead',order=9,set='closed'); s.wire((134,28),(134,30)); s.gnd(134,30)
s.R('R102',144,16,'150k'); s.wire((146,16),(158,16),(158,20),(161,20)); shunt(s,150,16,('R','R101','4.7k'),('R','R103','47k'))
s.part('TRIODE','V2A',164,20,model='12AX7'); s.R('R19',164,12,'120k',1); s.net(164,8,'D'); s.wire((164,8),(164,10)); s.wire((164,14),(164,17)); s.wire((164,23),(164,25),(173,25)); shunt(s,164,25,('R','R104','1k'),('C','C16','0.47u')); switched_bypass(s,173,25,('C15','22u'),('R20','68k'),'S3',knob='Pull Deep',order=16,set='open')
s.wire((164,16),(168,16)); s.C('C12',170,16,'0.047u'); s.wire((172,16),(184,16)); s.wire((178,16),(178,17)); rheostat(s,'P6',178,20,'1M','audio',knob='Master',order=5,set=2); s.wire((178,22),(178,23)); s.gnd(178,23); s.net(184,16,'EQ IN',1)
# lead channel
s.dy=50
s.net(4,20,'TO LEAD',3); s.wire((4,20),(8,20)); s.C('C21',10,20,'0.02u'); s.wire((12,20),(14,20)); s.part('SW','LDR2',16,20,knob='Lead',order=9,set='closed'); s.wire((18,20),(20,20)); s.R('R21',22,20,'680k'); s.wire((24,20),(28,20),(28,22))
s.part('POT','P7',28,24,3,True,value='1M',taper='audio',mid='15',knob='Lead Drive',order=6,set=7); s.wire((28,26),(28,28)); s.gnd(28,28); s.wire((30,24),(41,24)); shunt(s,33,24,('R','R22','475k')); s.wire((38,24),(38,26)); s.C('C22',38,28,'120p',1); s.wire((38,30),(41,30),(41,28),(44,28))
s.part('TRIODE','V3B',44,24,model='12AX7'); s.R('R26',44,16,'82k',1); s.net(44,12,'D+'); s.wire((44,12),(44,14)); s.wire((44,18),(44,21)); b=cathode_rc(s,44,27,'1.5k','2.2u','R23','C23'); s.wire((44,b),(44,b+1)); s.gnd(44,b+1)
s.wire((44,20),(50,20)); s.C('C25',52,20,'0.022u'); s.wire((54,20),(56,20)); s.R('R25',58,20,'270k'); s.wire((60,20),(62,20),(62,24)); s.wire((62,24),(71,24)); shunt(s,62,24,('R','R24','68k'),('C','C24','1000p'))
s.part('TRIODE','V4A',74,24,model='12AX7'); s.R('R27',74,16,'274k',1); s.net(74,12,'D+'); s.wire((74,12),(74,14)); s.wire((74,18),(74,21)); s.wire((74,27),(74,29),(79,29)); shunt(s,74,29,('R','R30','3.3k')); switched_bypass(s,79,29,('C29','0.22u'),('R29','6.8k'),'S4',set='open')
s.wire((74,20),(80,20)); s.C('C30',82,20,'0.047u'); s.wire((84,20),(86,20)); s.R('R31',88,20,'220k'); s.wire((86,20),(86,16)); s.C('C31',88,16,'250p'); s.wire((90,16),(90,20)); s.wire((90,20),(102,20)); shunt(s,94,20,('R','R32','100k'),('C','C32','500p')); s.part('SW','LDR3',104,20,knob='Lead',order=9,set='closed'); s.wire((106,20),(108,20)); s.net(108,20,'FROM LEAD',1)
# five-band equalizer: emitter follower, then a discrete op-amp with the sliders between its two inputs
s.net(116,20,'EQ IN',3); s.wire((116,20),(122,20)); shunt(s,119,20,('R','R41','1M')); s.C('C41',124,20,'0.1u'); s.wire((126,20),(134,20)); s.R('R42',130,16,'470k',1); s.wire((130,18),(130,20)); s.wire((130,14),(130,12)); shunt(s,130,20,('R','R43','470k'))
s.C('C42',125,14,'10u',1); s.wire((125,16),(125,17)); s.gnd(125,17); s.wire((125,12),(140,12)); s.R('R44',142,12,'3.32k'); s.wire((144,12),(150,12)); s.net(150,12,'F',1)
s.part('BJT','Q1',136,20,model='2N5088'); s.wire((136,12),(136,18)); s.wire((136,22),(136,23)); shunt(s,136,23,('R','R45','3.32k')); s.wire((136,23),(140,23)); s.R('R46',142,23,'3.32k'); s.wire((144,23),(148,23),(148,18),(155,18)); s.wire((148,23),(148,27)); s.net(148,27,'EQ+',2)
s.part('OPAMP','U1',158,19,vcc='45',vee='0',tweak='gain=5000 gbw=10e6 slew=5e6 drop=0.5 rout=100'); s.wire((161,19),(168,19),(168,25)); s.wire((155,20),(153,20),(153,29)); s.net(153,29,'EQ-',2); s.wire((153,25),(156,25)); s.R('R48',158,25,'3.32k'); s.wire((160,25),(168,25)); s.wire((153,28),(156,28)); s.C('C47',158,28,'10p'); s.wire((160,28),(162,28),(162,25)); shunt(s,168,25,('R','R49','3.32k')); s.wire((168,20),(176,20))
s.C('C48',178,20,'10u'); s.wire((180,20),(187,20)); s.net(187,20,'EQ OUT',1); shunt(s,183,20,('R','R50','100k'))
s.wire((118,38),(174,38)); s.net(118,38,'EQ-',3); s.wire((118,46),(174,46)); s.net(118,46,'EQ+',3)
for i,(hz,rn,rv,l,lr,c,st) in enumerate((('60','R51','470','1.0','90','3.3u',8.5),('240','R52','470','0.39','50','0.47u',5),('750','R53','470','0.22','35','0.22u',1.5),('2200','R54','1k','0.068','18','0.15u',5.5),('6600','R55','1k','0.033','12','0.033u',8.5))):
    x=122+13*i; s.wire((x,38),(x,40)); s.part('POT',f'P{10+i}',x,42,3,True,value='25k',taper='linear',knob=hz+' Hz',order=11+i,set=st); s.wire((x,44),(x,46)); s.R(rn,x+4,42,rv); s.wire((x+6,42),(x+7,42),(x+7,48)); s.part('L',f'L{1+i}',x+7,50,1,value=l,r=lr); s.wire((x+7,52),(x+7,53)); s.C(f'C{51+i}',x+7,55,c,1); s.wire((x+7,57),(x+7,59))
s.wire((129,59),(183,59)); s.part('SW','LDR5',185,59,knob='EQ',order=10,set='closed'); s.wire((187,59),(189,59),(189,60)); s.gnd(189,60)
# power amp
s.dy=80
ltp(s,'EQ OUT','C',('V5A','V5B'),'0.1u','82.5k','90.9k','470',('C66','R68','R69','R67','R65','R66'),('100k','150k')); s.wire((40,49),(45,49),(45,50)); s.C('C68',45,52,'120p',1); s.wire((45,54),(45,55),(40,55))
s.R('R64',31,75,'22k',1); s.wire((31,77),(31,80)); s.R('R63',31,82,'1.5k',1); s.wire((31,84),(31,87)); shunt(s,31,87,('R','R62','3.3k'),('C','C64','0.047u')); s.wire((31,87),(35,87)); s.C('C65',52,70,'0.1u',1); s.wire((52,72),(52,86),(31,86))
s.wire((31,79),(56,79)); s.R('R61',58,79,'56k'); s.wire((56,79),(56,83)); s.C('C61',58,83,'0.0047u'); s.wire((60,83),(60,79)); s.wire((60,79),(62,79)); s.R('R60',64,79,'1.5k'); s.wire((66,79),(68,79)); s.part('POT','P8',70,79,value='250k',taper='audio',mid='15',knob='Presence',order=8,set=5); s.wire((70,81),(67,81),(67,79))
grids(s,'0.1u',('C70','C71'),('R70','R71'),'BIAS')
quad(s,(('V9','R72','R78'),('V6','R74','R79'),('V7','R75','R80'),('V8','R73','R81')),'6L6GC','2.2k','470',dict(zp='2k',zs='8',lp='8',ll='6m',rp='40',rs='0.12',cp='900p',watts='100',fsat='50'),dict(re='6.46',le='0.6m',fs='110',qms='6',qes='1.1'),'45')
s.wire((120,58),(120,79),(72,79))
# supplies
s.dy=90
s.part('PT','T1',10,98,value='342',rs='14',freq='60'); s.wire((12,95),(14,95),(14,90),(21,90),(21,93)); s.wire((12,101),(16,101),(16,91),(23,91),(23,93)); s.wire((12,98),(14,98)); s.gnd(14,98); s.part('RECT','D8',22,96,model='Silicon'); s.wire((22,99),(22,102),(28,102),(28,94))
s.wire((28,94),(52,94)); s.net(46,91,'HT1'); s.wire((46,91),(46,94)); s.wire((36,94),(36,95)); s.wire((41,94),(41,95)); s.C('C81',36,97,'220u',1); s.R('R82',41,97,'150k',1); s.wire((36,99),(36,103)); s.wire((41,99),(41,103)); s.wire((36,101),(41,101)); s.C('C83',36,105,'220u',1); s.R('R83',41,105,'150k',1); s.wire((36,107),(36,109),(41,109),(41,107)); s.gnd(36,109)
s.part('L','CH1',54,94,value='4',r='100'); s.wire((56,94),(65,94)); s.R('R84',67,94,'5.6k'); s.wire((69,94),(78,94)); s.R('R85',80,94,'5.6k'); s.wire((82,94),(91,94)); s.R('R86',93,94,'1k'); s.wire((95,94),(102,94))
for n,x,l in (('C84',61,'HT2'),('C85',74,'C'),('C86',87,'D'),('C87',100,'D+')): s.wire((x,91),(x,94)); s.wire((x,94),(x,98)); s.net(x,91,l); s.C(n,x,100,'30u',1); s.wire((x,102),(x,104)); s.gnd(x,104)
s.part('VAC','V21',114,116,value='45',rs='4',freq='60'); s.wire((114,118),(114,120)); s.gnd(114,120); s.wire((114,114),(114,112),(118,112)); s.part('VDC','V22',120,100,value='45',rs='690'); s.net(120,91,'F'); s.wire((120,91),(120,98)); s.wire((120,95),(127,95),(127,98)); s.C('C96',127,100,'220u',1); s.wire((120,102),(120,103),(127,103),(127,102)); s.gnd(120,103)
s.part('D','D6',120,112,2,model='1N4007'); s.wire((122,112),(124,112)); s.R('R94',126,112,'470'); s.wire((128,112),(136,112)); s.R('R97',138,112,'10k'); s.wire((140,112),(152,112)); shunt(s,132,112,('C','C97','47u')); s.wire((144,112),(148,112)); shunt(s,144,112,('C','C98','47u'),('R','R98','75k')); s.net(152,112,'BIAS',1)
s.save('11 Mesa Boogie Mark IIC+.solder',OUT)

# ---------------------------------------------------------------- Starter
s=S('Starter: one gain stage','The smallest complete amp: input, one triode, a volume control and an output. Use it as a starting point for your own design.')
s.part('IN','J1',6,20,rs='1k'); s.wire((8,20),(15,20)); s.R('R1',11,24,'1M',1); s.wire((11,20),(11,22)); s.wire((11,26),(11,28)); s.gnd(11,28)
s.R('R2',17,20,'68k'); s.wire((19,20),(23,20)); s.part('TRIODE','V1',26,20,model='12AX7'); s.R('R3',26,12,'100k',1); s.wire((26,14),(26,17)); s.net(26,8,'B+'); s.wire((26,8),(26,10))
b=cathode_rc(s,26,23,'1.5k','25u','R4','C1'); s.wire((26,b),(26,b+1)); s.gnd(26,b+1)
s.wire((26,16),(32,16)); s.C('C2',34,16,'0.022u'); s.wire((36,16),(41,16),(41,18)); s.part('POT','P1',41,20,3,True,value='1M',taper='audio',mid='15',knob='Volume',order=1,set=7); s.wire((41,22),(41,25)); s.gnd(41,25)
s.wire((43,20),(48,20)); s.part('OUT','OUT1',50,20,fs='60')
s.part('VDC','V9',10,42,value='300',rs='100'); s.net(10,38,'B+'); s.wire((10,38),(10,40)); s.wire((10,44),(10,46)); s.gnd(10,46)
s.save('08 Starter - one gain stage.solder',OUT)

# ---------------------------------------------------------------- Roland JC-120
def row(s,x,y,*parts):
    """parts in a row, left to right, starting from a wire end at (x,y); returns the x where the last one ends"""
    for id,n,v in parts: s.wire((x,y),(x+1,y)); s.part(id,n,x+3,y,value=v); x+=5
    return x
def down(s,x,y,id,n,v,to=None):
    """a part from (x,y) down to a net, or to ground"""
    s.wire((x,y),(x,y+2)); s.part(id,n,x,y+4,1,value=v); s.wire((x,y+6),(x,y+7)); s.net(x,y+7,to,2) if to else s.gnd(x,y+7)
def up(s,x,y,id,n,v,to):
    """a part from (x,y) up to a net"""
    s.wire((x,y),(x,y-2)); s.part(id,n,x,y-4,1,value=v); s.wire((x,y-6),(x,y-7)); s.net(x,y-7,to)
def gate(s,x,y,r,bias):
    """gate resistor from (x,y) down to a named bias point"""
    down(s,x,y,'R',r,'680k',bias)
def bias(s,x,y,net,top,bottom,rail,cap=None):
    """a voltage divider with an optional capacitor, its middle at (x,y)"""
    up(s,x,y,'R',top[0],top[1],rail); down(s,x,y,'R',bottom[0],bottom[1])
    if cap: s.wire((x,y),(x+4,y)); down(s,x+4,y,'C',cap[0],cap[1]); s.wire((x+4,y),(x+6,y)); s.net(x+6,y,net,1)
    else: s.wire((x,y),(x+3,y)); s.net(x+3,y,net,1)
def opamp(s,n,x,y,rail,model='BA15218',vee='0',**k):
    """op-amp with its + input at (x-3,y+1) and - at (x-3,y-1), so the feedback goes over the top"""
    s.part('OPAMP',n,x,y,2,True,model=model,vcc=rail,vee=vee,**k)
def jc120():
    s=S('Roland JC-120 Jazz Chorus',"Stereo, like the amp: left speaker dry, right speaker chorus, mixed only in the air. The default cabinet puts a mic on each speaker, panned apart. In a mono track you hear both mixed.\n\nChannel 2 of a JC-120U, from S. Nagata's traced drawing, revision b (juggbox.blog.jp), checked against revision d. Chorus has a fixed speed and depth. Speed and Depth work only with Vibrato on, which also needs Chorus on. Then the right speaker wobbles in pitch and the left stays dry.\n\nThe chorus is the real circuit: a slow oscillator moves the clock of a 1024-stage delay chip (E-IC3) between treble boost and cut.\n\nSimplified: each power amp is one op-amp with the drawn feedback, on fixed rails set for the rated 60 W per speaker, so the supply doesn't sag. One gain stage (Q30, Q32) feeds both sides, because its twin gets the same signal. The reverb driver is folded into E-IC1A. The FET switches are plain switches. Left out: channel 1, line out, power-up muting, and the circuit that rests the oscillator when you don't play.\n\nNot on the drawing, so estimated: how delay follows the clock voltage (from the clock chip's timing parts), R119, supply voltages (from the zener ratings), transistor and op-amp data, reverb tank and speakers. Not compared with a real amp or a recording.",3)
    V0,VF='29.4','15.4'
    # ---- channel 2: guitar, first stage, tone controls
    s.part('IN','J1',4,20,rs='1k'); x=row(s,6,20,('R','R46','33k')); s.wire((x,20),(x+2,20)); x=row(s,x+2,20,('C','C3','0.068u'),('R','R4','680')); down(s,12,20,'C','C2','150p')
    s.wire((x,20),(x+6,20)); gate(s,x+2,20,'R5','B1'); g=x+4; s.part('JFET','Q1',x+8,20,model='2SK184'); d=x+8          # d = 29
    s.wire((g,20),(g,15),(g+0,15)); s.C('C4',g+2,15,'33p'); s.wire((d,15),(d,18)); up(s,d,15,'R','R9','15k','VC2'); s.wire((d,22),(d,23)); down(s,d,23,'R','R10','1.5k'); s.wire((d,23),(d+4,23)); down(s,d+4,23,'R','R13','6.8k')
    s.wire((d,15),(d+8,15)); X=d+8; s.wire((X,15),(X,9)); s.C('C16',X+3,9,'120p'); s.wire((X,9),(X+1,9)); s.wire((X,15),(X,17)); s.R('R34',X,19,'100k',1); s.wire((X,21),(X,33)); s.wire((X,23),(X+1,23)); s.C('C20',X+3,23,'0.082u'); s.wire((X,33),(X+1,33)); s.C('C19',X+3,33,'0.047u')
    P=X+9; s.wire((X+5,9),(P,9),(P,13)); s.part('POT','VR2',P,15,3,True,value='250k',taper='linear',knob='Treble',order=2,set=5); s.wire((P,17),(P,25)); s.wire((X+5,23),(P,23))
    s.part('POT','VR4',P,27,3,True,value='250k',taper='audio',mid='15',knob='Bass',order=4,set=5); s.wire((P+2,27),(P+2,24),(P,24)); s.wire((P,29),(P,35)); s.wire((X+5,33),(P,33))
    s.part('POT','VR3',P,37,3,True,value='10k',taper='linear',knob='Middle',order=3,set=5); s.wire((P+2,37),(P+2,34),(P,34)); s.wire((P,39),(P,41)); s.gnd(P,41)
    # follower, volume, output stage
    x=row(s,P+2,15,('C','C14','0.068u'),('R','R27','680')); s.wire((x,15),(x+4,15)); gate(s,x+2,15,'R29','B2'); q=x+6; s.part('JFET','Q5',q,15,model='2SK184'); s.wire((q,13),(q,11)); s.net(q,11,'VCC'); s.wire((q,17),(q,18)); down(s,q,18,'R','R25','68k'); s.wire((q,18),(q+3,18)); s.net(q+3,18,'DIN',1)
    s.wire((q+2,18),(q+2,14),(q+8,14)); x=row(s,q+8,14,('C','C9','0.068u'),('R','R20','68k')); s.net(x+2,11,'DOUT'); s.wire((x+2,11),(x+2,14)); v=x+4; s.wire((x,14),(v,14),(v,18))
    s.part('POT','VR1',v,20,3,True,value='1M',taper='linear',knob='Volume',order=1,set=2); s.wire((v,22),(v,24)); s.gnd(v,24)
    s.wire((v,14),(v+1,14)); s.C('C6',v+3,14,'220p'); s.wire((v+5,14),(v+7,14)); s.part('SW','SW1',v+9,14,knob='Bright',order=0,set='open'); s.wire((v+11,14),(v+13,14),(v+13,20)); s.wire((v+6,14),(v+6,17),(v+7,17)); s.R('R6',v+9,17,'1M'); s.wire((v+11,17),(v+13,17)); s.wire((v+2,20),(v+13,20))
    x=row(s,v+13,20,('C','C7','0.068u'),('R','R14','680')); s.wire((x,20),(x+4,20)); gate(s,x+2,20,'R12','B3'); q=x+6; s.part('JFET','Q2',q,20,model='2SK184'); s.wire((q,18),(q,15)); up(s,q,15,'R','R17','15k','VCC'); s.wire((q,22),(q,23)); down(s,q,23,'R','R15','1.5k'); s.wire((q,23),(q+4,23)); down(s,q+4,23,'R','R18','3.3k')
    s.wire((q,16),(q+6,16)); s.part('BJT','Q3',q+8,16,model='2SC1815'); s.wire((q+8,14),(q+8,12)); s.net(q+8,12,'VCC'); s.wire((q+8,18),(q+8,19)); down(s,q+8,19,'R','R19','68k'); s.wire((q+8,19),(q+11,19)); s.net(q+11,19,'PRE',1)
    # ---- distortion
    s.dy=48; s.net(3,20,'DIN',3); s.wire((3,20),(4,20)); x=row(s,4,20,('C','C25','0.068u'),('R','R42','33k')); s.wire((x,20),(x+12,20)); gate(s,x+2,20,'R40','B4'); g=x+4; q=x+14; s.part('JFET','Q6',q,20,model='2SK184')
    s.wire((g,20),(g,4),(g+1,4)); s.part('D','D3',g+3,4,model='1N4148'); s.wire((g,8),(g+1,8)); s.part('D','D4',g+3,8,2,model='1N4148'); s.wire((g+5,4),(g+5,8)); s.wire((g+5,6),(g+6,6)); s.C('C23',g+8,6,'0.082u',0); s.wire((g+10,6),(q,6),(q,18)); s.wire((g,14),(g+3,14)); s.C('C24',g+5,14,'150p'); s.wire((g+7,14),(q,14))
    up(s,q,6,'R','R43','15k','VD2'); s.wire((q,22),(q,23)); down(s,q,23,'R','R44','3.3k'); s.wire((q,23),(q+5,23)); s.wire((q+5,23),(q+5,24)); s.R('R45',q+5,26,'330',1); s.wire((q+5,28),(q+5,29)); s.C('C27',q+5,31,'1u',1); s.wire((q+5,33),(q+5,34)); s.part('POT','VR5',q+5,36,1,value='10k',taper='reverse audio',mid='85',knob='Distortion',order=6,set=5); s.wire((q+3,36),(q+3,39),(q+5,39)); s.wire((q+5,38),(q+5,41)); s.gnd(q+5,41)
    x=row(s,q,14,('C','C12','0.068u'),('R','R22','6.8k')); s.wire((x,14),(x+3,14)); down(s,x+1,14,'R','R23','15k','B5'); s.part('SW','Q4',x+5,14,knob='Distortion on',order=5,set='open'); s.wire((x+7,14),(x+9,14)); down(s,x+9,14,'R','R24','680k','B5'); x=row(s,x+9,14,('C','C10','0.068u')); s.wire((x,14),(x+1,14)); s.net(x+1,14,'DOUT',1)
    for i,(net,a,b,rail,cap) in enumerate((('B1',('R7','68k'),('R3','1.8k'),'VC2',None),('B2',('R31','68k'),('R30','68k'),'VCC',None),('B3',('R11','68k'),('R8','1.5k'),'VCC',None),('B4',('R38','68k'),('R39','6.8k'),'VD2',None),('B5',('R28','68k'),('R26','68k'),'VCC',('C13','4.7u')))): bias(s,70+11*i,20,net,a,b,rail,cap)
    # ---- chorus: follower, treble boost, delay chip, filter, treble cut
    s.dy=96; s.net(3,20,'PRE',3); s.wire((3,20),(4,20)); x=row(s,4,20,('C','E-C16','0.068u'),('R','E-R29','680')); s.wire((x,20),(x+4,20)); gate(s,x+2,20,'E-R37','VG'); q=x+6; s.part('JFET','E-Q4',q,20,model='2SK184'); s.wire((q,18),(q,16)); s.net(q,16,'VCC'); s.wire((q,22),(q,23)); down(s,q,23,'R','E-R30','6.8k'); s.wire((q,23),(q+4,23)); s.net(q+4,23,'EF',1)
    s.wire((q+2,23),(q+2,20),(q+3,20)); x=row(s,q+3,20,('C','E-C18','0.068u'),('R','E-R38','6.8k')); s.wire((x,20),(x+2,20)); up(s,x+1,20,'R','E-R27','68k','VG2'); x=row(s,x+2,20,('R','E-R40','6.8k')); down(s,x+1,20,'C','E-C44','1500p'); s.wire((x,20),(x+2,20)); x=row(s,x+2,20,('R','E-R39','68k')); down(s,x+1,20,'C','E-C43','150p'); s.wire((x,20),(x+10,20))
    u=x+13; opamp(s,'E-IC2A',u,19,VF); s.wire((u-3,18),(u-5,18),(u-5,6)); s.wire((u-5,6),(u-2,6)); s.R('E-R60',u,6,'68k'); s.wire((u+2,6),(u+5,6),(u+5,19)); s.wire((u-5,11),(u-2,11)); s.C('E-C37',u,11,'150p'); s.wire((u+2,11),(u+5,11)); s.wire((u+3,19),(u+5,19))
    s.wire((u-5,18),(u-6,18),(u-6,22)); s.wire((u-6,22),(u-6,24)); s.R('E-R26',u-6,26,'33k',1); s.wire((u-6,28),(u-6,31)); s.net(u-6,31,'VG2',2); s.wire((u-6,23),(u-1,23),(u-1,24)); s.R('E-R29B',u-1,26,'3.3k',1); down(s,u-1,28,'C','E-C35','0.015u','VG2')
    x=row(s,u+5,19,('R','E-R67','1.5k')); b=x+4; s.wire((x,19),(b-3,19)); s.part('BBD','E-IC3',b,20,v1='3',d1='7.2m',v2='9',d2='3.24m',dmin='1.5m',dmax='7.7m',bias='7.7',limit='3.8',rout='1k'); s.wire((b-3,21),(b-3,24)); s.net(b-3,24,'CV',2); s.wire((b+3,21),(b+3,24)); s.gnd(b+3,24)
    x=row(s,b+3,19,('R','E-R73','3.4k'),('C','E-C50','0.033u')); s.wire((x,19),(x+2,19)); up(s,x+1,19,'R','E-R69','150k','VG2'); x=row(s,x+2,19,('R','E-R71','6.8k')); down(s,x+1,19,'C','E-C41','1500p'); s.wire((x,19),(x+2,19)); x=row(s,x+2,19,('R','E-R70','6.8k')); k=x+1; s.wire((x,19),(k,19)); x=row(s,k,19,('R','E-R68','6.8k')); down(s,x+1,19,'C','E-C40','330p'); s.wire((x,19),(x+3,19)); q=x+5; s.part('BJT','E-Q9',q,19,model='2SC1815'); s.wire((q,17),(q,15)); s.net(q,15,'VCF')
    s.wire((k,19),(k,32),(k+2,32)); s.C('E-C48',k+4,32,'0.015u'); s.wire((k+6,32),(q,32)); s.wire((q,21),(q,34)); down(s,q,34,'R','E-R63','15k'); s.wire((q,23),(q+1,23)); x=row(s,q+1,23,('C','E-C50B','0.033u')); up(s,x+2,23,'R','E-R66','150k','VG2'); s.wire((x,23),(x+4,23)); u=x+7
    opamp(s,'E-IC2B',u,22,VF); s.wire((u-3,21),(u-3,9)); s.wire((u-3,9),(u-2,9)); s.R('E-R64',u,9,'33k'); s.wire((u+2,9),(u+6,9),(u+6,22)); s.wire((u-3,14),(u-3,14)); s.R('E-R74',u-1,14,'6.8k'); s.wire((u+1,14),(u+1,14)); s.C('E-C45',u+3,14,'6800p'); s.wire((u+5,14),(u+6,14)); s.wire((u+3,22),(u+6,22))
    s.wire((u-3,16),(u-4,16),(u-4,30),(u,30)); down(s,u,30,'R','E-R65','6.8k','VG2'); x=row(s,u+6,22,('C','E-C47','0.068u')); s.wire((x,22),(x+2,22)); s.net(x+2,22,'WET',1)
    # ---- the slow oscillator that moves the clock
    s.dx,s.dy=145,54; pot=dict(rot=3,m=True)
    opamp(s,'E-IC5A',12,20,VF); s.wire((9,19),(7,19)); s.net(7,19,'VG3',3); s.wire((9,21),(9,28),(10,28)); s.R('E-R88',12,28,'680k'); s.wire((14,28),(20,28)); s.wire((18,28),(18,26)); s.R('E-R81',18,24,'39k',1); s.wire((18,22),(18,20)); down(s,18,28,'C','E-C60','1u','VG3')
    s.R('E-R91',22,28,'27k'); s.wire((24,28),(27,28)); s.net(27,28,'TRI',1); s.wire((15,20),(32,20),(32,22)); s.part('POT','VR6',32,24,value='100k',taper='audio',mid='15',knob='Speed',order=10,set=4,**pot); s.wire((32,26),(32,27)); s.R('E-R94',32,29,'10k',1); s.wire((32,31),(32,32)); down(s,32,32,'R','E-R93','3.3k','VG3')
    s.wire((34,24),(35,24)); s.part('SW','SW3b2',37,24,knob='Vibrato',order=9,set='open',on='closed'); s.wire((32,32),(35,32)); s.part('SW','SW3b1',37,32,knob='Vibrato',order=9,set='closed',on='open'); s.wire((39,24),(41,24),(41,32),(39,32))
    x=row(s,41,27,('R','E-R92','220k')); s.wire((x,27),(48,27)); opamp(s,'E-IC5B',51,28,VF); s.wire((47,27),(47,18),(49,18)); s.C('E-C61',51,18,'0.082u'); s.wire((53,18),(56,18),(56,28)); s.wire((54,28),(59,28)); s.net(59,28,'TRI',1); s.wire((48,29),(48,31)); s.net(48,31,'VG3',2)
    s.net(64,18,'TRI'); s.wire((64,18),(64,22)); s.part('POT','VR7',64,24,value='100k',taper='linear',knob='Depth',order=11,set=5,**pot); s.wire((64,26),(64,28)); s.gnd(64,28); x=row(s,66,24,('R','E-R96','100k')); down(s,x+1,24,'C','E-C63','1u'); s.wire((x,24),(73,24)); s.part('SW','SW3a2',75,24,knob='Vibrato',order=9,set='open',on='closed')
    s.wire((64,20),(73,20)); s.part('SW','SW3a1',75,20,knob='Vibrato',order=9,set='closed',on='open'); s.wire((77,20),(79,20),(79,24),(77,24)); x=row(s,79,22,('R','E-R90','150k')); down(s,x+1,22,'C','E-C62','6800p'); s.wire((x,22),(x+4,22)); s.net(x+4,22,'CV',1)
    # ---- reverb
    s.dx,s.dy=0,150; s.net(3,20,'PRE',3); s.wire((3,20),(4,20)); row(s,4,20,('C','E-C15','4.7u'),('R','E-R33','68k')); s.net(3,34,'EF',3); s.wire((3,34),(4,34)); row(s,4,34,('C','E-C17','4.7u'),('R','E-R32','68k')); s.wire((14,34),(14,20)); s.wire((14,20),(22,20)); up(s,17,20,'R','E-R34','150k','VG')
    def recovery(u,y,ic,rf,cf,rg,cg,rail,**k):       # non-inverting amplifier: + input at (u-3,y+1), output at (u+5,y)
        opamp(s,ic,u,y,rail,**k); a,b=u-4,u+5; s.wire((u-3,y-1),(a,y-1),(a,y-13),(u-2,y-13)); s.R(rf[0],u,y-13,rf[1]); s.wire((u+2,y-13),(b,y-13),(b,y)); s.wire((a,y-8),(u-2,y-8)); s.C(cf[0],u,y-8,cf[1]); s.wire((u+2,y-8),(b,y-8)); s.wire((u+3,y),(b,y))
        s.wire((a,y-1),(a-1,y-1),(a-1,y+5)); s.R(rg[0],a-1,y+7,rg[1],1); down(s,a-1,y+9,'C',cg[0],cg[1])
    recovery(25,19,'E-IC1A',('E-R41','68k'),('E-C20','33p'),('E-R42','3.3k'),('E-C21','4.7u'),'22',tweak='rout=5')
    x=row(s,30,19,('R','E-R51','6.8'),('C','E-C31','47u')); s.wire((x,19),(41,19)); s.part('SPRING','RV1',44,20,zin='10',zout='2250',decay='2.2',gain='0.15'); s.wire((41,21),(41,24)); s.gnd(41,24); s.wire((47,21),(47,24)); s.gnd(47,24); x=row(s,47,19,('C','E-C26','4.7u')); s.wire((x,19),(58,19)); up(s,54,19,'R','E-R46','6.8k','VGR')
    recovery(61,18,'E-IC1B',('E-R54','68k'),('E-C27','68p'),('E-R55','1.5k'),('E-C28','4.7u'),'22')
    x=row(s,66,18,('C','E-C29','0.068u'),('R','E-R56','1.5k')); s.wire((x,18),(78,18),(78,20)); s.part('POT','VR8',78,22,value='10k',taper='linear',knob='Reverb',order=7,set=2,**pot); s.wire((78,24),(78,26)); s.gnd(78,26)
    x=row(s,80,22,('C','E-C32','0.068u'),('R','E-R57','680')); s.wire((x,22),(94,22)); up(s,92,22,'R','E-R58','150k','VGR'); s.part('JFET','E-Q8',96,22,model='2SK184'); s.wire((96,20),(96,18)); s.net(96,18,'VCC'); s.wire((96,24),(96,25)); down(s,96,25,'R','E-R59','68k'); x=row(s,96,25,('C','E-C35B','4.7u')); s.wire((x,25),(x+2,25)); s.net(x+2,25,'REV',1)
    # ---- gain stage, and the two electronic switches that choose what the right side gets
    s.dx,s.dy=145,-8; s.net(3,20,'PRE',3); s.wire((3,20),(4,20)); x=row(s,4,20,('C','C71','0.068u'),('R','R124','680')); s.wire((x,20),(18,20)); gate(s,16,20,'R123','B6'); s.part('JFET','Q30',20,20,model='2SK184'); s.wire((20,18),(20,14)); up(s,20,14,'R','R134','15k','VCC')
    s.wire((20,14),(28,14)); s.part('BJT','Q32',30,14,2,True,model='2SA1015'); s.wire((30,12),(30,10)); s.net(30,10,'VCC'); s.wire((30,16),(30,23)); s.wire((20,22),(20,23)); s.wire((20,23),(23,23)); s.R('R127',25,23,'68k'); s.wire((27,23),(36,23)); s.wire((22,23),(22,27),(23,27)); s.C('C75',25,27,'150p'); s.wire((27,27),(28,27),(28,23))
    s.wire((20,23),(20,25)); s.R('R126',20,27,'4.7k',1); down(s,20,29,'C','C73','4.7u'); down(s,30,23,'R','R128','6.8k'); s.wire((36,16),(36,38)); x=row(s,36,16,('C','C68','0.47u'),('R','R111','68k')); s.wire((x,16),(49,16)); s.net(49,16,'BL',1)
    x=row(s,36,38,('C','C78','0.47u')); s.wire((x,38),(43,38)); down(s,42,38,'R','R120','1.5M','B7'); x=row(s,43,38,('R','R119','68k')); s.wire((x,38),(50,38)); s.part('SW','Q29',52,38,knob='Chorus',order=8,set='open',on='open'); s.wire((54,38),(58,38))
    s.net(36,54,'WET',3); s.wire((36,54),(43,54)); down(s,40,54,'R','R105','100k','B7'); x=row(s,43,54,('R','R107','68k')); s.wire((x,54),(50,54)); s.part('SW','Q28',52,54,knob='Chorus',order=8,set='closed',on='closed'); s.wire((54,54),(58,54)); s.wire((58,38),(58,54)); down(s,58,54,'R','R118','1.5M','B7'); x=row(s,58,46,('C','C69','0.47u')); s.wire((x,46),(66,46)); s.net(66,46,'BR',1)
    # ---- mixers and power amps, one per speaker
    for x0,net,rc,rr,rg,gl,q,rs,ci,ri,rl,ic,rf,cc,rb,cb,rz,cz,ls,side in ((145,'BL','R114','R115','R106','R109','Q26','R101','C49','R96','R97','PA-L','R88','C46','R93','C48','R57','C40','LS1','main'),(212,'BR','R116','R117','R110','R112','Q27','R103','C63','R99','R100','PA-R','R89','C57','R94','C59','R67','C52','LS2','right')):
        s.dx,s.dy=x0,98; s.net(3,20,net,3); s.wire((3,20),(14,20)); down(s,6,20,'R',rc,'68k','CH1'); down(s,11,20,'R',rr,'68k','REV'); x=row(s,14,20,('R',rg,'680')); s.wire((x,20),(23,20)); gate(s,21,20,gl,'B8'); s.part('JFET',q,25,20,model='2SK184'); s.wire((25,18),(25,16)); s.net(25,16,'VCC'); s.wire((25,22),(25,23)); down(s,25,23,'R',rs,'68k')
        x=row(s,25,23,('C',ci,'0.068u'),('R',ri,'6.8k')); down(s,x+2,23,'R',rl,'68k'); s.wire((x,23),(43,23)); u=46; opamp(s,ic,u,22,'35','Power amp','-35'); s.wire((43,21),(42,21),(42,14),(44,14)); s.R(rf,46,14,'68k'); s.wire((48,14),(51,14),(51,22)); s.wire((49,22),(61,22)); s.wire((42,21),(41,21),(41,27)); s.R(rb,41,29,'3.3k',1); down(s,41,31,'C',cb,'4.7u')
        s.wire((55,22),(55,24)); s.R(rz,55,26,'6.8',1); down(s,55,28,'C',cz,'0.068u'); s.part('SPK',ls,63,23,re='6.4',le='0.6m',fs='80',qms='8',qes='1.1'); s.wire((61,24),(61,27)); s.gnd(61,27); s.wire((58,22),(58,16),(61,16)); s.part('OUT','OUT1' if side=='main' else 'OUT2',63,16,fs='50',side=side)
    # ---- supplies and bias points
    s.dx,s.dy=145,152; s.net(24,22,'CH1'); down(s,24,22,'C','C10B','4.7u'); s.part('VDC','V0',6,20,value=V0,rs='1'); s.wire((6,22),(6,24)); s.gnd(6,24); s.wire((6,18),(6,14)); x=row(s,6,14,('R','R36','680')); s.wire((x,14),(18,14)); down(s,14,14,'C','C11','470u'); s.net(18,14,'VCC',1); x=row(s,18,14,('R','R37','680')); down(s,x+1,14,'C','C21','9.4u'); s.wire((x,14),(x+4,14)); s.net(x+4,14,'VD2',1)
    s.wire((6,14),(6,6)); x=row(s,6,6,('R','R46B','3.3k')); s.wire((x,6),(16,6)); s.net(16,6,'VC2',1); s.wire((13,6),(13,4),(24,4)); down(s,24,4,'C','C5','47u'); s.part('VDC','V1',40,20,value=VF,rs='1'); s.wire((40,22),(40,24)); s.gnd(40,24); s.wire((40,18),(40,14),(44,14)); s.net(44,14,'VCF',1)
    for i,(net,a,b,rail,cap) in enumerate((('B6',('R122','68k'),('R121','150k'),'VCC',None),('B7',('R138','68k'),('R129','68k'),'VCC',('C77','4.7u')),('B8',('R108','68k'),('R102','68k'),'VCC',('C66','4.7u')),('VG',('E-R31','150k'),('E-R35','150k'),'VCC',('E-C19','4.7u')),('VGR',('E-R53','150k'),('E-R47','150k'),'VCC',('E-C33','4.7u')),('VG2',('E-R62','150k'),('E-R61','150k'),'VCF',('E-C39','4.7u')),('VG3',('E-R84','15k'),('E-R85','15k'),'VCF',('E-C59','4.7u')))): bias(s,54+12*i,16,net,a,b,rail,cap)
    s.save('22 Roland JC-120.solder',OUT)
jc120()
