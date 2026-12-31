"""Draws the factory presets. Each amp's notes say which drawing its component values come from."""
import os
OUT=os.path.join(os.path.dirname(__file__),'..','presets')
PINS={'R':[(-2,0),(2,0)],'POT':[(-2,0),(0,2),(2,0)]}
from sheet import S
# So that every amp opens about equally loud: -18 LUFS with the demo riff at 0.8 V peak, and at most 12 dB up, or a clean amp would be far too loud
# with its volume up. Measured with solder_sound_check levels. The ready-made rigs have their own level, which takes this into account.
S.levels={
    '01':'12', '02':'-0.2', '03':'-0.8', '04':'-11.6', '05':'-10.4', '06':'-4.8', '07':'-13.7', '08':'12', '09':'-4.1', '10':'3.4', '11':'-12.3',
    '12':'-7.9', '13':'-4.7', '14':'-5.5', '15':'-9.8', '16':'-2.7', '17':'-7.4', '18':'-1.2', '19':'0.7', '20':'-9.3', '21':'-6.2', '22':'0.6',
    '23':'-8.3', '24':'-4.5', '25':'-6.2', '26':'-6.5', '27':'-5', '28':'-5.7', '29':'-2.7', '30':'1.9', '31':'-9.1', '32':'-9.5', '33':'-5.6',
    '34':'-3.3', '35':'-7.1', '36':'-3.9', '37':'11.3', '38':'7.9', '39':'-7.3', '40':'1.5'}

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
    s.part('PT','T1',84,62,value='341',rs='110/6.2' if last=='B' else '75/4.4',freq='60'); s.wire((86,59),(88,59),(88,52)); s.net(88,52,'HT'); s.wire((88,54),(95,54),(95,57)); s.wire((86,65),(90,65),(90,55),(97,55),(97,57)); s.wire((86,62),(88,62)); s.gnd(88,62)
    s.part('RECT','V5' if last=='B' else 'V7',96,60,model=rect); s.wire((96,63),(96,66),(105,66))
    for i,(x,n) in enumerate([(102,'B+'),(112,'A'),(122,None),(132,last)]):
        s.C(f'C{20+i}',x,70,'20u',1); s.wire((x,66),(x,68)); s.wire((x,72),(x,74)); s.gnd(x,74)
        if n: s.wire((x,64),(x,66)); s.net(x,64,n)
    s.R('R30',107,66,'1k'); s.wire((109,66),(115,66)); s.R('R31',117,66,'18k'); s.wire((119,66),(125,66)); s.R('R32',127,66,'18k'); s.wire((129,66),(132,66))

# ---------------------------------------------------------------- blocks shared by the bigger amps
def follower(s,X,a,b,rp,rk,rf,rail,rn,bypass=None,foot=None):
    """gain stage at (X,20) direct-coupled to a cathode follower at (X+10,16); output node at (X+10,22).
    bypass: (name,value) of a cap across the first cathode resistor. foot: (name,value) of a second resistor under the follower's; their junction is (X+10,30)"""
    s.part('TRIODE',a,X,20,model='12AX7'); s.R(rn[0],X,12,rp,1); s.wire((X,8),(X,10)); s.wire((X,14),(X,17)); s.wire((X,23),(X,26)); s.R(rn[1],X,28,rk,1); s.wire((X,30),(X,32)); s.gnd(X,32)
    s.wire((X,16),(X+7,16)); s.part('TRIODE',b,X+10,16,model='12AX7'); s.wire((X,8),(X+10,8),(X+10,13)); s.net(X+5,8,rail); s.wire((X+10,19),(X+10,24)); s.R(rn[2],X+10,26,rf,1); s.wire((X+10,28),(X+10,30))
    if foot: s.wire((X+10,30),(X+10,31)); s.R(foot[0],X+10,33,foot[1],1); s.wire((X+10,35),(X+10,37)); s.gnd(X+10,37)
    else: s.gnd(X+10,30)
    if bypass: s.wire((X,25),(X-4,25),(X-4,26)); s.C(bypass[0],X-4,28,bypass[1],1); s.wire((X-4,30),(X-4,31),(X,31))
def tmb(s,X,v,n,knobs,out,name=str,bass=dict(taper='audio',mid='15')):
    """treble/bass/middle stack fed from (X-7,22), slope resistor at X. v: treble cap, slope R, bass cap, mid cap, pots"""
    ct,rs,cb,cm,pt,pb,pm=v; o=knobs
    s.wire((X-7,22),(X-3,22),(X-3,16),(X,16),(X,18)); s.wire((X,16),(X,12),(X+4,12)); s.C(n[0],X+6,12,ct); s.R(n[1],X,20,rs,1); s.wire((X,22),(X+4,22)); s.C(n[2],X+6,22,cb); s.wire((X,22),(X,34),(X+4,34)); s.C(n[3],X+6,34,cm)
    s.part('POT',n[4],X+12,16,3,True,value=pt,taper='linear',knob=name('Treble'),order=o[0],set=6); s.wire((X+8,12),(X+12,12),(X+12,14)); s.wire((X+12,18),(X+12,24)); s.wire((X+8,22),(X+12,22))
    s.part('POT',n[5],X+12,26,3,True,value=pb,**bass,knob=name('Bass'),order=o[1],set=5); s.wire((X+14,26),(X+14,23),(X+12,23)); s.wire((X+12,28),(X+12,32))
    s.part('POT',n[6],X+12,34,1,value=pm,taper='linear',knob=name('Middle'),order=o[2],set=6); s.wire((X+8,34),(X+10,34)); s.wire((X+12,36),(X+12,38)); s.gnd(X+12,38)
    s.wire((X+14,16),(X+out,16))
def ltp(s,src,rail,t,cin,r1,r2,rk,n,leaks=('1M','1M'),model='12AX7',stop=None,split=None):
    """long-tailed pair: grids at (17,60) and (46,60), tail node at (31,71), outputs at y=44 (first tube) and y=56 (second). stop: (name, value) of a resistor between the first grid and its leak. split: (name, value) of a resistor between the first plate and its output"""
    g=11 if stop else 17
    if stop: s.net(2,60,src,3); s.wire((2,60),(4,60)); s.C(n[0],6,60,cin); s.wire((8,60),(13,60)); s.R(stop[0],15,60,stop[1]); s.wire((17,60),(19,60))
    else: s.net(8,60,src,3); s.wire((8,60),(10,60)); s.C(n[0],12,60,cin); s.wire((14,60),(19,60))
    s.part('TRIODE',t[0],22,60,model=model); s.part('TRIODE',t[1],40,60,0,True,model=model)
    s.R(n[1],22,50 if split else 52,r1,1); s.R(n[2],40,52,r2,1); s.wire((22,48 if split else 50),(22,48),(40,48),(40,50)); s.net(27,48,rail); s.wire((22,56 if split else 54),(22,57)); s.wire((40,54),(40,57)); s.wire((22,63),(22,65),(40,65),(40,63))
    s.R(n[3],31,68,rk,1); s.wire((31,65),(31,66)); s.wire((31,70),(31,71)); s.wire((31,71),(31,73)); s.wire((g,60),(g,64)); s.R(n[4],g,66,leaks[0],1); s.wire((g,68),(g,71),(46,71),(46,68)); s.R(n[5],46,66,leaks[1],1); s.wire((43,60),(52,60),(52,68)); s.wire((46,60),(46,64))
    if split: s.R(split[0],22,54,split[1],1)
    y=52 if split else 56; s.wire((22,y),(33,y),(33,44),(56,44)); s.wire((40,56),(56,56))
def grids(s,c,cn,rn,bias,leak='220k'):
    s.C(cn[0],58,44,c); s.wire((60,44),(76,44)); s.C(cn[1],58,56,c); s.wire((60,56),(76,56)); s.wire((67,44),(67,45)); s.R(rn[0],67,47,leak,1); s.wire((67,49),(67,51)); s.R(rn[1],67,53,leak,1); s.wire((67,55),(67,56)); s.wire((67,50),(71,50))
    if bias=='gnd': s.gnd(71,50)
    else: s.net(71,50,bias,1)
def quad(s,tubes,model,stop,screen,ot,spk,fs,cathode='gnd',shared=None,sn='R4',screens='HT2',triode=None):
    """four output tubes into a push-pull transformer; upper pair drives P2, so its phase matches S1. cathode: 'gnd', a net label, or one label per tube. A tube without a stopper name gets none. triode: labels (upper screens, lower screens, upper plates, lower plates) for a pentode/triode switch"""
    if shared:
        for y,yy,r in ((44,(34,46),shared[0]),(56,(58,70),shared[1])): s.wire((76,y),(77,y)); s.R(r,79,y,stop); s.wire((81,y),(83,y)); s.wire((83,yy[0]),(83,yy[1])); s.wire((83,yy[0]),(87,yy[0])); s.wire((83,yy[1]),(87,yy[1])); s.wire((83,min(y,yy[0])),(83,max(y,yy[0])))
    else: s.wire((76,34),(76,46)); s.wire((76,56),(76,70))
    for (v,rg,rs),y,k in zip(tubes,(34,46,58,70),(cathode,)*4 if isinstance(cathode,str) else cathode):
        if not shared and rg is not None: s.wire((76,y),(79,y)); s.R(rg,81,y,stop); s.wire((83,y),(87,y))
        elif not shared: s.wire((76,y),(87,y))
        s.part('PENTODE',v,90,y,model=model); s.wire((90,y+3),(90,y+4)); s.gnd(90,y+4) if k=='gnd' else s.net(90,y+4,k,2)
        s.wire((90,y-3),(90,y-4),(106,y-4)); s.wire((93,y),(95,y)); s.R(rs,97,y,screen); s.wire((99,y),(102,y))
    if triode:
        s.wire((102,27),(102,46)); s.net(102,27,triode[0]); s.wire((102,58),(102,73)); s.net(102,73,triode[1],2); s.wire((106,27),(106,30)); s.net(106,27,triode[2]); s.wire((106,66),(106,73)); s.net(106,73,triode[3],2)
    else: s.wire((102,27),(102,70)); s.net(102,27,screens)
    s.part('OT','T2',112,48,2,True,**ot)
    s.wire((106,30),(106,45),(110,45)); s.wire((106,66),(106,51),(110,51)); s.wire((108,48),(110,48)); s.net(108,48,'HT1',3)
    s.part('SPK','LS1',126,48,2,True,**spk); s.wire((114,50),(120,50),(120,49),(124,49)); s.wire((114,46),(118,46),(118,47),(124,47)); s.wire((118,46),(118,42),(121,42),(121,43)); s.gnd(121,43); s.wire((120,50),(120,58),(124,58)); s.part('OUT','OUT1',126,58,fs=fs)
def tube_psu(s,volts,rs,rect,rn,caps,choke):
    """PT + rectifier tube, reservoir caps on HT1, choke (or a resistor, if it has no winding resistance), first cap on HT2. Returns x of the HT2 cap; rail at y=66."""
    s.part('PT','T1',8,62,value=volts,rs=rs,freq='60'); s.wire((10,59),(12,59),(12,54),(19,54),(19,57)); s.wire((10,65),(14,65),(14,55),(21,55),(21,57)); s.wire((10,62),(12,62)); s.gnd(12,62); s.part('RECT',rn,20,60,model=rect); s.wire((20,63),(20,66),(27,66))
    x=27
    for i,(n,c) in enumerate(caps[:-1]):
        s.wire((x,66),(x,68)); s.C(n,x,70,c,1); s.wire((x,72),(x,74)); s.gnd(x,74)
        if i==0: s.wire((x,64),(x,66)); s.net(x,64,'HT1')
        s.wire((x,66),(x+7,66)); x+=7
    s.part('L',choke[0],x+2,66,value=choke[1],r=choke[2]) if len(choke)>2 else s.R(choke[0],x+2,66,choke[1])
    s.wire((x+4,66),(x+8,66)); x+=8; n,c=caps[-1]; s.wire((x,66),(x,68)); s.C(n,x,70,c,1); s.wire((x,72),(x,74)); s.gnd(x,74); s.wire((x,64),(x,66)); s.net(x,64,'HT2'); return x
def dropper(s,x,rn,r,cn,c,net):
    """series resistor from the rail at (x,66) to a new filtered node 10 to the right"""
    s.wire((x,66),(x+3,66)); s.R(rn,x+5,66,r); s.wire((x+7,66),(x+10,66)); x+=10; s.wire((x,66),(x,68)); s.C(cn,x,70,c,1); s.wire((x,72),(x,74)); s.gnd(x,74); s.wire((x,64),(x,66)); s.net(x,64,net); return x
def bridge(s,volts,rs,d=('D2','D3','D4','D5')):
    """high-voltage winding into a full-wave bridge; comes out at (28,94)"""
    s.part('VAC','V20',10,104,value=volts,rs=rs,freq='60'); s.wire((10,102),(10,100),(20,100)); s.wire((10,106),(14,106),(14,102),(28,102)); s.wire((20,99),(20,105)); s.wire((28,99),(28,105))
    for n,x,y in zip(d,(20,28,20,28),(97,97,107,107)): s.part('D',n,x,y,3,model='1N4007')
    s.wire((20,95),(20,94),(28,94),(28,95)); s.wire((20,109),(20,111),(28,111),(28,109)); s.wire((24,111),(24,112)); s.gnd(24,112)
def marshall_bias(s,rp,volts='99.5',n=('R30','D1','C20','R27','C19','R26')):
    """bias supply with its trimmer, on BIAS. n: names of the feed resistor, diode, first cap, filter resistor, second cap and the resistor under the trimmer"""
    s.part('VAC','V21',136,98,value=volts,rs='50',freq='60',on='V20'); s.wire((136,96),(136,94),(132,94)); s.wire((136,100),(136,102)); s.gnd(136,102); s.R(n[0],130,94,'27k'); s.wire((128,94),(126,94)); s.part('D',n[1],124,94,model='1N4007'); s.wire((122,94),(116,94)); s.C(n[2],119,100,'10u',1); s.wire((119,94),(119,98)); s.wire((119,102),(119,104)); s.gnd(119,104)
    s.R(n[3],114,94,'15k'); s.wire((112,94),(108,94),(103,94),(103,96)); s.wire((108,91),(108,94),(108,98)); s.net(108,91,'BIAS'); s.C(n[4],108,100,'10u',1); s.wire((108,102),(108,104)); s.gnd(108,104); s.R(n[5],103,98,rp,1); s.wire((103,100),(103,103)); s.part('POT','RV1',103,105,3,True,value='22k',taper='linear',set=5); s.wire((105,105),(105,108),(103,108)); s.wire((103,107),(103,110)); s.gnd(103,110)
def marshall_psu(s,drop,rp):
    """full-wave bridge, choke, dropper to X, then W; bias supply on BIAS"""
    bridge(s,'354','19/1.2')
    s.wire((28,94),(50,94)); s.part('L','T3',52,94,value='4',r='100'); s.wire((54,94),(71,94)); s.R('R29',73,94,drop); s.wire((75,94),(85,94)); s.R('R8',87,94,'10k'); s.wire((89,94),(94,94))
    for n,x,l in (('C23A',38,'HT1'),('C23B',45,None),('C22A',60,'HT2'),('C22B',67,None),('C21A',81,'X'),('C21B',94,'W')):
        s.wire((x,94),(x,98)); s.C(n,x,100,'50u',1); s.wire((x,102),(x,104)); s.gnd(x,104)
        if l: s.wire((x,91),(x,94)); s.net(x,91,l)
    marshall_bias(s,rp)
def two_channels(s,v,rp,ck,names,vol,coupling,rail,link='open'):
    """two triodes sharing a cathode network, one per channel; S1 feeds the guitar to both. Volume pot tops at (36,16) and (36,44)."""
    s.part('IN','J1',4,20,rs='1k'); s.wire((6,20),(10,20)); s.net(7,17,'GTR'); s.wire((7,17),(7,20)); s.R(names['leak'][0],8,24,'1M',1); s.wire((8,20),(8,22)); s.wire((8,26),(8,28)); s.gnd(8,28)
    s.net(1,48,'GTR',3); s.wire((1,48),(2,48)); s.part('SW','S1',4,48,knob='Link channels',order=20,set=link); s.wire((6,48),(10,48)); s.R(names['leak'][1],8,52,'1M',1); s.wire((8,48),(8,50)); s.wire((8,54),(8,56)); s.gnd(8,56)
    for y,t,stops,rn,cn in ((20,v[1],names['s1'],names['rp'][0],names['c'][0]),(48,v[2],names['s2'],names['rp'][1],names['c'][1])):
        s.R(stops[0],13,y-2,'68k'); s.R(stops[1],13,y+2,'68k'); s.wire((10,y-2),(10,y+2)); s.wire((10,y-2),(11,y-2)); s.wire((10,y+2),(11,y+2)); s.wire((15,y-2),(16,y-2),(16,y+2),(15,y+2)); s.wire((16,y),(19,y))
        s.part('TRIODE',t,22,y,model=v[0]); s.R(rn,22,y-8,rp,1); s.wire((22,y-12),(22,y-10)); s.net(22,y-12,rail); s.wire((22,y-6),(22,y-3)); s.wire((22,y-4),(26,y-4)); s.C(cn,28,y-4,coupling[0 if y==20 else 1]); s.wire((30,y-4),(36,y-4),(36,y-2))
    if isinstance(ck[0],tuple):     # a cathode network for each channel
        for y,k in zip((23,51),ck): b=cathode_rc(s,22,y,*k); s.wire((22,b),(22,b+1)); s.gnd(22,b+1)
    else: b=cathode_rc(s,22,23,ck[0],ck[1],ck[2],ck[3]); s.wire((22,b),(22,b+1)); s.gnd(22,b+1); s.wire((22,25),(19,25)); s.net(19,25,'KV1',3); s.wire((22,51),(22,53)); s.net(22,53,'KV1',2)
    for y,(n,knob,o,st) in ((20,vol[0]),(48,vol[1])) if vol else (): s.part('POT',n,36,y,3,True,value=vol[2],taper='audio',mid='15',knob=knob,order=o,set=st); s.wire((36,y+2),(36,y+5)); s.gnd(36,y+5)

def fender_bias(s,x,rn,cn,v,volts):
    """half-wave negative supply, 15k and two 8 uF, 56k load; starts 9 to the right of x"""
    x+=9; s.net(x,64,'BIAS'); s.wire((x,64),(x,68)); s.R(rn[0],x,70,'56k',1); s.wire((x,72),(x,74)); s.gnd(x,74); s.wire((x,66),(x+8,66)); s.wire((x+5,66),(x+5,68)); s.C(cn[0],x+5,70,'8u',1); s.wire((x+5,72),(x+5,74)); s.gnd(x+5,74); s.R(rn[1],x+10,66,'15k'); s.wire((x+12,66),(x+18,66)); s.wire((x+15,66),(x+15,68)); s.C(cn[1],x+15,70,'8u',1); s.wire((x+15,72),(x+15,74)); s.gnd(x+15,74)
    s.part('D','D1',x+20,66,model='1N4007'); s.wire((x+22,66),(x+26,66),(x+26,68)); s.part('VAC',v,x+26,70,value=volts,rs='60',freq='60'); s.wire((x+26,72),(x+26,74)); s.gnd(x+26,74)
def presence_tail(s,r,rn,pot,cn,order,setting=4,c='0.1u',value='5k'):
    """under ltp(): tail resistor, then the presence pot with its cap; feedback joins between them at (31,78)"""
    s.R(rn,31,75,r,1); s.wire((31,77),(31,80)); s.part('POT',pot,31,82,3,True,value=value,taper='linear',knob='Presence',order=order,set=setting); s.wire((31,84),(31,87)); s.gnd(31,87); s.wire((33,82),(37,82),(37,83)); s.C(cn,37,85,c,1); s.wire((37,87),(37,88)); s.gnd(37,88)
def bright_mix(s,bright,r1,across,r2):
    """after two_channels(): treble cap over the first volume control, then both channels mixed through resistors into (55,20). Each is (name, value)"""
    s.wire((36,16),(41,16)); s.C(bright[0],41,18,bright[1],1); s.wire((38,20),(44,20)); s.R(r1[0],46,20,r1[1]); s.wire((44,20),(44,24)); s.C(across[0],46,24,across[1]); s.wire((48,24),(48,20)); s.wire((48,20),(55,20))
    s.wire((51,20),(51,23)); s.net(51,23,'MIX',2); s.wire((38,48),(42,48)); s.R(r2[0],44,48,r2[1]); s.wire((46,48),(49,48)); s.net(49,48,'MIX',1)
def winding_label(s): s.wire((12,54),(12,52)); s.net(12,52,'AC')     # one end of tube_psu()'s high-voltage winding
def winding_bias(s,x,load,r,feed,rn,cn,d,trim=None,c='8u'):
    """bias from the high-voltage winding (net AC): feed resistor, diode, c, r, c across the load; starts 9 to the right of x"""
    x+=9; s.net(x,64,'BIAS'); s.wire((x,64),(x,68)); s.R(load[1],x,70,load[0],1)
    if trim: s.wire((x,72),(x,73)); rheostat(s,trim[0],x,76,trim[1],'linear',set=trim[2]); s.wire((x,78),(x,80)); s.gnd(x,80)
    else: s.wire((x,72),(x,74)); s.gnd(x,74)
    s.wire((x,66),(x+8,66)); s.R(rn[0],x+10,66,r); s.wire((x+12,66),(x+18,66)); s.part('D',d,x+20,66,model='1N4007'); s.wire((x+22,66),(x+24,66)); s.R(rn[1],x+26,66,feed); s.wire((x+28,66),(x+30,66)); s.net(x+30,66,'AC',1)
    for n,X in zip(cn,(x+5,x+15)): s.wire((X,66),(X,68)); s.C(n,X,70,c,1); s.wire((X,72),(X,74)); s.gnd(X,74)
def simple_bias(s,x,load,c,filt,feed,d,v,volts,trim=None,**on):
    """half-wave bias from its own winding, with an optional second RC: (resistor name, value, cap name, value); starts 9 to the right of x"""
    x+=9; s.net(x,64,'BIAS'); s.wire((x,64),(x,68)); s.R(load[0],x,70,load[1],1)
    if trim: s.wire((x,72),(x,73)); rheostat(s,trim[0],x,76,trim[1],'linear',set=trim[2]); s.wire((x,78),(x,80)); s.gnd(x,80)
    else: s.wire((x,72),(x,74)); s.gnd(x,74)
    s.wire((x,66),(x+7,66))
    def cap(n,val,X): s.wire((X,66),(X,68)); s.C(n,X,70,val,1); s.wire((X,72),(X,74)); s.gnd(X,74)
    cap(*c,x+5)
    if filt: s.R(filt[0],x+9,66,filt[1]); s.wire((x+11,66),(x+16,66)); x+=9; cap(filt[2],filt[3],x+5)
    s.part('D',d,x+9,66,model='1N4007'); s.wire((x+11,66),(x+13,66)); s.R(feed[0],x+15,66,feed[1]); s.wire((x+17,66),(x+20,66),(x+20,68)); s.part('VAC',v,x+20,70,value=volts,rs='20',freq='60',**on); s.wire((x+20,72),(x+20,74)); s.gnd(x+20,74)
def pair(s,tubes,model,screen,ot,spk,fs,tap='HT1',screens='HT2',fb=78,stop=None):
    """two output tubes, no grid stoppers unless given (names, value), into a push-pull transformer; the upper tube drives P2, so its phase matches S1. tubes: (name, screen resistor)"""
    s.wire((76,42),(76,44)); s.wire((76,56),(76,60))
    for i,((v,rs),y) in enumerate(zip(tubes,(42,60))):
        if stop: s.wire((76,y),(79,y)); s.R(stop[0][i],81,y,stop[1]); s.wire((83,y),(87,y))
        else: s.wire((76,y),(87,y))
        s.part('PENTODE',v,90,y,model=model); s.wire((90,y+3),(90,y+4)); s.gnd(90,y+4)
        if screen: s.wire((93,y),(95,y)); s.R(rs,97,y,screen); s.wire((99,y),(102,y))
        else: s.wire((93,y),(102,y))
    s.wire((102,42),(102,63)); s.net(102,63,screens,2); s.wire((90,39),(90,38),(106,38),(106,45),(110,45)); s.wire((90,57),(90,55),(106,55),(106,51),(110,51)); s.part('OT','T2',112,48,2,True,**ot)
    s.wire((108,48),(110,48)); s.net(108,48,tap,3); s.part('SPK','LS1',126,48,2,True,**spk); s.wire((114,50),(120,50),(120,49),(124,49)); s.wire((114,46),(118,46),(118,47),(124,47)); s.wire((118,46),(118,42),(121,42),(121,43)); s.gnd(121,43)
    s.wire((120,50),(120,58),(124,58)); s.part('OUT','OUT1',126,58,fs=fs); s.wire((120,58),(120,fb),(60,fb))
def duo(s,tubes,model,stop,screen,ot,spk,fs,cathode='gnd',fb=None,screens='HT2'):
    """two output tubes with grid stoppers into a push-pull transformer. tubes: (name, stopper, screen resistor); cathode: 'gnd' or a net label; fb: height of a feedback wire back to x=60; screens: their supply"""
    s.wire((76,42),(76,44)); s.wire((76,56),(76,60))
    for y,(v,g,sc) in zip((42,60),tubes):
        s.wire((76,y),(78,y)); s.R(g,80,y,stop); s.wire((82,y),(87,y)); s.part('PENTODE',v,90,y,model=model); s.wire((90,y+3),(90,y+4)); s.gnd(90,y+4) if cathode=='gnd' else s.net(90,y+4,cathode,2)
        if screen: s.wire((93,y),(95,y)); s.R(sc,97,y,screen); s.wire((99,y),(102,y))
        else: s.wire((93,y),(102,y))
    s.wire((102,42),(102,63)); s.net(102,63,screens,2); s.wire((90,39),(90,38),(106,38),(106,45),(110,45)); s.wire((90,57),(90,55),(106,55),(106,51),(110,51)); s.part('OT','T2',112,48,2,True,**ot); s.wire((108,48),(110,48)); s.net(108,48,'HT1',3)
    s.part('SPK','LS1',126,48,2,True,**spk); s.wire((114,50),(120,50),(120,49),(124,49)); s.wire((114,46),(118,46),(118,47),(124,47)); s.wire((118,46),(118,42),(121,42),(121,43)); s.gnd(121,43); s.wire((120,50),(120,58),(124,58)); s.part('OUT','OUT1',126,58,fs=fs)
    if fb: s.wire((120,58),(120,fb),(60,fb))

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
s.part('PT','T1',8,52,value='325',rs='120/8.2',freq='60'); s.wire((10,49),(18,49),(18,46),(23,46),(23,48)) if False else None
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

# ---------------------------------------------------------------- Marshall 2203ZW: the 2203 above with 6550s, so every fix to it lands here too
s.variant('Marshall JCM800 2203 Zakk Wylde',"Zakk Wylde's 2002 signature head, the 2203ZW: a JCM800 2203 with four 6550s instead of EL34s, into a 4x12 with EVM12L speakers. The preamp is the plain 2203's; no verified preamp mod was found.\n\nDealers and owners describe it that way; no drawing was found. The bias parts are what technicians report for Marshall's 6550 amps for the USA: 150k feed resistors (R24, R25) and 15k instead of 27k (R30). The rest is Marshall's 1988 2203 drawing. The effects loop is left out.\n\nEstimated: transformers, choke, speaker internals, winding voltages and the bias setting (RV1). The knobs start at settings a forum lists for Wylde's rig, not confirmed. Wylde usually plays through an SD-1, which is on the Pedals page.",12,{
    **{v:{'model':'6550'} for v in ('V4','V5','V6','V7')},'R24':{'value':'150k'},'R25':{'value':'150k'},'R30':{'value':'15k'},'RV1':{'set':5},
    'LS1':dict(re='2.7',le='0.63m',fs='89',qms='7.1',qes='0.39'),'OUT1':{'fs':'72'},
    'VR1':{'set':10},'VR5':{'set':10},'VR4':{'set':5},'VR3':{'set':5},'VR6':{'set':2},'VR2':{'set':5}}).save('23 Marshall JCM800 2203 Zakk Wylde.solder',OUT)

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
x=tube_psu(s,'280','25/1.8','GZ34','V10',(('C39','32u'),('C40','32u')),('CH1','15','250'))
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
x=tube_psu(s,'315','12.5/0.8','GZ34','V8',(('C14','20u'),('C15','20u'),('C16','20u')),('L1','2.5','60'))
x=dropper(s,x,'R31','4.7k','C17','20u','P'); x=dropper(s,x,'R32','10k','C18','8u','W')
fender_bias(s,x,('R33','R34'),('C19','C20'),'V20','38.5')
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
def ab763_channel(s,v1,v2,n,knob,order,on,inp,bright=None,cm='0.047u',middle=True):
    """one preamp channel: input switch, gain stage, tone stack, volume, second stage. n: number of the first R, C and P. bright: (capacitor, switch) for the big amps, which also have a middle control unless middle is off. cm: middle capacitor"""
    R=lambda k: f'R{n+k}'; C=lambda k: f'C{n+k}'; P=lambda k: f'P{n+k}'
    s.net(1,20,'GTR',3); s.wire((1,20),(2,20)); s.part('SW',inp,4,20,knob='Normal channel',order=8,on=on,set='open' if on=='closed' else 'closed'); s.wire((6,20),(10,20)); s.R(R(0),8,24,'1M',1); s.wire((8,20),(8,22)); s.wire((8,26),(8,28)); s.gnd(8,28)
    s.R(R(1),13,18,'68k'); s.R(R(2),13,22,'68k'); s.wire((10,18),(10,22)); s.wire((10,18),(11,18)); s.wire((10,22),(11,22)); s.wire((15,18),(16,18),(16,22),(15,22)); s.wire((16,20),(19,20))
    s.part('TRIODE',v1,22,20,model='7025'); s.R(R(3),22,12,'100k',1); s.wire((22,8),(22,10)); s.wire((22,14),(22,17)); b=cathode_rc(s,22,23,'1.5k','25u',R(4),C(0)); s.wire((22,b),(22,b+1)); s.gnd(22,b+1)
    s.wire((22,16),(32,16),(32,18)); s.wire((32,16),(32,12),(36,12)); s.C(C(1),38,12,'250p'); s.R(R(5),32,20,'100k',1); s.wire((32,22),(36,22)); s.C(C(2),38,22,'0.1u'); s.wire((32,22),(32,30),(36,30)); s.C(C(3),38,30,cm)
    s.part('POT',P(0),44,16,3,True,value='250k',taper='audio',mid='15',knob=knob('treble'),order=order+1,set=6); s.wire((40,12),(44,12),(44,14)); s.wire((44,18),(44,24)); s.wire((40,22),(44,22))
    s.part('POT',P(1),44,26,3,True,value='250k',taper='audio',mid='15',knob=knob('bass'),order=order+2,set=4); s.wire((46,26),(46,23),(44,23)); s.wire((44,28),(44,32)); s.wire((40,30),(44,30))
    if bright and middle: rheostat(s,f'P{n+3}',44,34,'10k','audio',knob=knob('middle'),order=order+2.5,set=6)
    else: s.R(R(6),44,34,'6.8k',1)
    if bright: s.part('SW',bright[1],52,16,knob=knob('bright'),order=order+0.5,set='open'); s.C(bright[0],54,18,'120p',1)
    s.wire((44,36),(44,38)); s.gnd(44,38)
    s.part('POT',P(2),50,20,3,True,value='1M',taper='audio',mid='15',knob=knob('volume'),order=order,set=4); s.wire((46,16),(50,16),(50,18)); s.wire((50,22),(50,25)); s.gnd(50,25); s.wire((52,20),(57,20))
    s.part('TRIODE',v2,60,20,model='7025'); s.R(R(7),60,12,'100k',1); s.wire((60,8),(60,10)); s.wire((60,14),(60,17)); s.wire((22,8),(60,8)); s.net(40,8,'D'); s.wire((60,16),(65,16))
def ab763_preamp(s,bright=(None,None),cm='0.047u',middle=True):
    """both channels, spring reverb and tremolo, everything ahead of the phase inverter (MIX). middle: the Normal channel has a middle control"""
    s.part('IN','J1',4,4,rs='1k'); s.wire((6,4),(9,4)); s.net(9,4,'GTR',1)
    ab763_channel(s,'V1A','V1B',1,lambda k:'Normal '+k,9,'closed','S1',bright[0],cm,middle); s.wire((60,23),(60,26)); s.net(60,26,'KA',2)
    s.C('C5',67,16,'0.047u'); s.wire((69,16),(71,16)); s.R('R9',73,16,'220k'); s.wire((75,16),(77,16)); s.net(77,16,'MIX',1)
    # Vibrato channel, and the stage that adds the reverb
    s.dy=42
    ab763_channel(s,'V2A','V2B',11,str.capitalize,1,'open','S2',bright[1],cm)
    if not bright[1]: s.C('C15',54,18,'47p',1); s.wire((50,16),(54,16))
    b=cathode_rc(s,60,23,'820','25u','R19','C16'); s.wire((60,b),(60,b+1)); s.gnd(60,b+1); s.wire((60,25),(57,25)); s.net(57,25,'KA',3)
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
ab763_preamp(s)
# Phase inverter and output stage
s.dx=0; s.dy=48
ltp(s,'MIX','C',('V6A','V6B'),'0.001u','82k','100k','470',('C50','R60','R61','R62','R63','R64'),model='12AT7'); s.R('R65',31,75,'22k',1); s.wire((31,77),(31,81)); s.R('R66',31,83,'47',1); s.wire((31,85),(31,87)); s.gnd(31,87); s.C('C51',52,70,'0.1u',1); s.wire((52,72),(52,79)); s.wire((31,79),(56,79)); s.R('R67',58,79,'820')
grids(s,'0.1u',('C52','C53'),('R68','R69'),'BIAS')
duo(s,(('V7','R70','R72'),('V8','R71','R73')),'6V6GT','1.5k','470',dict(zp='6.6k',zs='8',lp='12',ll='18m',rp='250',rs='0.5',cp='450p',watts='22',fsat='65'),dict(re='6.4',le='0.6m',fs='95',qms='8',qes='1.1'),'28',fb=79)
# Supplies
s.dy=90
x=tube_psu(s,'332','61/3.26','GZ34','V9',(('C60','16u'),('C61','16u'),('C62','16u')),('L1','4','100')); x=dropper(s,x,'R80','10k','C63','16u','C'); x=dropper(s,x,'R81','10k','C64','16u','D')
x+=22; s.net(x,64,'NEG'); s.wire((x,64),(x,66),(x,68)); s.C('C65',x,70,'25u',1); s.wire((x,72),(x,74)); s.gnd(x,74); s.wire((x-9,68),(x-9,66),(x,66),(x+3,66)); s.part('POT','RV2',x-9,70,3,True,value='10k',taper='linear',set='3.6'); s.wire((x-7,70),(x-5,70)); s.net(x-5,70,'BIAS',1); s.wire((x-9,72),(x-9,74)); s.R('R82',x-9,76,'10k',1); s.wire((x-9,78),(x-9,80)); s.gnd(x-9,80)
s.part('D','D1',x+5,66,model='1N4007'); s.wire((x+7,66),(x+9,66)); s.R('R83',x+11,66,'470'); s.wire((x+13,66),(x+17,66),(x+17,68)); s.part('VAC','V20',x+17,70,value='44.4',rs='30',freq='60'); s.wire((x+17,72),(x+17,74)); s.gnd(x+17,74)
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
s.part('PT','T1',8,52,value='284',rs='85/7.1',freq='60'); s.wire((10,49),(12,49),(12,44),(21,44),(21,47)); s.wire((10,55),(14,55),(14,45),(23,45),(23,47)); s.wire((10,52),(12,52)); s.gnd(12,52)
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
s=S('Mesa Boogie Mark IIC+','The 1984-85 100 W head with graphic EQ and no reverb. Lead switches in the extra gain channel (V3B, V4A) between the first two stages and the third, as the optocouplers in the amp do. All five EQ sliders are flat at 5; the starting setting is the usual V shape.\n\nMesa\'s factory drawing is reported to have errors, so the values are from owners\' schematics traced from real amps ("Mark IIC+ Schematic FINAL", boogieforum.com). Where it lists several, this uses the RP10A board and the 100 W parts: 91k at R9, 5.6k supply droppers, 20 pF at C10, no C27. Other amps have 1k droppers.\n\nThe rest of the pull switches are on the schematic with no panel name, because the panel holds 16 controls: S1 bass shift, LDR1 treble shift, S2 Volume 1 bright, S4 lead bright. Click one to close it, or give it a panel name.\n\nSimplified: the EQ\'s three-transistor amplifier is one op-amp (U1) on the same supply, the rectifier is drawn as a full-wave pair instead of a bridge, and the optocouplers are plain switches.\n\nNot on the drawing, so estimated: transformer, choke and speaker internals, winding voltages (T1, V21, V22), bias resistor R98 (set for the drawing\'s -52 V), EQ slider value and coil resistances, transistor types and pot tapers.',2,split=('C66','R85'))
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
s.part('OPAMP','U1',158,19,vcc='45',vee='0',mains='follows',tweak='gain=5000 gbw=10e6 slew=5e6 drop=0.5 rout=100'); s.wire((161,19),(168,19),(168,25)); s.wire((155,20),(153,20),(153,29)); s.net(153,29,'EQ-',2); s.wire((153,25),(156,25)); s.R('R48',158,25,'3.32k'); s.wire((160,25),(168,25)); s.wire((153,28),(156,28)); s.C('C47',158,28,'10p'); s.wire((160,28),(162,28),(162,25)); shunt(s,168,25,('R','R49','3.32k')); s.wire((168,20),(176,20))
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
s.part('PT','T1',10,98,value='345',rs='12.5/0.8',freq='60'); s.wire((12,95),(14,95),(14,90),(21,90),(21,93)); s.wire((12,101),(16,101),(16,91),(23,91),(23,93)); s.wire((12,98),(14,98)); s.gnd(14,98); s.part('RECT','D8',22,96,model='Silicon'); s.wire((22,99),(22,102),(28,102),(28,94))
s.wire((28,94),(52,94)); s.net(46,91,'HT1'); s.wire((46,91),(46,94)); s.wire((36,94),(36,95)); s.wire((41,94),(41,95)); s.C('C81',36,97,'220u',1); s.R('R82',41,97,'150k',1); s.wire((36,99),(36,103)); s.wire((41,99),(41,103)); s.wire((36,101),(41,101)); s.C('C83',36,105,'220u',1); s.R('R83',41,105,'150k',1); s.wire((36,107),(36,109),(41,109),(41,107)); s.gnd(36,109)
s.part('L','CH1',54,94,value='4',r='100'); s.wire((56,94),(65,94)); s.R('R84',67,94,'5.6k'); s.wire((69,94),(78,94)); s.R('R85',80,94,'5.6k'); s.wire((82,94),(91,94)); s.R('R86',93,94,'1k'); s.wire((95,94),(102,94))
for n,x,l in (('C84',61,'HT2'),('C85',74,'C'),('C86',87,'D'),('C87',100,'D+')): s.wire((x,91),(x,94)); s.wire((x,94),(x,98)); s.net(x,91,l); s.C(n,x,100,'30u',1); s.wire((x,102),(x,104)); s.gnd(x,104)
s.part('VAC','V21',114,116,value='45.4',rs='4',freq='60'); s.wire((114,118),(114,120)); s.gnd(114,120); s.wire((114,114),(114,112),(118,112)); s.part('VDC','V22',120,100,value='45',rs='690',mains='follows'); s.net(120,91,'F'); s.wire((120,91),(120,98)); s.wire((120,95),(127,95),(127,98)); s.C('C96',127,100,'220u',1); s.wire((120,102),(120,103),(127,103),(127,102)); s.gnd(120,103)
s.part('D','D6',120,112,2,model='1N4007'); s.wire((122,112),(124,112)); s.R('R94',126,112,'470'); s.wire((128,112),(136,112)); s.R('R97',138,112,'10k'); s.wire((140,112),(152,112)); shunt(s,132,112,('C','C97','47u')); s.wire((144,112),(148,112)); shunt(s,144,112,('C','C98','47u'),('R','R98','75k')); s.net(152,112,'BIAS',1)
s.save('11 Mesa Boogie Mark IIC+.solder',OUT)

# ---------------------------------------------------------------- Soldano SLO-100
s=S('Soldano SLO-100','The Super Lead Overdrive, 100 W head: Normal and Overdrive channels that share the first stage, the last preamp stages and the tone controls, each with its own gain and master. Four 6L6GCs.\n\nOverdrive on is the lead channel: four gain stages, the third biased very cold (39k at R9). Off is the Normal channel, where Crunch takes out the extra attenuator and Bright adds C7. Bright and Crunch do nothing in Overdrive, except for a little of the Normal channel leaking through as it does in the amp.\n\nEvery component value is from Rob Robinette\'s SLO-100/50 schematic V1.6 (robrobinette.com), using its 100 W values. It is a redrawing by an amp builder, not a Soldano factory drawing. The live readings should land near its voltages: plates 497 V, screens 495 V, B+3 378 V, B+4 350 V, B+5 359 V. B+4 and B+5 come out about 10 V the other way round.\n\nDepth is the later addition that the drawing marks optional; at 0 it is out of the circuit. The drawing also notes production changes: R20 was 2.2k at first, and C14 was added later.\n\nSimplified: the four optocouplers that switch channels are plain switches (LDR1 to LDR4), the effects loop has nothing plugged in, and the pairs of rectifier diodes are drawn as one.\n\nNot on the drawing, so estimated: transformer, choke and speaker internals (T1\'s voltage is set to give the 497 V), and the setting of the bias trimmer RV1, which gives -57 V. The part numbers are this file\'s own. The feedback comes off the 4 ohm tap, so the 16 ohm 4x12 is drawn at its 4 ohm equivalent, which loads the tubes identically.',2)
# shared first stage, then the overdrive channel
s.part('IN','J1',4,20,rs='1k'); s.wire((6,20),(11,20)); shunt(s,9,20,('R','R1','1M')); s.R('R2',13,20,'68k'); s.wire((15,20),(19,20))
def gain_stage(s,x,y,t,rn,rp,rail):
    s.part('TRIODE',t,x,y,model='12AX7'); s.R(rn,x,y-8,rp,1); s.net(x,y-12,rail); s.wire((x,y-12),(x,y-10)); s.wire((x,y-6),(x,y-3))
gain_stage(s,22,20,'V1B','R3','220k','B+5'); b=cathode_rc(s,22,23,'1.8k','1u','R4','C1'); s.wire((22,b),(22,b+1)); s.gnd(22,b+1)
s.wire((22,16),(27,16)); s.C('C2',29,16,'0.02u'); s.wire((31,16),(34,16),(38,16)); s.net(34,12,'NORMAL IN'); s.wire((34,12),(34,16)); s.R('R5',40,16,'470k'); s.wire((38,16),(38,12)); s.C('C3',40,12,'0.002u'); s.wire((42,12),(42,16))
s.wire((42,16),(46,16),(46,18)); s.part('POT','P2',46,20,3,True,value='500k',taper='linear',knob='OD Gain',order=2,set=6); s.wire((46,22),(46,25)); s.gnd(46,25); s.wire((46,16),(51,16)); s.C('C4',51,18,'0.001u',1); s.wire((48,20),(51,20),(54,20)); s.R('R6',56,20,'470k'); s.wire((58,20),(61,20))
gain_stage(s,64,20,'V2A','R7','100k','B+4'); b=cathode_rc(s,64,23,'1.8k','1u','R8','C5'); s.wire((64,b),(64,b+1)); s.gnd(64,b+1)
s.wire((64,16),(70,16)); s.C('C6',72,16,'0.02u'); s.wire((74,16),(76,16)); s.R('R10',78,16,'470k'); s.wire((80,16),(84,16),(84,20),(88,20),(93,20)); shunt(s,84,20,('R','R11','1M')); s.wire((88,20),(88,22)); s.part('SW','LDR1',88,24,1,knob='Overdrive',order=10,set='open',on='open'); s.wire((88,26),(88,28)); s.gnd(88,28)
gain_stage(s,96,20,'V2B','R12','100k','B+4'); s.wire((96,9),(101,9),(101,10)); s.C('C8',101,12,'0.001u',1); s.wire((101,14),(101,15),(96,15)); s.wire((96,23),(96,25)); shunt(s,96,25,('R','R9','39k'))
s.wire((96,16),(106,16)); s.C('C9',108,16,'0.02u'); s.wire((110,16),(113,16),(118,16)); shunt(s,113,16,('R','R13','2.2M')); s.part('SW','LDR2',120,16,knob='Overdrive',order=10,set='closed')
s.wire((122,16),(126,16),(130,16)); s.net(126,12,'NORMAL OUT'); s.wire((126,12),(126,16)); shunt(s,126,16,('R','R14','330k')); s.R('R15',132,16,'220k'); s.wire((134,16),(136,16),(136,20),(139,20))
follower(s,142,'V3B','V3A','220k','1.8k','100k','B+3',('R16','R17','R18'),bypass=('C10','1u'),foot=('R20','1k')); s.wire((152,30),(156,30)); s.C('C11',158,30,'1u'); s.wire((160,30),(164,30)); s.net(164,30,'LOOP',1)
# normal channel
s.dy=46
s.net(4,20,'NORMAL IN',3); s.wire((4,20),(10,20)); s.R('R21',12,20,'470k'); s.wire((10,20),(10,16)); s.part('SW','S1A',12,16,knob='Crunch',order=11,set='open'); s.wire((14,16),(14,20)); s.wire((14,20),(17,20),(22,20)); s.R('R22',24,20,'470k')
s.wire((17,20),(17,14),(18,14)); s.part('SW','S2',20,14,knob='Bright',order=12,set='open'); s.wire((22,14),(24,14)); s.C('C7',26,14,'470p'); s.wire((28,14),(30,14),(30,20)); s.wire((26,20),(30,20),(33,20),(39,20),(39,22))
s.wire((33,20),(33,22)); s.part('SW','S1B',33,24,1,knob='Crunch',order=11,set='closed',on='open'); s.wire((33,26),(33,28)); s.R('R23',33,30,'39k',1); s.wire((33,32),(33,34)); s.gnd(33,34)
s.part('POT','P1',39,24,3,True,value='500k',taper='linear',knob='Normal Gain',order=1,set=6); s.wire((39,26),(39,29)); s.gnd(39,29); s.wire((41,24),(47,24))
gain_stage(s,50,24,'V1A','R24','100k','B+5'); s.wire((50,27),(50,29)); shunt(s,50,29,('R','R25','2.2k'))
s.wire((50,20),(56,20)); s.C('C12',58,20,'0.02u'); s.wire((60,20),(64,20)); s.R('R26',66,20,'2.2M'); s.wire((64,20),(64,16)); s.C('C13',66,16,'120p'); s.wire((68,16),(68,20)); s.wire((68,20),(74,20)); s.net(74,20,'NORMAL OUT',1)
# effects return, tone controls and the two masters
s.net(84,20,'LOOP',3); s.wire((84,20),(90,20),(99,20)); shunt(s,90,20,('R','R27','1M'))
follower(s,102,'V4B','V4A','220k','2.2k','100k','B+3',('R28','R29','R30'),bypass=('C14','25u'))
tmb(s,119,('470p','47k','0.02u','0.02u','250k','1M','25k'),('C15','R31','C16','C17','P3','P4','P5'),(5,3,4),19)
s.wire((138,16),(143,16),(143,18)); s.part('POT','P7',143,20,3,True,value='1M',taper='audio',mid='15',knob='OD Master',order=7,set=4); s.wire((143,22),(143,25)); s.gnd(143,25); s.wire((145,20),(147,20)); s.part('SW','LDR3',149,20,knob='Overdrive',order=10,set='closed')
s.wire((138,16),(138,30),(143,30)); s.part('POT','P6',143,32,3,True,value='1M',taper='audio',mid='15',knob='Normal Master',order=6,set=5); s.wire((143,34),(143,37)); s.gnd(143,37); s.wire((145,32),(147,32)); s.part('SW','LDR4',149,32,knob='Overdrive',order=10,set='open',on='open')
s.wire((151,32),(154,32),(154,20)); s.wire((151,20),(154,20),(158,20)); s.net(158,20,'PI IN',1)
# phase inverter and output stage
s.dy=60
ltp(s,'PI IN','B+3',('V5B','V5A'),'0.02u','82k','100k','470',('C18','R32','R33','R34','R35','R36'))
s.R('R37',31,75,'10k',1); s.wire((31,77),(31,80)); s.R('R38',31,82,'4.7k',1); s.wire((31,84),(31,86)); s.gnd(31,86); s.C('C19',52,70,'0.1u',1); s.wire((52,72),(52,78)); s.wire((31,78),(56,78)); s.R('R39',58,78,'39k')
s.wire((31,78),(24,78)); s.C('C20',22,78,'0.1u'); s.wire((20,78),(14,78),(14,80)); s.part('POT','P8',14,82,3,True,value='25k',taper='linear',knob='Presence',order=8,set=4); s.wire((16,82),(16,85),(14,85)); s.wire((14,84),(14,87)); s.gnd(14,87)
s.wire((60,78),(62,78)); s.C('C21',64,78,'0.1u'); s.wire((66,78),(69,78),(70,78)); s.part('POT','P9',72,78,value='1M',taper='audio',mid='15',knob='Depth',order=9,set=3); s.wire((72,80),(69,80),(69,78)); s.wire((70,78),(70,74)); s.C('C22',72,74,'0.0047u'); s.wire((74,74),(74,78)); s.wire((74,78),(120,78),(120,58))
grids(s,'0.047u',('C23','C24'),('R40','R41'),'BIAS'); s.wire((62,44),(62,48)); s.C('C25',62,50,'47p',1); s.wire((62,52),(62,56))
quad(s,(('V6','R42','R46'),('V8','R43','R47'),('V7','R44','R48'),('V9','R45','R49')),'6L6GC','2.2k','470',dict(zp='2.2k',zs='4',lp='9',ll='6m',rp='40',rs='0.06',cp='900p',watts='100',fsat='50'),dict(re='3.23',le='0.3m',fs='110',qms='6',qes='1.1'),'45')
# supplies
s.dy=70
s.part('PT','T1',10,98,value='368',rs='12.5/0.8',freq='60'); s.wire((12,95),(14,95),(14,90),(21,90),(21,93)); s.wire((12,101),(16,101),(16,91),(23,91),(23,93)); s.wire((12,98),(14,98)); s.gnd(14,98); s.part('RECT','D1',22,96,model='Silicon'); s.wire((22,99),(22,102),(28,102),(28,94))
s.wire((28,94),(52,94)); s.net(32,91,'HT1'); s.wire((32,91),(32,94))
for x,k,n,v in ((36,'C',('C26','C27'),'200u'),(41,'C',('C28','C29'),'200u'),(46,'R',('R50','R51'),'220k')): s.wire((x,94),(x,95)); getattr(s,k)(n[0],x,97,v,1); s.wire((x,99),(x,101),(x,103)); getattr(s,k)(n[1],x,105,v,1); s.wire((x,107),(x,109))
s.wire((36,101),(41,101),(46,101)); s.wire((36,109),(41,109),(46,109)); s.gnd(36,109)
s.part('L','L1',54,94,value='10',r='100'); s.wire((56,94),(61,94),(65,94)); s.net(61,91,'HT2'); s.wire((61,91),(61,94),(61,95)); s.C('C30',61,97,'200u',1); s.wire((61,99),(61,103)); s.C('C31',61,105,'200u',1); s.wire((61,107),(61,109)); s.gnd(61,109)
s.R('R52',67,94,'10k'); s.wire((69,94),(78,94)); s.R('R53',80,94,'15k'); s.wire((82,94),(87,94)); s.net(96,94,'B+3',3); s.wire((96,94),(98,94)); s.R('R54',100,94,'15k'); s.wire((102,94),(107,94))
for n,x,l,v in (('C32',74,'B+3','40u'),('C33',87,'B+4','10u'),('C34',107,'B+5','10u')): s.wire((x,91),(x,94)); s.wire((x,94),(x,98)); s.net(x,91,l); s.C(n,x,100,v,1); s.wire((x,102),(x,104)); s.gnd(x,104)
s.part('VAC','V21',118,98,value='50.8',rs='4',freq='60'); s.wire((118,100),(118,102)); s.gnd(118,102); s.wire((118,96),(118,94),(122,94)); s.part('D','D2',124,94,2,model='1N4007'); s.wire((126,94),(130,94),(134,94)); shunt(s,130,94,('C','C35','10u')); s.R('R55',136,94,'15k'); s.wire((138,94),(142,94),(147,94),(152,94)); shunt(s,142,94,('C','C36','10u'))
s.wire((147,94),(147,96)); s.R('R56',147,98,'56k',1); s.wire((147,100),(147,103)); rheostat(s,'RV1',147,106,'25k','linear',set=5); s.wire((147,108),(147,110)); s.gnd(147,110); s.net(152,94,'BIAS',1)
s.save('12 Soldano SLO-100.solder',OUT)

# ---------------------------------------------------------------- Fender Bassman 5F6-A
s=S('Fender Bassman 5F6-A','The 1958-60 tweed Bassman, a bass amp that guitarists took over and the circuit Marshall started from: 12AY7 input, cathode-follower tone stack with a middle control, long-tailed-pair phase inverter, two 5881s, GZ34, four 10-inch speakers. Link channels sends the guitar into both channels, like jumpering the inputs.\n\nComponent values are from Fender\'s 5F6-A schematic. Factory test voltages: B+ 432 V, screens 430 V, phase inverter supply 385 V, preamp supply 325 V, first stage plates 150 V, second stage plate and follower 180 V, phase inverter plates 235 and 230 V, bias -48 V; Fender allows +/-20%.\n\nNot on the drawing, so estimated: transformer and choke internals, and the bias tap voltage (V20, drawn as its own winding on the same transformer; in the amp it is a tap on the high-voltage winding). The four speakers are drawn as one 2 ohm load with the data of a Jensen 10-inch.',7)
two_channels(s,('12AY7','V1A','V1B'),'100k',('820','250u','R3','C1'),dict(leak=('R1','R2'),s1=('R4','R5'),s2=('R6','R7'),rp=('R8','R9'),c=('C2','C3')),(('P1','Bright',2,6),('P2','Normal',1,4),'1M'),('0.02u','0.02u'),'W')
s.wire((36,16),(41,16)); s.C('C4',41,18,'100p',1); s.wire((38,20),(44,20)); s.R('R10',46,20,'270k'); s.wire((48,20),(55,20)); s.wire((51,20),(51,23)); s.net(51,23,'MIX',2); s.wire((38,48),(42,48)); s.R('R11',44,48,'270k'); s.wire((46,48),(49,48)); s.net(49,48,'MIX',1)
follower(s,58,'V2A','V2B','100k','820','100k','W',('R12','R13','R14'))
tmb(s,75,('250p','56k','0.02u','0.02u','250k','1M','25k'),('C5','R15','C6','C7','P3','P4','P5'),(3,4,5),17); s.net(92,16,'Y',1)
s.dy=22
ltp(s,'Y','P',('V3A','V3B'),'0.02u','82k','100k','470',('C8','R16','R17','R18','R19','R20')); presence_tail(s,'10k','R21','P6','C9',6)
s.C('C10',52,70,'0.1u',1); s.wire((52,72),(52,78)); s.wire((31,78),(56,78)); s.R('R22',58,78,'27k'); s.wire((33,56),(34,56)); s.C('C11',36,56,'47p'); s.wire((38,56),(40,56))
grids(s,'0.1u',('C12','C13'),('R23','R24'),'BIAS')
pair(s,(('V4','R25'),('V5','R26')),'5881','470',dict(zp='4k',zs='2',lp='12',ll='10m',rp='100',rs='0.08',cp='600p',watts='45',fsat='50'),dict(re='1.67',le='0.13m',fs='97',qms='9',qes='1.76'),'17')
s.dy=50
x=tube_psu(s,'330','33/2.2','GZ34','V6',(('C14','20u'),('C15','20u'),('C16','20u')),('L1','4','90'))
x=dropper(s,x,'R27','4.7k','C17','20u','P'); x=dropper(s,x,'R28','10k','C18','8u','W')
fender_bias(s,x,('R29','R30'),('C19','C20'),'V20','44.5')
s.save('13 Fender Bassman 5F6-A.solder',OUT)

# ---------------------------------------------------------------- Marshall JTM45
s=S('Marshall JTM45','The first Marshall, 1962-66: the Bassman circuit with British parts. An ECC83 instead of the 12AY7 gives it more gain, and two KT66s and a GZ34 give it soft, warm breakup. Link channels sends the guitar into both channels, like jumpering the inputs.\n\nComponent values are from Marshall\'s "JTM 45 basic schematic for trem amps" (types 1961, 1962 and 1987/T); the tremolo stage is left out, which makes it the plain JTM45. Voltages on that drawing: 450 V at the rectifier, 440 V after the choke, 380 V for the phase inverter, 310 V for the preamp, first stage plates 220 V, second stage plate and follower 190 V, phase inverter plates 250 V. The drawing\'s bias reading (10.5 V) is far too low for KT66s at 440 V, so it isn\'t used: here the bias follows from the drawn parts.\n\nThe capacitor across the treble channel\'s 270k is hard to read on the drawing and taken as 560 pF. Not on the drawing, so estimated: transformer, choke and speaker internals. Real amps used several output transformers; this is a 6.6k one on its 16 ohm tap.',2)
two_channels(s,('12AX7','V1A','V1B'),'100k',('820','250u','R3','C1'),dict(leak=('R1','R2'),s1=('R4','R5'),s2=('R6','R7'),rp=('R8','R9'),c=('C2','C3')),(('VR1','High treble',5,6),('VR2','Normal',6,4),'1M'),('0.02u','0.02u'),'W')
bright_mix(s,('C4','100p'),('R10','270k'),('C5','560p'),('R11','270k'))
follower(s,58,'V2A','V2B','100k','820','100k','W',('R12','R13','R14'))
tmb(s,75,('270p','56k','0.02u','0.02u','250k','1M','25k'),('C6','R15','C7','C8','VR3','VR4','VR5'),(4,2,3),17); s.net(92,16,'Y',1)
s.dy=22
ltp(s,'Y','P',('V3A','V3B'),'0.02u','82k','100k','470',('C9','R16','R17','R18','R19','R20')); presence_tail(s,'10k','R21','VR6','C10',1)
s.C('C11',52,70,'0.1u',1); s.wire((52,72),(52,78)); s.wire((31,78),(56,78)); s.R('R22',58,78,'27k'); s.wire((33,56),(34,56)); s.C('C12',36,56,'47p'); s.wire((38,56),(40,56))
grids(s,'0.1u',('C13','C14'),('R23','R24'),'BIAS')
pair(s,(('V4','R25'),('V5','R26')),'KT66','470',dict(zp='6.6k',zs='16',lp='15',ll='15m',rp='180',rs='0.7',cp='500p',watts='35',fsat='55'),dict(re='12.8',le='1.1m',fs='75',qms='8',qes='0.9'),'48',tap='HT2',screens='G2')
s.dy=50
x=tube_psu(s,'360','65/1.75','GZ34','V6',(('C15','32u'),('C16','32u')),('L1','20','100')); winding_label(s)
s.wire((x,66),(x,62),(x+3,62)); s.R('R27',x+5,62,'1k'); s.wire((x+7,62),(x+7,60)); s.net(x+7,60,'G2')
x=dropper(s,x,'R28','8.2k','C17','16u','P'); x=dropper(s,x,'R29','10k','C18','16u','W')
winding_bias(s,x,('56k','R30'),'15k','150k',('R31','R32'),('C19','C20'),'D1')
s.save('14 Marshall JTM45.solder',OUT)

# ---------------------------------------------------------------- Marshall 1987
s=S('Marshall 1987 50 W Plexi','The 50 W Super Lead with two EL34s and a solid-state rectifier: late-60s Plexi lead circuit. It breaks up earlier than the 100 W 1959. The treble channel has its own bright cathode network, a small coupling capacitor and a big treble bypass on the volume control. Link channels sends the guitar into both channels, like jumpering the inputs.\n\nComponent values are from the Unicord drawing 70-19-11 of the 1987, July 1970. Marshall changed values often in 1967-70, and earlier Plexis with a shared cathode and 0.022 uF in both channels are darker: change C2 and C4 to hear that. The drawing gives no voltages. The supply is set for about 455 V, which puts the phase inverter supply near the 320 V and the second stage near the 275 V that a published analysis of the amp uses.\n\nNot on the drawing, so estimated: transformer, choke and speaker internals and the bias trimmer setting (RV1). The two rectifier diodes are drawn as one full-wave part.',2)
two_channels(s,('12AX7','V1A','V1B'),'100k',(('2.7k','0.68u','R3','C1'),('820','320u','R33','C21')),dict(leak=('R1','R2'),s1=('R4','R5'),s2=('R6','R7'),rp=('R8','R9'),c=('C2','C3')),(('VR1','High treble',5,5),('VR2','Normal',6,3),'1M'),('0.0022u','0.022u'),'W')
bright_mix(s,('C4','0.005u'),('R10','470k'),('C5','500p'),('R11','470k'))
follower(s,58,'V2A','V2B','100k','820','100k','X',('R12','R13','R14')); s.wire((58,26),(62,26)); s.C('C22',62,28,'0.68u',1); s.wire((62,30),(58,30))
tmb(s,75,('500p','33k','0.022u','0.022u','250k','1M','25k'),('C6','R15','C7','C8','VR3','VR4','VR5'),(4,2,3),17); s.net(92,16,'Y',1)
s.dy=22
ltp(s,'Y','P',('V3A','V3B'),'0.022u','82k','100k','470',('C9','R16','R17','R18','R19','R20')); presence_tail(s,'10k','R21','VR6','C10',1)
s.C('C11',52,70,'0.1u',1); s.wire((52,72),(52,78)); s.wire((31,78),(56,78)); s.R('R22',58,78,'47k'); s.wire((33,56),(34,56)); s.C('C12',36,56,'47p'); s.wire((38,56),(40,56))
grids(s,'0.022u',('C13','C14'),('R23','R24'),'BIAS')
pair(s,(('V4',None),('V5',None)),'EL34',None,dict(zp='3.4k',zs='8',lp='12',ll='9m',rp='70',rs='0.2',cp='700p',watts='50',fsat='55'),dict(re='6.46',le='0.6m',fs='110',qms='6',qes='1.1'),'44')
s.dy=50
x=tube_psu(s,'349','40/2.33','Silicon','D2',(('C15','50u'),('C23','50u'),('C16','50u')),('L1','4','100')); winding_label(s)
x=dropper(s,x,'R27','20k','C17','50u','P'); x=dropper(s,x,'R28','10k','C18','50u','X'); x=dropper(s,x,'R29','10k','C24','50u','W')
winding_bias(s,x,('47k','R30'),'15k','220k',('R31','R32'),('C19','C20'),'D1',trim=('RV1','25k',10))
s.save('15 Marshall 1987 50 W Plexi.solder',OUT)

# ---------------------------------------------------------------- Hiwatt DR103
s=S('Hiwatt DR103','The Custom Hiwatt 100: a loud amp that stays clean for a long way, then turns hard and tight. Both channels are always mixed by their own half of V2, the tone stack is Hiwatt\'s own, and after the master volume there is one more gain stage before the phase inverter. V3B is a cathode follower that carries no signal: it only sets the phase inverter\'s grid voltage. Link channels sends the guitar into both channels, like jumpering the inputs.\n\nComponent values are from Hiwatt\'s own DR103 drawings: preamp issue 4 (1995, serial numbers from AB0309), output stage issue 1 and power supply issue 3 (1994). That is the later four-ECC83 circuit, not an early-70s one. Voltages on them: first stage plates 160 V, second stage plate 140 V, bias -38 V.\n\nThe drawing doesn\'t show the parts at the input jacks, so the 1M and 68k resistors there are the usual ones, not Hiwatt\'s. The transformer\'s 350 V high-voltage winding and 1750 ohm output primary are the figures collected at hiwatt.org. Other transformer and speaker internals and the bias winding voltage (V21) are estimated. The bias is set to about -42 V: at the drawing\'s -38 V these EL34s idle above their 25 W rating and the amp starts to motorboat. Series pairs of supply capacitors are drawn as one, and the bridge rectifier as a full-wave part.',2)
two_channels(s,('12AX7','V1B','V1A'),'220k',('1.5k','100u','R3','C1'),dict(leak=('R1','R2'),s1=('R4','R5'),s2=('R6','R7'),rp=('R8','R9'),c=('C2','C3')),(('VR1','Brilliant',2,4),('VR2','Normal',1,5),'470k'),('1000p','0.022u'),'D',link='closed')
s.wire((38,20),(47,20)); s.wire((38,48),(47,48))
s.part('TRIODE','V2B',50,20,model='12AX7'); s.R('R10',50,12,'100k',1); s.net(50,8,'C'); s.wire((50,8),(50,10)); s.wire((50,14),(50,17)); s.wire((50,23),(50,25),(54,25)); shunt(s,50,25,('R','R11','1k'),('C','C4','0.047u'))
s.part('TRIODE','V2A',50,48,model='12AX7'); s.net(50,43,'P2'); s.wire((50,43),(50,45)); s.wire((50,51),(50,53)); shunt(s,50,53,('R','R12','1k'))
s.wire((50,16),(60,16)); s.wire((54,14),(54,16)); s.net(54,14,'P2')
# tone stack
s.C('C5',62,16,'1000p'); s.wire((64,16),(66,16)); s.C('C6',68,16,'220p'); s.wire((70,16),(74,16),(74,18)); s.part('POT','VR3',74,20,3,True,value='220k',taper='linear',knob='Treble',order=5,set=6); s.wire((74,22),(74,23),(64,23)); s.wire((64,16),(64,18)); s.R('R13',64,20,'220k',1); s.wire((64,22),(64,24)); s.R('R14',64,26,'22k',1); s.wire((64,28),(64,29))
rheostat(s,'VR4',64,32,'100k','linear',knob='Middle',order=4,set=6); s.wire((64,29),(69,29),(69,30)); s.C('C7',69,32,'1000p',1); s.wire((69,34),(69,35),(64,35)); s.wire((64,34),(64,36)); rheostat(s,'VR5',64,39,'470k','audio',knob='Bass',order=3,set=5); s.wire((64,41),(64,44)); s.gnd(64,44)
s.wire((58,16),(58,18)); s.R('R15',58,20,'100k',1); s.wire((58,22),(58,42),(59,42)); s.wire((58,35),(59,35)); s.C('C8',61,35,'0.047u'); s.wire((63,35),(64,35)); s.C('C9',61,42,'0.047u'); s.wire((63,42),(64,42))
s.wire((76,20),(78,20)); s.R('R16',80,20,'22k'); s.wire((82,20),(86,20),(86,21)); s.part('POT','VR6',86,23,3,True,value='220k',taper='linear',knob='Master',order=6,set=7); s.wire((86,25),(86,27)); s.gnd(86,27); s.wire((88,23),(93,23))
s.part('TRIODE','V3A',96,23,model='12AX7'); s.R('R17',96,14,'100k',1); s.net(96,10,'D'); s.wire((96,10),(96,12)); s.wire((96,16),(96,20)); s.wire((96,26),(96,28)); shunt(s,96,28,('R','R18','1.5k')); s.wire((96,18),(100,18)); s.net(100,18,'P3',1)
s.part('TRIODE','V3B',112,23,model='12AX7'); s.net(112,10,'D'); s.wire((112,10),(112,20)); s.wire((112,12),(107,12),(107,14)); s.R('R19',107,16,'1M',1); s.wire((107,18),(107,26)); s.wire((107,23),(109,23)); s.R('R20',107,28,'220k',1); s.wire((107,30),(107,32)); s.gnd(107,32); s.wire((112,26),(112,28)); shunt(s,112,28,('R','R21','220k')); s.wire((112,27),(116,27)); s.net(116,27,'VG',1)
# phase inverter
s.dy=22
s.net(8,60,'P3',3); s.wire((8,60),(10,60)); s.C('C10',12,60,'0.047u'); s.wire((14,60),(19,60)); s.part('TRIODE','V4A',22,60,model='12AX7'); s.part('TRIODE','V4B',40,60,0,True,model='12AX7')
s.R('R22',22,52,'82k',1); s.R('R23',40,52,'91k',1); s.wire((22,50),(22,48),(40,48),(40,50)); s.net(27,48,'P'); s.wire((22,54),(22,57)); s.wire((40,54),(40,57)); s.wire((22,63),(22,65),(40,65),(40,63)); s.wire((22,56),(33,56),(33,44),(56,44)); s.wire((40,56),(56,56))
s.wire((17,60),(17,62)); s.R('R24',17,64,'100k',1); s.wire((17,66),(17,68)); s.net(17,68,'VG',2); s.wire((43,60),(52,60),(52,68)); s.wire((46,60),(46,62)); s.R('R25',46,64,'1M',1); s.wire((46,66),(46,68)); s.net(46,68,'VG',2)
s.wire((31,65),(31,66)); s.R('R26',31,68,'22k',1); s.wire((31,70),(31,75)); s.R('R27',31,77,'2.2k',1); s.wire((31,79),(31,81)); s.gnd(31,81); s.C('C11',52,70,'0.1u',1); s.wire((52,72),(52,73)); s.wire((28,73),(56,73),(56,78)); s.R('R28',58,78,'10k')
s.wire((44,73),(44,75)); s.R('R29',44,77,'470',1); s.wire((44,79),(44,81)); s.C('C12',44,83,'0.01u',1); s.wire((44,85),(44,87)); s.gnd(44,87)
s.C('C13',26,73,'0.1u'); s.wire((22,73),(24,73)); s.part('POT','VR7',20,73,0,True,value='100k',taper='linear',knob='Presence',order=7,set=4); s.wire((20,75),(20,77)); s.R('R30',20,79,'470',1); s.wire((20,81),(20,83)); s.gnd(20,83); s.wire((18,73),(15,73)); s.C('C14',13,73,'1000p'); s.wire((11,73),(8,73)); s.net(8,73,'P3',3)
grids(s,'0.047u',('C15','C16'),('R31','R32'),'BIAS',leak='100k')
quad(s,(('V5','R33','R37'),('V6','R34','R38'),('V7','R35','R39'),('V8','R36','R40')),'EL34','22k','100',dict(zp='1.75k',zs='16',lp='8',ll='3m',rp='30',rs='0.3',cp='1n',watts='110',fsat='40'),dict(re='12.8',le='1.1m',fs='75',qms='8',qes='0.9'),'72',screens='G2')
s.wire((120,58),(120,78),(60,78))
s.dy=60
x=tube_psu(s,'354','12.5/0.8','Silicon','D2',(('C17','110u'),('C18','41u')),('R41','100'))
s.wire((x,66),(x,62),(x+3,62)); s.R('R42',x+5,62,'470'); s.wire((x+7,62),(x+7,60)); s.net(x+7,60,'G2')
x=dropper(s,x,'R43','1k','C19','41u','P'); x=dropper(s,x,'R44','10k','C20','32u','C'); x=dropper(s,x,'R45','10k','C21','16u','D')
simple_bias(s,x,('R46','47k'),('C22','100u'),None,('R47','1k'),'D1','V21','36.3')
s.save('16 Hiwatt DR103.solder',OUT)

# ---------------------------------------------------------------- Orange OR120
s=S('Orange OR120','The early-70s Orange Graphic: only two gain stages and a split-load phase inverter, yet thick and fuzzy when pushed. The F.A.C. knob is a six-position switch that takes out more bass at each step. H.F. Drive lifts the top end of the power amp, where other amps have a presence control.\n\nComponent values are from the OR120 Graphic MkII drawings of 1972, as redrawn by B. Hickmott in 2004. They give no voltages. The supply is set for about 500 V at the plates, near what owners report, and the bias (V21) for a typical idle current.\n\nThe drawing\'s own notes doubt how it shows the input jacks, so this is one input with its 68k and 1M. The reverb send and return are left out. Transformer, choke and speaker internals are estimated. Series pairs of supply capacitors are drawn as one, the main bridge as a full-wave part, and the bias supply as half-wave.',2)
s.part('IN','J1',4,20,rs='1k'); s.wire((6,20),(10,20)); s.R('R1',12,20,'68k'); s.wire((14,20),(19,20)); shunt(s,16,20,('R','R2','1M'))
s.part('TRIODE','V1A',22,20,model='12AX7'); s.R('R3',22,12,'220k',1); s.net(22,8,'D'); s.wire((22,8),(22,10)); s.wire((22,14),(22,17)); b=cathode_rc(s,22,23,'2.2k','50u','R4','C1'); s.wire((22,b),(22,b+1)); s.gnd(22,b+1)
s.wire((22,16),(26,16)); s.C('C2',28,16,'0.068u'); s.wire((30,16),(50,16),(50,18)); s.wire((34,16),(34,18)); s.R('R5',34,20,'100k',1); s.wire((34,22),(34,26)); s.part('POT','P1',34,28,3,True,value='1M',taper='audio',mid='15',knob='Bass',order=2,set=5); s.wire((34,23),(40,23)); s.C('C3',40,25,'2200p',1); s.wire((36,28),(42,28)); s.wire((40,27),(40,29)); s.C('C4',40,31,'0.022u',1); s.wire((40,33),(34,33)); s.wire((34,30),(34,35)); s.R('R6',34,37,'22k',1); s.wire((34,39),(34,41)); s.gnd(34,41)
s.R('R7',44,28,'100k'); s.wire((46,28),(47,28),(47,24),(60,24),(60,26)); s.C('C5',50,20,'1500p',1); s.wire((50,22),(50,26)); s.part('POT','P2',50,28,3,True,value='1M',taper='audio',mid='15',knob='Treble',order=3,set=5); s.wire((52,28),(53,28),(53,24)); s.wire((50,30),(50,31)); s.C('C6',50,33,'0.01u',1); s.wire((50,35),(50,37)); s.gnd(50,37)
s.part('POT','P3',60,28,3,True,value='1M',taper='audio',mid='15',knob='Gain',order=5,set=6); s.wire((60,30),(60,32)); s.gnd(60,32); s.wire((60,24),(61,24)); s.C('C7',63,24,'330p'); s.wire((65,24),(66,24),(66,28)); s.wire((62,28),(69,28))
s.part('TRIODE','V1B',72,28,model='12AX7'); s.R('R8',72,18,'220k',1); s.net(72,14,'D'); s.wire((72,14),(72,16)); s.wire((72,20),(72,25)); b=cathode_rc(s,72,31,'2.2k','50u','R9','C8'); s.wire((72,b),(72,b+1)); s.gnd(72,b+1)
s.wire((72,22),(76,22)); s.C('C9',78,22,'0.068u'); s.wire((80,22),(82,22))
for i,c in enumerate(('4700p','4700p','2200p','1000p','330p')):
    x=84+8*i; s.C(f'C{10+i}',x,22,c); s.wire((x-2,22),(x-2,18)); s.part('SW',f'S{1+i}',x,18,knob='F.A.C.',order=1,on='open',steps=6,**{'from':i+2},pos=1); s.wire((x+2,18),(x+2,22)); s.wire((x+2,22),(x+6,22))
s.net(122,22,'FAC',1)
s.dy=22
s.net(4,60,'FAC',3); s.wire((4,60),(6,60)); s.R('R10',8,60,'100k'); s.wire((10,60),(15,60)); shunt(s,12,60,('R','R11','220k'))
s.part('TRIODE','V2A',18,60,model='12AX7'); s.R('R12',18,50,'100k',1); s.net(18,46,'C'); s.wire((18,46),(18,48)); s.wire((18,52),(18,57)); s.wire((18,47),(22,47),(22,48)); s.C('C15',22,50,'1000p',1); s.wire((22,52),(22,53),(18,53))
s.wire((18,63),(18,66)); shunt(s,18,66,('R','R13','1.5k')); s.wire((18,66),(26,66),(26,68)); s.net(22,66,'KA'); s.part('POT','P4',26,70,3,True,value='1k',taper='linear',knob='H.F. Drive',order=4,set=4); s.wire((26,72),(26,74)); s.gnd(26,74); s.wire((28,70),(29,70)); s.part('L','L2',31,70,value='2m',r='5'); s.wire((33,70),(34,70)); s.C('C16',36,70,'0.47u'); s.wire((38,70),(39,70),(39,72)); s.gnd(39,72)
s.wire((18,55),(28,55)); s.C('C17',30,55,'0.068u'); s.wire((32,55),(42,55),(42,60)); s.wire((42,58),(45,58)); s.R('R14',42,62,'1M',1); s.wire((42,64),(42,66),(54,66),(54,44),(56,44))
s.part('TRIODE','V2B',48,58,model='12AX7'); s.R('R15',48,50,'100k',1); s.net(48,46,'C'); s.wire((48,46),(48,48)); s.wire((48,52),(48,55)); s.wire((48,54),(51,54),(51,56),(56,56)); s.wire((48,61),(48,62)); s.R('R16',48,64,'1.5k',1); s.wire((48,66),(48,69)); s.R('R17',48,71,'100k',1); s.wire((48,73),(48,75)); s.gnd(48,75)
s.R('R18',58,78,'15k'); s.net(54,78,'KA',3); s.wire((54,78),(56,78))
grids(s,'0.068u',('C18','C19'),('R19','R20'),'BIAS')
quad(s,(('V3','R21','R25'),('V4','R22','R26'),('V5','R23','R27'),('V6','R24','R28')),'EL34','2.4k','1k',dict(zp='2.2k',zs='16',lp='10',ll='4m',rp='32',rs='0.3',cp='1n',watts='120',fsat='45'),dict(re='12.8',le='1.1m',fs='75',qms='8',qes='0.9'),'78')
s.wire((120,58),(120,78),(60,78))
s.dy=50
x=tube_psu(s,'382','19/1.2','Silicon','D2',(('C20','50u'),('C21','16u')),('L1','4','90'))
x=dropper(s,x,'R29','33k','C22','16u','C'); x=dropper(s,x,'R30','33k','C23','16u','D')
simple_bias(s,x,('R31','22k'),('C24','22u'),('R32','1k','C25','22u'),('R33','100'),'D1','V21','37.7')
s.save('17 Orange OR120.solder',OUT)

# ---------------------------------------------------------------- blocks for the amps below
def stage(s,x,y,v,rail,rp,k,model='12AX7',**tube):
    """common-cathode triode at (x,y): plate resistor up to a rail label, cathode parts (see shunt) down to ground. Plate node at (x,y-4)."""
    s.part('TRIODE',v,x,y,model=model,**tube); s.R(rp[0],x,y-8,rp[1],1); s.net(x,y-12,rail); s.wire((x,y-12),(x,y-10)); s.wire((x,y-6),(x,y-3))
    if k: s.wire((x,y+3),(x,y+5),(x+4*len(k)-4,y+5)); shunt(s,x,y+5,*k)
def par(s,x,y,h,a,b):
    """two horizontal parts in parallel, h apart, from (x-4,y) to (x+4,y)"""
    for (k,n,v),yy in ((a,y),(b,y+h)): getattr(s,k)(n,x,yy,v); s.wire((x-4,yy),(x-2,yy)); s.wire((x+2,yy),(x+4,yy))
    s.wire((x-4,y),(x-4,y+h)); s.wire((x+4,y),(x+4,y+h))
def series(s,x,y,*parts):
    """parts in series from (x,y) straight down to ground; parts: (kind,name,value) or ('SW' or 'L',name,parameters)"""
    for k,n,v in parts:
        s.wire((x,y),(x,y+1)); s.part(k,n,x,y+3,1,**v) if k in ('SW','L') else getattr(s,k)(n,x,y+3,v,1); y+=5
    s.wire((x,y),(x,y+1)); s.gnd(x,y+1)
def volume(s,n,x,y,v='1M',**k):
    """volume pot: top at (x,y-2), wiper at (x+2,y), bottom to ground"""
    s.part('POT',n,x,y,3,True,value=v,**({'taper':'audio','mid':'15'}|k)); s.wire((x,y+2),(x,y+5)); s.gnd(x,y+5)
def rectifier(s,x,y,volts,rs,parts,name='T1'):
    """power transformer and rectifiers side by side. parts: (name, model or parameters, switch name or None, switch parameters). HT comes out at (x+14+8*len,y+6)."""
    s.part('PT',name,x,y,value=volts,rs=rs,freq='60'); s.wire((x+2,y),(x+4,y)); s.gnd(x+4,y); e=x+14+8*len(parts)
    s.wire((x+2,y-3),(x+4,y-3),(x+4,y-8),(e-9,y-8)); s.wire((x+2,y+3),(x+6,y+3),(x+6,y-6),(e-7,y-6))
    for i,(n,m,sw,k) in enumerate(parts):
        X=x+14+8*i; s.part('RECT',n,X,y-1,**(m if isinstance(m,dict) else dict(model=m))); s.wire((X-1,y-8),(X-1,y-4)); s.wire((X+1,y-6),(X+1,y-4))
        if sw: s.wire((X,y+2),(X,y+3)); s.part('SW',sw,X,y+5,1,**k); s.wire((X,y+7),(X,y+8))
        else: s.wire((X,y+2),(X,y+8))
    s.wire((x+14,y+8),(e,y+8),(e,y+6)) if len(parts)>1 else s.wire((x+14,y+8),(e,y+8),(e,y+6)); return e
def rail(s,x,y,*steps):
    """supply chain to the right from (x,y): each step is (series part or None, capacitor name, value, net label)"""
    for ser,cn,cv,net in steps:
        if ser:
            k,n,v=ser; s.wire((x,y),(x+3,y)); s.part('L',n,x+5,y,**v) if k=='L' else s.R(n,x+5,y,v); s.wire((x+7,y),(x+10,y)); x+=10
        s.wire((x,y),(x,y+2)); s.C(cn,x,y+4,cv,1); s.wire((x,y+6),(x,y+8)); s.gnd(x,y+8); s.wire((x,y-2),(x,y)); s.net(x,y-2,net)
    return x

# ---------------------------------------------------------------- Peavey 5150
s=S('Peavey 5150','The original 120 W head of 1992, Eddie Van Halen\'s signature amp, later sold as the 6505. Ultra switches from the Rhythm channel to the Lead channel; Crunch and Bright work on Rhythm only. The channels share one tone stack, as in the real amp.\n\nComponent values are from Peavey\'s own drawing 81501510 (February 1992). This is the High Gain input.\n\nThe drawing gives no voltages. The supply is set by owners\' measurements of the same circuit: about 487 V on the plates and -55 V bias, which is as cold as these amps are known to run.\n\nLeft out: the effects loop jacks, preamp output, muting circuit and the output tubes\' protection diodes. The rectifier is drawn as a full-wave pair instead of a bridge, and the relays are plain switches.\n\nNot on the drawing, so estimated: transformer and speaker internals, winding voltages (T1, V20) and pot tapers at half turn.',2,split=('R7','R61'))
clean=dict(knob='Ultra',order=9,set='open',on='open'); ultra=dict(knob='Ultra',order=9,set='closed')
s.part('IN','J37',4,20,rs='1k'); s.wire((6,20),(10,20)); s.R('R27',13,18,'22k'); s.R('R30',13,22,'22k'); s.wire((10,18),(10,22)); s.wire((10,18),(11,18)); s.wire((10,22),(11,22)); s.wire((15,18),(16,18),(16,22),(15,22)); s.wire((16,20),(22,20)); shunt(s,19,20,('C','C20','39p'))
s.C('C15',24,20,'0.1u'); s.wire((26,20),(33,20)); shunt(s,29,20,('R','R25','1M')); s.R('R22',35,20,'68k'); stage(s,40,20,'V1A','V1',('R2','220k'),(('R','R12','1.82k'),('C','C3','1u')))
s.wire((40,16),(46,16)); s.C('C6',48,16,'0.022u'); s.wire((50,16),(54,16)); s.wire((54,10),(54,40))
# rhythm channel: clean pad or crunch pad, bright, gain
s.wire((54,10),(56,10)); s.part('SW','K4A',58,10,knob='Crunch',order=10,set='closed',on='open'); s.wire((60,10),(62,10)); par(s,66,10,-4,('R','R19','470k'),('C','C51','270p')); s.wire((70,10),(74,10))
s.wire((54,20),(56,20)); s.part('SW','K4A2',58,20,knob='Crunch',order=10,set='open'); s.wire((60,20),(62,20)); par(s,66,20,4,('R','R43','2.2M'),('C','C13','470p')); s.wire((70,20),(74,20),(74,10)); s.wire((74,16),(82,16)); s.R('R21',84,16,'1M'); s.wire((86,16),(104,16),(104,18))
s.wire((78,16),(78,10),(80,10)); s.C('C10',82,10,'470p')
s.wire((84,10),(88,10)); s.R('R75',90,10,'2.2M'); s.wire((92,10),(94,10),(94,16)); s.wire((86,10),(86,6),(88,6)); s.part('SW','S1C',90,6,knob='Bright',order=11,set='open'); s.wire((92,6),(94,6),(94,10))
series(s,97,16,('SW','K4B',dict(knob='Crunch',order=10,set='closed',on='open')),('R','R23','39k'),('C','C63','0.1u'))
volume(s,'VR1',104,20,knob='Rhythm Gain',order=1,set=5); s.wire((104,16),(105,16)); s.C('C27',107,16,'180p'); s.wire((109,16),(110,16),(110,20)); s.wire((106,20),(112,20)); s.part('SW','K2A',114,20,**clean); s.wire((116,20),(118,20)); s.net(118,20,'G2',1)
# lead gain
s.wire((54,40),(58,40)); par(s,62,40,4,('R','R29','470k'),('C','C17','0.0022u')); s.wire((66,40),(82,40)); shunt(s,70,40,('R','R41','1M')); s.wire((80,40),(80,42)); volume(s,'VR2',80,44,knob='Lead Gain',order=2,set=6)
par(s,84,40,-4,('C','C19','0.001u'),('R','R40','1M')); s.wire((88,40),(88,44)); s.wire((82,44),(92,44)); s.part('SW','K2A2',94,44,**ultra); s.wire((96,44),(98,44)); s.net(98,44,'G2',1)
# second to sixth stages
s.dy=60
s.net(5,20,'G2',3); s.wire((5,20),(7,20)); s.R('R82',9,20,'470k'); s.wire((11,20),(17,20)); stage(s,20,20,'V1B','V1',('R3','100k'),(('R','R17','1.82k'),('C','C4','1u'))); s.wire((24,25),(30,25)); switched_bypass(s,30,25,('C26','22u'),('R18','47k'),'K1A',**clean)
s.wire((20,16),(24,16)); s.C('C2',26,16,'0.022u'); s.wire((28,16),(30,16)); s.R('R6',32,16,'470k'); s.wire((34,16),(38,16),(38,20),(47,20)); shunt(s,40,20,('R','R9','1M')); series(s,44,20,('R','R20','220k'),('SW','K1B',clean))
stage(s,50,20,'V2A','V1',('R1','100k'),(('R','R15','39k'),)); s.wire((50,16),(54,16)); s.C('C1',56,16,'0.022u'); s.wire((58,16),(62,16),(62,20),(70,20)); shunt(s,62,20,('R','R11','330k'),('C','C48','0.001u')); s.R('R7',72,20,'220k'); s.wire((74,20),(77,20))
stage(s,80,20,'V2B','V2',('R4','220k'),(('R','R13','1.82k'),('C','C5','1u'))); s.wire((80,16),(84,16)); s.R('R32',86,16,'1M'); s.wire((88,16),(90,16)); s.C('C57',92,16,'0.022u'); s.wire((94,16),(98,16),(98,20),(105,20)); shunt(s,100,20,('R','R101','100k'))
stage(s,108,20,'V5B','V2',('R96','220k'),(('R','R102','2.2k'),)); s.wire((108,16),(112,16)); s.R('R87',114,16,'1M'); s.wire((116,16),(118,16)); s.C('C56',120,16,'0.022u'); s.wire((122,16),(124,16)); s.wire((124,4),(124,20),(133,20)); shunt(s,127,20,('R','R91','1M'))
stage(s,136,20,'V5A','V2',('R86','100k'),(('R','R93','2.2k'),)); s.wire((136,16),(140,16)); s.C('C58',142,16,'0.022u'); s.wire((144,16),(150,16)); s.wire((146,16),(146,4),(137,4)); s.R('R88',135,4,'1M'); s.wire((133,4),(124,4)); s.R('R89',152,16,'470k'); s.wire((154,16),(156,16)); s.net(156,16,'TONE',1)
# tone stack, one volume per channel, cathode follower, loop recovery
s.dy=104
s.net(4,16,'TONE',3); s.wire((4,16),(20,16),(20,22)); shunt(s,7,16,('R','R24','33k')); series(s,13,16,('C','C59','0.01u'),('R','R94','47k'))
tmb(s,27,('470p','47k','0.022u','0.022u','250k','1M','50k'),('C14','R28','C18','C21','VR5','VR3','VR4'),(5,3,4),22); s.C('C60',33,8,'100p'); s.wire((31,12),(31,8)); s.wire((35,8),(35,12)); s.wire((39,30),(44,30)); shunt(s,44,30,('R','R95','47k'))
s.wire((49,16),(54,16),(54,18)); volume(s,'VR7',54,20,knob='Lead Volume',order=7,set=3); s.wire((56,20),(58,20)); s.part('SW','K2B',60,20,**ultra); s.wire((62,20),(72,20)); s.wire((49,16),(49,34),(54,34)); volume(s,'VR6',54,36,knob='Rhythm Volume',order=6,set=4); s.wire((56,36),(58,36)); s.part('SW','K2B2',60,36,**clean); s.wire((62,36),(66,36),(66,20))
shunt(s,69,20,('R','R81','2.2M')); s.C('C52',74,20,'0.022u'); s.wire((76,20),(81,20)); s.part('TRIODE','V3B',84,20,model='12AX7'); s.net(84,14,'V2'); s.wire((84,14),(84,17)); s.wire((84,23),(84,26)); s.R('R80',84,28,'1k',1); s.wire((84,30),(84,32)); s.R('R16',84,34,'100k',1); s.wire((84,36),(84,38)); s.gnd(84,38)
s.wire((78,20),(78,24)); s.R('R79',78,26,'1M',1); s.wire((78,28),(78,31),(84,31)); s.wire((84,24),(90,24)); s.C('C53',92,24,'0.33u'); s.wire((94,24),(100,24)); shunt(s,97,24,('R','R103','100k')); s.C('C65',102,24,'0.33u'); s.wire((104,24),(114,24)); shunt(s,106,24,('R','R33','100k'),('R','R85','220k')); s.C('C11',116,24,'0.047u'); s.wire((118,24),(120,24),(120,20),(127,20)); shunt(s,122,20,('R','R26','1M'))
stage(s,130,20,'V3A','V2',('R5','68k'),(('R','R14','3.3k'),('C','C61','0.0047u'))); s.wire((130,16),(136,16)); s.net(136,16,'PI',1)
# phase inverter with resonance and presence in its feedback
s.dy=110
ltp(s,'PI','V3',('V4B','V4A'),'0.022u','82k','100k','470',('C49','R46','R58','R52','R50','R53'),stop=('R48','100k')); s.R('R51',31,75,'10k',1); s.wire((31,77),(31,80)); s.R('R57',31,82,'4.7k',1); s.wire((31,84),(31,86)); s.gnd(31,86); s.C('C31',52,70,'0.047u',1); s.wire((52,72),(52,78)); s.wire((31,78),(56,78)); s.C('C30',58,78,'22u')
s.wire((60,78),(78,78)); s.wire((64,78),(64,80)); s.C('C8',64,82,'0.1u',1); s.wire((64,79),(68,79),(68,80)); s.C('C62',68,82,'0.033u',1); s.wire((68,84),(68,85),(64,85)); s.wire((64,84),(64,86)); s.part('POT','VR9',64,88,3,True,value='10k',taper='audio',mid='15',knob='Presence',order=8,set=5); s.wire((66,88),(66,91),(64,91)); s.wire((64,90),(64,92)); s.gnd(64,92)
s.C('C12',80,78,'0.0068u'); s.wire((76,78),(76,85),(80,85)); s.wire((76,83),(78,83)); s.part('POT','VR8',80,83,value='1M',taper='audio',mid='15',knob='Resonance',order=8.5,set=5); s.wire((82,83),(84,83),(84,78)); s.wire((82,78),(86,78)); s.R('R56',88,78,'39k'); s.wire((90,78),(120,78),(120,58))
grids(s,'0.047u',('C28','C29'),('R54','R55'),'BIAS'); s.wire((63,44),(63,45)); s.C('C202',63,47,'100p',1); s.wire((63,49),(63,50)); s.gnd(63,50); s.wire((63,56),(63,57)); s.C('C201',63,59,'100p',1); s.wire((63,61),(63,62)); s.gnd(63,62)
quad(s,(('V5','R206','R207'),('V7','R208','R209'),('V6','R202','R203'),('V8','R204','R205')),'6L6GC','2.2k','100',dict(zp='1.9k',zs='8',lp='8',ll='6m',rp='38',rs='0.12',cp='900p',watts='120',fsat='50'),dict(re='6.46',le='0.6m',fs='110',qms='6',qes='1.1'),'45')
# supplies
s.dy=150
x=rectifier(s,8,68,'362','12.5/0.8',(('CR8','Silicon',None,None),)); x=rail(s,x,74,(None,'C34','165u','HT1'),(('R','R210','400'),'C35','50u','HT2'),(('R','R59','4k'),'C36','47u','V3'),(('R','R60','22k'),'C37','22u','V2'),(('R','R61','10k'),'C33','22u','V1'))
s.part('VAC','V20',92,80,value='52.2',rs='20',freq='60'); s.wire((92,82),(92,84)); s.gnd(92,84); s.wire((92,78),(92,74),(94,74)); s.part('D','CR12',96,74,2,model='1N4007'); s.wire((98,74),(103,74)); shunt(s,101,74,('C','C43','10u')); s.R('R67',105,74,'1k'); s.wire((107,74),(112,74)); shunt(s,109,74,('C','C42','10u')); s.R('R66',114,74,'2.7k'); s.wire((116,74),(126,74)); shunt(s,118,74,('C','C41','10u'),('R','R68','15k')); s.net(126,74,'BIAS',1)
s.save('18 Peavey 5150.solder',OUT)

# ---------------------------------------------------------------- Twin Reverb AB763
s=S('Fender Twin Reverb AB763','The blackface Twin Reverb of 1963-67: the Deluxe Reverb\'s circuit with middle controls, bright switches, a much stiffer solid-state supply and four 6L6GCs, about 85 W. It stays clean far louder.\n\nThe guitar goes into the Vibrato channel. The Normal channel switch moves it to the other one, which has its own knobs and no reverb or tremolo.\n\nComponent values are from Fender\'s AB763 schematic. Factory test voltages: plates 460 V, screens 458 V, phase inverter supply 450 V, preamp supply 410 V, preamp plates 240 to 280 V, phase inverter plates 245 and 235 V, bias -52 V; Fender allows +/-20%.\n\nThe rectifier is drawn as one diode per side instead of three in series. Not on the drawing, so estimated: transformer and choke internals, the bias trimmer setting (RV2, set for -52 V), the reverb tank, the lamp and resistor inside the optocoupler (OP1), and the speakers, two typical American 12-inch ceramics in parallel.',3)
ab763_preamp(s,(('C6','S4'),('C15','S5')))
s.dx=0; s.dy=48
ltp(s,'MIX','C',('V6A','V6B'),'0.001u','82k','100k','470',('C50','R60','R61','R62','R63','R64'),model='12AT7'); s.R('R65',31,75,'22k',1); s.wire((31,77),(31,81)); s.R('R66',31,83,'100',1); s.wire((31,85),(31,87)); s.gnd(31,87); s.C('C51',52,70,'0.1u',1); s.wire((52,72),(52,79)); s.wire((31,79),(56,79)); s.R('R67',58,79,'820')
grids(s,'0.1u',('C52','C53'),('R68','R69'),'BIAS')
quad(s,(('V7','R70','R74'),('V8','R71','R75'),('V9','R72','R76'),('V10','R73','R77')),'6L6GC','1.5k','470',dict(zp='2k',zs='4',lp='10',ll='8m',rp='60',rs='0.12',cp='900p',watts='85',fsat='50'),dict(re='3.2',le='0.3m',fs='95',qms='8',qes='1.1'),'36')
s.wire((120,58),(120,79),(60,79))
s.dy=90
x=rectifier(s,8,62,'340','12.5/0.8',(('D2','Silicon',None,None),)); x=rail(s,x,68,(None,'C60','35u','HT1'),(('L','L1',dict(value='4',r='60')),'C61','20u','HT2'),(('R','R80','1k'),'C62','20u','C'),(('R','R81','4.7k'),'C63','20u','D'))
x+=22; s.net(x,64,'NEG'); s.wire((x,64),(x,66),(x,68)); s.C('C65',x,70,'50u',1); s.wire((x,72),(x,74)); s.gnd(x,74); s.wire((x-9,68),(x-9,66),(x,66),(x+3,66)); s.part('POT','RV2',x-9,70,3,True,value='10k',taper='linear',set='5.6'); s.wire((x-7,70),(x-5,70)); s.net(x-5,70,'BIAS',1); s.wire((x-9,72),(x-9,74)); s.R('R82',x-9,76,'27k',1); s.wire((x-9,78),(x-9,80)); s.gnd(x-9,80)
s.part('D','D1',x+5,66,model='1N4007'); s.wire((x+7,66),(x+9,66)); s.R('R83',x+11,66,'470'); s.wire((x+13,66),(x+17,66),(x+17,68)); s.part('VAC','V20',x+17,70,value='48.3',rs='30',freq='60'); s.wire((x+17,72),(x+17,74)); s.gnd(x+17,74)
s.save('19 Fender Twin Reverb AB763.solder',OUT)

# ---------------------------------------------------------------- Matchless DC-30
s=S('Matchless DC-30','The early 1990s boutique take on the class A Vox: two quite different channels into four cathode-biased EL84s with no negative feedback. Channel 1 has a 12AX7 with both halves in parallel and a treble/bass circuit; channel 2 is an EF86 pentode with a six-position tone switch. EF86 channel moves the guitar between them.\n\nCut takes off treble after the phase inverter. Master bypass is the pull switch on the master volume. Half power lifts two of the four output tubes, as the back-panel switch does.\n\nComponent values and voltages are from an owner\'s hand-drawn schematic of an early amp with the 5AR4 rectifier: supply 350, 338, 308, 317, 319 and 320 V at the points marked HT1, HT2, 3, 4, 5 and 6. The second tone capacitor reads "56p" there; this uses 560p, which fits its neighbours (360p and 1200p).\n\nNot on the drawing, so estimated: transformer and choke internals, pot tapers at half turn and the speakers.',3)
dc_in=lambda sw,r,**k: (s.net(1,20,'GTR',3),s.wire((1,20),(2,20)),s.part('SW',sw,4,20,knob='EF86 channel',order=10,**k),s.wire((6,20),(11,20)),shunt(s,8,20,('R',r[0],'1M')),par(s,15,20,4,('R',r[1],'68k'),('R',r[2],'68k')))
s.part('IN','J1',4,8,rs='1k'); s.wire((6,8),(9,8)); s.net(9,8,'GTR',1)
dc_in('S1',('R1','R2','R3'),on='open',set='closed')
stage(s,22,20,'V1','5',('R4','220k'),(('R','R5','1.5k'),('C','C1','25u'),('C','C2','0.1u')),par='2')
s.wire((22,16),(32,16)); s.C('C3',34,16,'560p'); s.wire((36,16),(42,16)); s.C('C4',44,16,'180p'); s.wire((46,16),(46,20)); s.wire((40,16),(40,18)); volume(s,'P1',40,20,'500k',knob='Volume 1',order=1,set=5); s.wire((42,20),(49,20))
follower(s,52,'V2A','V2B','100k','1.5k','56k','4',('R6','R7','R8')); s.wire((52,24),(56,24),(56,25)); s.C('C5',56,27,'25u',1); s.wire((56,29),(56,31),(52,31))
s.wire((62,22),(66,22),(66,16),(69,16),(69,18)); s.wire((69,16),(69,12),(73,12)); s.C('C6',75,12,'56p'); s.R('R9',69,20,'100k',1); s.wire((77,12),(81,12),(81,14)); s.part('POT','P2',81,16,3,True,value='1M',taper='audio',mid='15',knob='Treble',order=2,set=6)
s.wire((69,22),(73,22)); s.C('C7',75,22,'0.022u'); s.wire((77,22),(81,22)); s.wire((81,18),(81,25)); s.part('POT','P3',81,27,3,True,value='1M',taper='audio',mid='15',knob='Bass',order=3,set=5); s.wire((81,29),(81,30)); s.gnd(81,30); s.wire((69,22),(69,35),(73,35)); s.C('C8',75,35,'0.022u'); s.wire((77,35),(85,35),(85,27),(83,27))
s.wire((83,16),(86,16)); s.R('R10',88,16,'220k'); s.wire((90,16),(98,16)); shunt(s,93,16,('R','R11','100k')); s.net(98,16,'PI1',1)
# EF86 channel: the tone switch picks the coupling capacitor; the 5.1M resistors keep the idle ones charged, so it doesn't pop
s.dy=42
dc_in('S2',('R12','R13','R14'),set='open')
s.part('PENTODE','V3',22,20,model='EF86'); s.R('R15',22,12,'330k',1); s.net(22,8,'6'); s.wire((22,8),(22,10)); s.wire((22,14),(22,17)); s.wire((22,8),(32,8),(32,10)); s.R('R16',32,12,'2.2M',1); s.wire((32,14),(32,20)); s.wire((25,20),(32,20)); shunt(s,32,20,('C','C9','0.1u'))
s.wire((22,23),(22,25),(26,25)); shunt(s,22,25,('R','R17','2.2k'),('C','C10','25u'))
s.wire((22,16),(40,16),(40,36))
for i,c in enumerate(('360p','560p','0.0012u','0.0022u','0.0047u','0.01u')):
    y=16+4*i; s.wire((40,y),(42,y)); s.C(f'C{11+i}',44,y,c); s.wire((46,y),(50,y)); X=(59,58,57)[min(i,5-i)]; s.wire((50,y),(X,y),(X,21+2*i),(60,21+2*i))
    if i<5: s.R(f'R{18+i}',50,y+2,'5.1M',1)
s.part('ROTARY','S3',63,26,knob='Tone',order=5,set=3)
s.wire((66,26),(70,26)); volume(s,'P4',70,28,knob='Volume 2',order=4,set=4); s.wire((70,26),(70,24),(72,24)); s.C('C17',74,24,'180p'); s.wire((76,24),(76,28)); s.wire((72,28),(84,28)); shunt(s,80,28,('R','R23','470k')); s.net(84,28,'PI2',1)
# phase inverter: each channel drives one of its grids
s.dy=52
ltp(s,'PI1','3',('V4A','V4B'),'0.01u','100k','100k','1.2k',('C18','R24','R25','R26','R28','R29')); s.R('R27',31,75,'47k',1); s.wire((31,77),(31,79)); s.gnd(31,79); s.C('C19',52,70,'0.01u',1); s.wire((52,72),(52,74)); s.net(52,74,'PI2',2)
grids(s,'0.047u',('C20','C21'),('R30','R31'),'gnd'); s.wire((62,44),(62,45)); s.part('POT','P5',62,47,3,True,value='250k',taper='audio',mid='15',knob='Cut',order=6,set=4); s.wire((64,47),(64,49),(62,49)); s.wire((62,49),(62,50)); s.C('C22',62,52,'0.0022u',1); s.wire((62,54),(62,56))
s.wire((73,44),(73,46)); rheostat(s,'P6',73,49,'1M','audio',knob='Master',order=7,set=8); s.wire((73,51),(73,52)); s.part('SW','S4',73,54,1,knob='Master bypass',order=8,on='open',set='closed')
quad(s,(('V5','R32','R36'),('V6','R33','R37'),('V7','R34','R38'),('V8','R35','R39')),'EL84','1.5k','100',dict(zp='4k',zs='8',lp='12',ll='12m',rp='120',rs='0.3',cp='600p',watts='30',fsat='60'),dict(re='6.4',le='0.55m',fs='75',qms='8',qes='0.9'),'32',cathode=('KX','KY','KX','KY'))
# supplies
s.dy=86
x=rectifier(s,8,60,'306','30/2.3',(('V9','GZ34',None,None),)); x=rail(s,x,66,(None,'C23','33u','HT1'),(('L','L1',dict(value='15',r='400')),'C24','33u','HT2'))
for i,(rn,rv,c,cv,n) in enumerate((('R40','22k','C25','22u','3'),('R41','4.7k','C26','33u','4'),('R42','22k','C27','22u','5'),('R43','22k','C28','22u','6'))):
    if i: x+=8; s.net(x,66,'HT2',3)
    x=dropper(s,x,rn,rv,c,cv,n)
half=dict(knob='Half power',order=9,on='open',set='closed')
x+=12; s.net(x,62,'KX',3); s.wire((x,62),(x+2,62)); s.R('R44',x+4,62,'68'); s.wire((x+6,62),(x+8,62),(x+8,70)); s.wire((x+1,62),(x+1,66),(x+2,66)); s.part('SW','S5',x+4,66,**half); s.wire((x+6,66),(x+8,66)); s.net(x,70,'KY',3); s.wire((x,70),(x+2,70)); s.part('SW','S6',x+4,70,**half); s.wire((x+6,70),(x+12,70)); shunt(s,x+8,70,('R','R45','62'),('C','C29','250u'))
s.save('20 Matchless DC-30.solder',OUT)

# ---------------------------------------------------------------- Mesa/Boogie Dual Rectifier
s=S('Mesa Boogie Dual Rectifier','An early 1990s Dual Rectifier Solo Head with four 6L6GCs, rated 100 W. Red channel is the high-gain channel, which runs the power amp without negative feedback; switched off, you are on Orange. Clean mode takes gain out of Orange and bypasses its master, so its Gain sets the volume. Tube rectifier swaps the silicon diodes for two 5U4GBs, which sag more.\n\nRed Presence works in the preamp and Orange Presence in the power amp\'s feedback, as in the real amp.\n\nComponent values and voltages are from a schematic an owner traced from the RF-1F board in June 1993: supply 460, 454, 422, 406 and 402 V at the points marked HT1, HT2, C, D and E, bias -51 V, preamp plates 200, 280, 384 and 213 V.\n\nLeft out: Red\'s vintage voicing and Orange\'s "modern" one, the effects loop, the slave output and the EL34 bias setting. The optocouplers are plain switches, and the two 5U4GBs are drawn as one tube with twice the current.\n\nNot on the drawing, so estimated: transformer, choke and speaker internals, the bias winding\'s exact voltage (V20, set for -51 V) and pot tapers.',2)
red=dict(knob='Red channel',order=13,set='closed'); orange=dict(knob='Red channel',order=13,on='open',set='open'); clean=dict(knob='Clean mode',order=14,set='open'); dirty=dict(knob='Clean mode',order=14,on='open',set='closed')
def recto_bypass(s,x,y,c,r,sw):
    """cathode bypass at full strength in Red, or in Orange outside clean mode"""
    switched_bypass(s,x,y,(c,'1u'),(r,'47k'),sw+'A',**red); s.wire((x+5,y+6),(x+10,y+6),(x+10,y+7)); s.part('SW',sw+'B',x+10,y+9,1,**dirty); s.wire((x+10,y+11),(x+10,y+12),(x+5,y+12))
s.part('IN','J1',4,20,rs='1k'); s.wire((6,20),(19,20)); shunt(s,9,20,('R','R1','1M'))
stage(s,22,20,'V1A','E',('R2','220k'),(('R','R3','1.8k'),)); s.wire((22,25),(27,25)); recto_bypass(s,27,25,'C1','R4','LDR3')
s.wire((22,16),(26,16)); s.C('C21',28,16,'0.02u'); s.wire((30,16),(42,16)); s.wire((42,12),(42,6)); par(s,46,16,-4,('R','R320','2.2M'),('C','C20','82p')); par(s,46,6,-4,('R','R5','680k'),('C','C2','0.002u'))
s.wire((50,6),(52,6)); s.part('SW','LDR4A',54,6,**red); s.wire((52,6),(52,2)); s.part('SW','LDR4B',54,2,**dirty); s.wire((56,2),(56,6)); s.wire((56,6),(58,6),(58,16)); s.wire((50,16),(64,16)); shunt(s,60,16,('R','R321','2.2M')); s.wire((62,16),(62,30),(64,30))
for y,a,b,p,c,k,o,st,w in ((16,'LDR1','LDR5','P1','C3','Red Gain',1,6,red),(30,'LDR2','LDR6','P2','C4','Orange Gain',7,5,orange)):
    s.part('SW',a,66,y,**w); s.wire((68,y),(74,y)); volume(s,p,72,y+2,knob=k,order=o,set=st); s.C(c,76,y,'0.001u'); s.wire((78,y),(78,y+2)); s.wire((74,y+2),(80,y+2)); s.part('SW',b,82,y+2,**w)
s.wire((84,18),(90,18)); s.wire((84,32),(88,32),(88,18)); s.R('R241',92,18,'470k'); s.wire((94,18),(96,18),(96,20),(100,20)); shunt(s,97,20,('C','C5','20p'))
stage(s,103,20,'V2A','D',('R6','100k'),(('R','R7','1.8k'),)); s.wire((103,25),(108,25)); recto_bypass(s,108,25,'C6','R8','LDR3C')
s.wire((103,16),(122,16)); s.C('C22',124,16,'0.02u'); s.wire((126,16),(128,16)); s.R('R9',130,16,'470k'); s.wire((132,16),(136,16),(136,20),(141,20)); shunt(s,138,20,('R','R10','1M'))
stage(s,144,20,'V2B','D',('R11','100k'),(('R','R12','39k'),)); s.wire((144,8),(148,8),(148,10)); s.C('C7',148,12,'0.001u',1); s.wire((148,14),(148,16))
s.wire((144,16),(152,16)); s.C('C27',154,16,'0.02u'); s.wire((156,16),(162,16)); shunt(s,158,16,('R','R13','330k')); s.R('R14',164,16,'220k'); s.wire((166,16),(168,16),(168,20),(171,20))
stage(s,174,20,'V3A','C',('R15','220k'),(('R','R16','1.8k'),)); s.wire((174,25),(179,25)); recto_bypass(s,179,25,'C8','R17','LDR10')
s.wire((174,16),(195,16)); s.part('TRIODE','V3B',198,16,model='12AX7'); s.net(198,10,'C'); s.wire((198,10),(198,13)); s.wire((198,19),(198,24)); s.R('R18',198,26,'100k',1); s.wire((198,28),(198,30)); s.gnd(198,30); s.wire((198,22),(203,22)); s.net(203,22,'STACKS',1)
# a tone stack and master volume for each channel
s.dy=48
s.net(4,22,'STACKS',3); s.wire((4,22),(10,22)); s.part('SW','LDR8',12,22,**red); s.net(14,25,'RED IN',2); s.wire((14,22),(14,25))
tmb(s,21,('680p','47k','0.02u','0.02u','250k','1M','25k'),('C9','R19','C10','C11','P3','P4','P5'),(2,4,3),29,'Red {}'.format)
s.wire((43,16),(43,17)); s.R('R20',43,19,'22k',1); s.wire((43,21),(43,22)); s.C('C12',43,24,'0.003u',1); s.wire((43,26),(43,27)); rheostat(s,'P6',43,30,'25k','linear',knob='Red Presence',order=5,set=5); s.wire((43,32),(43,33)); s.gnd(43,33)
volume(s,'P7',50,18,knob='Red Master',order=6,set=3); s.wire((52,18),(54,18)); s.part('SW','LDR14',56,18,**red); s.wire((58,18),(60,18)); s.net(60,18,'LOOP',1)
s.net(70,22,'STACKS',3); s.wire((70,22),(74,22)); s.part('SW','LDR9',76,22,**orange); s.wire((78,22),(78,24)); s.R('R215',78,26,'1M',1); s.wire((78,28),(78,30)); s.net(78,30,'RED IN',2)
tmb(s,85,('500p','47k','0.02u','0.02u','250k','1M','25k'),('C13','R21','C14','C15','P8','P9','P10'),(8,10,9),26,'Orange {}'.format)
series(s,107,16,('R','R22','22k'),('C','C16','0.003u')); par(s,115,16,-4,('R','R23','82k'),('C','C17','82p')); s.wire((119,16),(125,16)); volume(s,'P11',123,18,knob='Orange Master',order=12,set=4); s.part('SW','LDR16',127,16,**clean); s.wire((129,16),(129,18)); s.wire((125,18),(131,18)); s.part('SW','LDR15',133,18,**orange); s.wire((135,18),(137,18)); s.net(137,18,'LOOP',1)
# power amp: Red opens the feedback loop
s.dy=62
ltp(s,'LOOP','C',('V5B','V5A'),'0.02u','82k','90k','470',('C28','R281','R104','R24','R25','R26')); s.R('R353',31,75,'10k',1); s.wire((31,77),(31,80)); s.R('R372',31,82,'4.7k',1); s.wire((31,84),(31,86)); s.gnd(31,86); s.C('C40',52,70,'0.1u',1); s.wire((52,72),(52,78))
s.wire((22,48),(18,48),(18,50)); s.C('C18',18,52,'120p',1); s.wire((18,54),(18,55),(22,55)); s.wire((40,49),(45,49),(45,50)); s.C('C19',45,52,'120p',1); s.wire((45,54),(45,55),(40,55)); s.wire((33,56),(34,56)); s.C('C23',36,56,'75p'); s.wire((38,56),(40,56))
s.wire((31,78),(72,78)); s.wire((64,78),(64,80)); s.C('C52',64,82,'0.1u',1); s.wire((64,84),(64,86)); s.part('POT','P12',64,88,3,True,value='25k',taper='linear',knob='Orange Presence',order=11,set=5); s.wire((66,88),(66,91),(64,91)); s.wire((64,90),(64,92)); s.gnd(64,92)
s.part('SW','LDR19',74,78,**orange); s.wire((76,78),(83,78)); s.R('R275',85,78,'47k'); s.wire((87,78),(94,78)); s.wire((78,78),(78,83),(80,83)); s.part('SW','LDR20',82,83,**clean); s.wire((84,83),(86,83)); s.R('R276',88,83,'47k'); s.wire((90,83),(92,83),(92,78)); s.C('C51',96,78,'0.1u'); s.wire((98,78),(120,78),(120,58))
grids(s,'0.047u',('C24','C25'),('R27','R28'),'BIAS')
quad(s,(('V7','R29','R33'),('V8','R30','R34'),('V9','R31','R35'),('V10','R32','R36')),'6L6GC','1.5k','1k',dict(zp='1.9k',zs='8',lp='8',ll='6m',rp='38',rs='0.12',cp='900p',watts='100',fsat='50'),dict(re='6.46',le='0.6m',fs='110',qms='6',qes='1.1'),'60')
# supplies
s.dy=100
x=rectifier(s,8,60,'346','16/1',(('D1','Silicon','S1',dict(knob='Tube rectifier',order=15,on='open',set='closed')),('V6',dict(model='5U4GB',tweak='perv=1.542e-3'),'S2',dict(knob='Tube rectifier',order=15,set='open'))))
x=rail(s,x,66,(None,'C30','110u','HT1'),(('L','L1',dict(value='4',r='200')),'C31','30u','HT2'),(('R','R40','2.7k'),'C32','30u','C')); s.net(x+8,66,'C',3)
x=dropper(s,x+8,'R41','15k','C33','30u','D'); s.wire((x,66),(x+5,66),(x+5,68)); s.C('C55',x+5,70,'0.005u',1); s.wire((x+5,72),(x+5,74)); s.gnd(x+5,74); s.net(x+13,66,'C',3)
x=dropper(s,x+13,'R42','22k','C34','30u','E')+12
s.part('VAC','V20',x,72,value='52.9',rs='20',freq='60'); s.wire((x,74),(x,76)); s.gnd(x,76); s.wire((x,70),(x,66),(x+2,66)); s.part('D','D3',x+4,66,2,model='1N4007'); s.wire((x+6,66),(x+8,66)); s.R('R43',x+10,66,'825'); s.wire((x+12,66),(x+17,66)); shunt(s,x+14,66,('C','C35','47u')); s.R('R44',x+19,66,'3.3k'); s.wire((x+21,66),(x+34,66)); shunt(s,x+23,66,('C','C36','47u'),('R','R45','22k')); s.net(x+34,66,'BIAS',1)
s.save('21 Mesa Boogie Dual Rectifier.solder',OUT)

# ---------------------------------------------------------------- Starter
s=S('Starter: one gain stage','The smallest complete amp: input, one triode, a volume control and an output. Use it as a starting point for your own design.')
s.part('IN','J1',6,20,rs='1k'); s.wire((8,20),(15,20)); s.R('R1',11,24,'1M',1); s.wire((11,20),(11,22)); s.wire((11,26),(11,28)); s.gnd(11,28)
s.R('R2',17,20,'68k'); s.wire((19,20),(23,20)); s.part('TRIODE','V1',26,20,model='12AX7'); s.R('R3',26,12,'100k',1); s.wire((26,14),(26,17)); s.net(26,8,'B+'); s.wire((26,8),(26,10))
b=cathode_rc(s,26,23,'1.5k','25u','R4','C1'); s.wire((26,b),(26,b+1)); s.gnd(26,b+1)
s.wire((26,16),(32,16)); s.C('C2',34,16,'0.022u'); s.wire((36,16),(41,16),(41,18)); s.part('POT','P1',41,20,3,True,value='1M',taper='audio',mid='15',knob='Volume',order=1,set=7); s.wire((41,22),(41,25)); s.gnd(41,25)
s.wire((43,20),(48,20)); s.part('OUT','OUT1',50,20,fs='60')
s.part('VDC','V9',10,42,value='300',rs='100',mains='follows'); s.net(10,38,'B+'); s.wire((10,38),(10,40)); s.wire((10,44),(10,46)); s.gnd(10,46)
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
    s=S('Roland JC-120 Jazz Chorus',"Stereo, like the amp: left speaker dry, right speaker chorus, mixed only in the air. The default cabinet puts a mic on each speaker, panned apart. In a mono track you hear both mixed.\n\nChannel 2 of a JC-120U, from S. Nagata's traced drawing, revision b (juggbox.blog.jp), checked against revision d. Chorus has a fixed speed and depth. Speed and Depth work only with Vibrato on, which also needs Chorus on. Then the right speaker wobbles in pitch and the left stays dry.\n\nThe chorus is the real circuit: a slow oscillator moves the clock of a 1024-stage delay chip (E-IC3) between treble boost and cut.\n\nSimplified: each power amp is one op-amp with the drawn feedback, on rails that drop from 38 to 35 V when both speakers get their rated 60 W. The preamp's supplies are regulated and stay put. One gain stage (Q30, Q32) feeds both sides, because its twin gets the same signal. The reverb driver is folded into E-IC1A. The FET switches are plain switches. Left out: channel 1, line out, power-up muting, and the circuit that rests the oscillator when you don't play.\n\nNot on the drawing, so estimated: how delay follows the clock voltage (from the clock chip's timing parts), R119, supply voltages (from the zener ratings), transistor and op-amp data, reverb tank and speakers. Not compared with a real amp or a recording.",3)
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
        x=row(s,25,23,('C',ci,'0.068u'),('R',ri,'6.8k')); down(s,x+2,23,'R',rl,'68k'); s.wire((x,23),(43,23)); u=46; opamp(s,ic,u,22,'38','Power amp','-38',mains='follows',sag='2.4',cap='2200u'); s.wire((43,21),(42,21),(42,14),(44,14)); s.R(rf,46,14,'68k'); s.wire((48,14),(51,14),(51,22)); s.wire((49,22),(61,22)); s.wire((42,21),(41,21),(41,27)); s.R(rb,41,29,'3.3k',1); down(s,41,31,'C',cb,'4.7u')
        s.wire((55,22),(55,24)); s.R(rz,55,26,'6.8',1); down(s,55,28,'C',cz,'0.068u'); s.part('SPK',ls,63,23,re='6.4',le='0.6m',fs='80',qms='8',qes='1.1'); s.wire((61,24),(61,27)); s.gnd(61,27); s.wire((58,22),(58,16),(61,16)); s.part('OUT','OUT1' if side=='main' else 'OUT2',63,16,fs='50',side=side)
    # ---- supplies and bias points
    s.dx,s.dy=145,152; s.net(24,22,'CH1'); down(s,24,22,'C','C10B','4.7u'); s.part('VDC','V0',6,20,value=V0,rs='1'); s.wire((6,22),(6,24)); s.gnd(6,24); s.wire((6,18),(6,14)); x=row(s,6,14,('R','R36','680')); s.wire((x,14),(18,14)); down(s,14,14,'C','C11','470u'); s.net(18,14,'VCC',1); x=row(s,18,14,('R','R37','680')); down(s,x+1,14,'C','C21','9.4u'); s.wire((x,14),(x+4,14)); s.net(x+4,14,'VD2',1)
    s.wire((6,14),(6,6)); x=row(s,6,6,('R','R46B','3.3k')); s.wire((x,6),(16,6)); s.net(16,6,'VC2',1); s.wire((13,6),(13,4),(24,4)); down(s,24,4,'C','C5','47u'); s.part('VDC','V1',40,20,value=VF,rs='1'); s.wire((40,22),(40,24)); s.gnd(40,24); s.wire((40,18),(40,14),(44,14)); s.net(44,14,'VCF',1)
    for i,(net,a,b,rail,cap) in enumerate((('B6',('R122','68k'),('R121','150k'),'VCC',None),('B7',('R138','68k'),('R129','68k'),'VCC',('C77','4.7u')),('B8',('R108','68k'),('R102','68k'),'VCC',('C66','4.7u')),('VG',('E-R31','150k'),('E-R35','150k'),'VCC',('E-C19','4.7u')),('VGR',('E-R53','150k'),('E-R47','150k'),'VCC',('E-C33','4.7u')),('VG2',('E-R62','150k'),('E-R61','150k'),'VCF',('E-C39','4.7u')),('VG3',('E-R84','15k'),('E-R85','15k'),'VCF',('E-C59','4.7u')))): bias(s,54+12*i,16,net,a,b,rail,cap)
    s.save('22 Roland JC-120.solder',OUT)
jc120()

# ---------------------------------------------------------------- Fender Tweed Deluxe 5E3
s=S('Fender Tweed Deluxe 5E3','The 1955-60 tweed Deluxe: about 15 W from two cathode-biased 6V6GTs with no negative feedback, a 12AY7 input and a split-load phase inverter. It breaks up early and compresses a lot; Neil Young is its best-known player.\n\nThe volume controls are wired backwards, with the signal into the wipers, so all three knobs work on each other. Turning up the volume of the channel you aren\'t using changes the gain and tone of the other. Link channels sends the guitar into both, like jumpering the inputs.\n\nEvery component value is from Fender\'s 5E3 schematic, which gives no voltages. The live readings should land near the ones Rob Robinette publishes as typical for this circuit: 370 V at the rectifier, screens 318 V, preamp supply 247 V, first stage plates 135 to 138 V and cathodes 1.9 V, second stage plate 164 V, phase inverter 200 V and 45 V, 6V6 cathodes 20 V.\n\nNot on the drawing, so estimated: transformer internals (T1, T2; 8k is the usual primary), and the speaker, which stands for a Jensen P12R.',14)
two_channels(s,('12AY7','V1A','V1B'),'100k',('820','25u','R3','C1'),dict(leak=('R1','R2'),s1=('R4','R5'),s2=('R6','R7'),rp=('R8','R9'),c=('C2','C3')),None,('0.1u','0.1u'),'C')
for y,n,knob,o,st in ((20,'P1','Bright volume',1,6),(48,'P2','Normal volume',2,0)): s.part('POT',n,42,y,1,value='1M',taper='audio',mid='15',knob=knob,order=o,set=st); s.wire((36,y-2),(36,y),(40,y)); s.wire((42,y+2),(42,y+4)); s.gnd(42,y+4)
s.wire((42,46),(42,44),(45,44)); s.net(45,44,'MIX',1); s.wire((42,18),(42,14),(52,14),(52,20),(59,20)); s.wire((52,12),(52,14)); s.net(52,12,'MIX')
s.wire((36,20),(36,30),(38,30)); s.C('C4',40,30,'500p'); s.wire((42,30),(46,30),(46,31)); s.part('POT','P3',46,33,3,True,value='1M',taper='audio',mid='15',knob='Tone',order=3,set=6); s.wire((48,33),(52,33),(52,20)); s.wire((46,35),(46,36)); s.C('C5',46,38,'0.005u',1); s.wire((46,40),(46,41)); s.gnd(46,41)
stage(s,62,20,'V2A','C',('R10','100k'),(('R','R11','1.5k'),('C','C6','25u'))); s.wire((62,16),(68,16)); s.C('C7',70,16,'0.02u'); s.wire((72,16),(74,16),(74,20),(81,20))
s.part('TRIODE','V2B',84,20,model='12AX7'); s.R('R12',84,12,'56k',1); s.net(84,8,'C'); s.wire((84,8),(84,10)); s.wire((84,14),(84,17)); s.R('R13',78,25,'1M',1); s.wire((78,20),(78,23)); s.wire((78,27),(78,29),(84,29)); s.wire((84,23),(84,24)); s.R('R14',84,26,'1.5k',1); s.wire((84,28),(84,31)); s.R('R15',84,33,'56k',1); s.wire((84,35),(84,37)); s.gnd(84,37)
s.wire((84,16),(88,16),(88,12),(90,12)); s.C('C8',92,12,'0.1u'); s.wire((84,24),(88,24),(88,32),(90,32)); s.C('C9',92,32,'0.1u'); s.R('R16',97,16,'220k',1); s.wire((97,12),(97,14)); s.R('R17',97,28,'220k',1); s.wire((97,30),(97,32)); s.wire((97,18),(97,26)); s.wire((97,22),(94,22)); s.gnd(94,22)
for v,y,r in (('V3',12,'R18'),('V4',32,'R19')): s.wire((94,y),(99,y)); s.R(r,101,y,'1.5k'); s.wire((103,y),(105,y)); s.part('PENTODE',v,108,y,model='6V6GT'); s.wire((108,y+3),(108,y+5)); s.net(108,y+5,'K',2); s.wire((111,y),(113,y))
s.wire((113,10),(113,32)); s.net(113,10,'HT2'); s.wire((108,9),(108,7),(116,7),(116,19),(120,19)); s.wire((108,29),(108,27),(116,27),(116,25),(120,25))
s.part('OT','T2',122,22,zp='8k',zs='8',lp='12',ll='20m',rp='350',rs='0.6',cp='400p',watts='15',fsat='70'); s.wire((118,22),(120,22)); s.net(118,22,'HT1',3)
s.wire((124,20),(128,20),(128,21),(132,21)); s.wire((124,24),(128,24),(128,23),(132,23)); s.wire((128,24),(128,26)); s.gnd(128,26); s.part('SPK','LS1',134,22,re='6.4',le='0.6m',fs='95',qms='8',qes='1.1'); s.wire((128,20),(128,14),(132,14)); s.part('OUT','OUT1',134,14,fs='22')
s.net(90,44,'K',3); s.wire((90,44),(97,44)); shunt(s,93,44,('R','R20','250'),('C','C10','25u'))
s.dx=60; s.dy=-10
x=tube_psu(s,'369','110/6.2','5Y3GT','V5',(('C11','16u'),('C12','16u')),('R21','5k')); x=dropper(s,x,'R22','22k','C13','16u','C')
s.save('24 Fender Tweed Deluxe 5E3.solder',OUT)

# ---------------------------------------------------------------- Fender Blues Junior
def retaper(s,**pots):
    """changes the taper of pots already drawn: name=(taper, resistance at half turn in % or None)"""
    for p in s.p:
        if p[1] in pots: t,mid=pots.pop(p[1]); p[6]['taper']=t; p[6].pop('mid',None); p[6].update({'mid':mid} if mid else {})
    assert not pots,pots
s=S('Fender Blues Junior','Fender\'s 15 W practice and club combo, as built from 1995: three 12AX7s, two fixed-bias EL84s, a master volume and a spring reverb driven by op-amps. Volume sets the preamp drive, Master the loudness, and Fat takes R9 out of the second stage\'s cathode circuit for more low end and gain.\n\nEvery component value is from Fender\'s own schematic 049301, revision D (1998), and the live readings should land near its voltages: supplies 329, 307, 267 and 242 V, bias -10.7 V, phase inverter tail 54.4 V, preamp cathodes 1.27 V. With that bias the model\'s EL84s idle at about 13 W each, above their 12 W rating. Later versions (the 2001 board, III and IV) changed some values.\n\nSimplified: the FET that switches Fat is a plain switch, the bridge rectifier is drawn as a full-wave pair, the zener that takes current from the bias supply is a resistor (R58), and the unused half of V2 and the output tubes\' protection diodes are left out.\n\nNot on the drawing, so estimated: transformer internals (T1, T2; the 7.8k primary follows from the signal voltages printed on both sides of T1), the reverb tank and the speaker. The Volume control\'s taper and the tank\'s strength are set by the drawing\'s signal levels.',16)
s.part('IN','J1',4,20,rs='1k'); s.wire((6,20),(8,20)); s.R('R1',10,20,'10k'); s.wire((12,20),(19,20)); shunt(s,15,20,('R','R2','1M')); stage(s,22,20,'V1B','Z',('R3','100k'),(('R','R4','1.5k'),('C','C3','47u')))
s.wire((22,16),(26,16)); s.C('C1',28,16,'0.0022u'); s.wire((30,16),(38,16),(38,18)); volume(s,'R7',38,20,knob='Volume',order=1,set=5,mid='30'); s.wire((38,16),(42,16)); s.C('C2',42,18,'100p',1); s.wire((40,20),(51,20)); shunt(s,46,20,('R','R5','130k'))
stage(s,54,20,'V1A','Z',('R10','100k'),None); s.wire((54,23),(54,25),(62,25)); shunt(s,54,25,('R','R11','1.5k')); series(s,62,25,('C','C4','22u'),('R','R9','100k')); s.wire((62,31),(67,31)); s.part('SW','S1',67,33,1,knob='Fat',order=7,set='open'); s.wire((67,35),(62,35))
s.wire((54,16),(70,16),(70,22)); tmb(s,77,('250p','100k','0.022u','0.022u','250k','250k','25k'),('C25','R6','C11','C13','R8','R28','R29'),(2,3,4),17); retaper(s,R8=('audio','10'),R28=('linear',None),R29=('linear',None))
s.wire((94,16),(96,16)); s.R('R30',98,16,'10k'); s.wire((100,16),(102,16),(102,20),(107,20)); stage(s,110,20,'V2B','Z',('R39','100k'),(('R','R38','1.5k'),))
s.wire((110,16),(114,16)); s.C('C16',116,16,'0.0022u'); s.wire((118,16),(120,16)); s.R('R40',122,16,'430k'); s.wire((124,16),(132,16),(132,18)); shunt(s,127,16,('C','C35','1500p')); volume(s,'R41',132,20,'50k',knob='Master',order=5,set=5); retaper(s,R41=('linear',None)); s.wire((134,20),(138,20)); s.net(138,20,'M',1)
# master volume to the phase inverter, and the reverb beside it
s.dy=46
s.net(4,20,'M',3); s.wire((4,20),(8,20)); s.R('R42',10,20,'220k'); s.wire((12,20),(14,20)); s.C('C19',16,20,'0.033u'); s.wire((18,20),(22,20)); s.net(22,20,'N',1)
s.net(4,34,'M',3); s.wire((4,34),(6,34)); s.C('C20',8,34,'330p'); s.wire((10,34),(12,34)); s.R('R43',14,34,'910k'); s.wire((16,34),(23,34)); shunt(s,19,34,('R','R44','120k')); s.part('OPAMP','U1A',26,35,vcc='15',vee='-15'); s.wire((23,36),(23,44),(38,44),(38,39),(41,39)); series(s,26,44,('R','R45','47'),('C','C21','22u'))
s.wire((29,35),(38,35),(38,37),(41,37)); s.wire((34,35),(34,37)); s.R('R46',34,39,'4.7k',1); s.wire((34,41),(34,44)); s.part('SPRING','RV1',44,38,zin='800',zout='2250',decay='2.2',gain='2'); s.wire((47,39),(48,39),(48,42)); s.gnd(48,42)
s.wire((47,37),(60,37)); shunt(s,52,37,('C','C22','2200p'),('R','R47','470k')); s.R('R48',62,37,'10k'); s.wire((64,37),(67,37)); s.part('OPAMP','U1B',70,38,vcc='15',vee='-15'); s.wire((67,39),(67,46)); par(s,71,46,4,('R','R50','330k'),('C','C24','10p')); s.wire((75,46),(75,38)); s.wire((64,46),(67,46)); series(s,64,46,('R','R49','2k'),('C','C23','0.47u'))
s.wire((73,38),(80,38)); s.C('C12',82,38,'0.015u'); s.wire((84,38),(88,38),(88,40)); volume(s,'R51',88,42,'50k',knob='Reverb',order=6,set=3); retaper(s,R51=('linear',None)); s.wire((88,38),(92,38)); s.C('C26',92,40,'0.0033u',1); s.wire((90,42),(94,42)); s.R('R56',96,42,'470k'); s.wire((98,42),(102,42)); s.net(102,42,'N',1)
# phase inverter and output stage
s.dy=70
ltp(s,'N','Y',('V3B','V3A'),'0.01u','91k','100k','820',('C6','R17','R19','R15','R12','R14'),split=('R18','9.1k')); s.wire((22,56),(26,56)); s.C('C33',28,56,'47p'); s.wire((30,56),(40,56)); s.R('R13',31,75,'33k',1); s.wire((31,77),(31,80)); s.R('R16',31,82,'4.7k',1); s.wire((31,84),(31,86)); s.gnd(31,86); s.C('C7',52,70,'0.1u',1); s.wire((52,72),(52,78)); s.wire((31,78),(56,78)); s.R('R27',58,78,'75k'); series(s,39,78,('R','R26','7.5k'),('C','C5','0.1u'))
grids(s,'0.022u',('C8','C9'),('R21','R22'),'BIAS'); s.wire((76,42),(76,44)); s.wire((76,56),(76,60))
for v,y,g,sc in (('V4',42,'R20','R25'),('V5',60,'R23','R24')):
    s.wire((76,y),(78,y)); s.R(g,80,y,'1.5k'); s.wire((82,y),(87,y)); s.part('PENTODE',v,90,y,model='EL84'); s.wire((90,y+3),(90,y+4)); s.gnd(90,y+4); s.wire((93,y),(95,y)); s.R(sc,97,y,'100'); s.wire((99,y),(102,y))
s.wire((102,42),(102,63)); s.net(102,63,'X',2); s.wire((90,39),(90,38),(106,38),(106,45),(110,45)); s.wire((90,57),(90,55),(106,55),(106,51),(110,51)); s.part('OT','T1',112,48,2,True,zp='7.8k',zs='8',lp='10',ll='20m',rp='300',rs='0.5',cp='400p',watts='15',fsat='75'); s.wire((108,48),(110,48)); s.net(108,48,'B+',3)
s.part('SPK','LS1',126,48,2,True,re='6.4',le='0.6m',fs='95',qms='8',qes='1.1'); s.wire((114,50),(120,50),(120,49),(124,49)); s.wire((114,46),(118,46),(118,47),(124,47)); s.wire((118,46),(118,42),(121,42),(121,43)); s.gnd(121,43); s.wire((120,50),(120,58),(124,58)); s.part('OUT','OUT1',126,58,fs='22'); s.wire((120,58),(120,78),(60,78))
# supplies
s.dy=160
x=rectifier(s,8,20,'270','60/9',(('CR1','Silicon',None,None),)); s.p[[p[1] for p in s.p].index('T1',[p[0] for p in s.p].index('PT'))]=('PT','T2',*s.p[[p[1] for p in s.p].index('T1',[p[0] for p in s.p].index('PT'))][2:])
x=rail(s,x,26,(None,'C15','47u','B+'),(('R','R32','2.2k'),'C17','22u','X'),(('R','R55','10k'),'C18','22u','Y'),(('R','R33','10k'),'C10','22u','Z'))
s.part('VAC','V20',76,32,value='22.3',rs='10',freq='60'); s.wire((76,34),(76,36)); s.gnd(76,36); s.wire((76,30),(76,26),(78,26)); s.part('D','CR7',80,26,2,model='1N4007'); s.wire((82,26),(92,26)); shunt(s,84,26,('C','C28','470u'),('R','R58','1.7k')); s.R('R37',94,26,'33k'); s.wire((96,26),(106,26)); shunt(s,98,26,('C','C14','100u'),('R','R31','22k')); s.net(106,26,'BIAS',1)
s.save('25 Fender Blues Junior.solder',OUT)

# ---------------------------------------------------------------- Ampeg SVT
s=S('Ampeg SVT','The 300 W Super Valve Technology head of the early 1970s, a bass amp: six 6550s, a preamp that stays clean, and tone controls made for bass. It goes with eight 10-inch speakers in a sealed box.\n\nThis is Channel One. Bass select is Cut, Flat or Ultra low, which also scoops the mids. Ultra high lets the treble past the volume control. Midrange boosts to the right and cuts to the left, around the frequency set by Mid select. Bright input is the amp\'s second input jack.\n\nEvery component value is from Joe Piazza\'s redrawings of the 1972 preamp and the 6550 power amp ("svtpre-jp" and "svt6550-jp", drtube.com). They are an owner\'s work of 1996, not Ampeg\'s drawings, and give no voltages. The supplies are set by what technicians report for 6550 SVTs: about 690 V on the plates, 350 V on the screens and 24 mA per output tube. The coil\'s taps (102, 290 and 760 mH, 1.7 ohm) are measurements of an original Ampeg part (J. Frank, "Son of SVP-CL").\n\nThe 12DW7s are drawn as the 12AX7 and 12AU7 halves they consist of, and the 6C4 as half a 12AU7, its twin.\n\nSimplified: Channel Two is only the load it puts on Channel One (R31), the tapped coil is one coil per position, each bank of three output tubes is one part with its resistors combined, and the rectifiers are full-wave pairs.\n\nNot on the drawings, so estimated: transformer internals and winding voltages (T1, T2, V20 to V23), the settings of the bias and balance trimmers (RV1 to RV3) and the pots\' direction. The eight speakers are drawn as one 4 ohm load.',17)
gtr=dict(knob='Bright input',order=8)
s.part('IN','J1',4,20,rs='1k'); s.wire((6,20),(10,20)); s.wire((10,14),(10,26)); s.wire((10,14),(12,14)); s.part('SW','S1A',14,14,**gtr,set='open'); s.wire((16,14),(18,14)); par(s,22,14,-4,('R','R1','100k'),('C','C1','470p')); s.wire((26,14),(30,14),(30,26),(24,26)); s.wire((10,26),(12,26)); s.part('SW','S1B',14,26,**gtr,set='closed',on='open'); s.wire((16,26),(20,26)); s.R('R2',22,26,'47k'); s.wire((18,26),(18,27)); s.part('SW','S1C',18,29,1,**gtr,set='open'); s.wire((18,31),(18,32)); s.gnd(18,32)
s.wire((30,20),(37,20)); shunt(s,33,20,('R','R3','5.6M')); stage(s,40,20,'V1A','E',('R4','220k'),(('R','R5','3.3k'),))
def cf(s,x,y,v,rail,model='12AU7'):
    """cathode follower tube: grid at (x-3,y), cathode wired down to (x,y+6)"""
    s.part('TRIODE',v,x,y,model=model); s.net(x,y-6,rail); s.wire((x,y-6),(x,y-3)); s.wire((x,y+3),(x,y+6))
def two_down(s,x,y,a,b):
    """two resistors from (x,y) to ground, their junction on the wire from (x,y+4) to (x,y+6)"""
    s.R(a[0],x,y+2,a[1],1); s.wire((x,y+4),(x,y+6)); s.R(b[0],x,y+8,b[1],1); s.wire((x,y+10),(x,y+11)); s.gnd(x,y+11)
s.wire((40,16),(47,16)); cf(s,50,16,'V1B','E'); s.R('R6',50,24,'47k',1); s.wire((50,26),(50,27)); s.gnd(50,27); s.wire((50,21),(54,21)); s.C('C2',56,21,'0.1u'); s.wire((58,21),(64,21)); shunt(s,61,21,('R','R7','100k')); s.net(64,21,'IN1',1)
# bass select and volume
s.net(72,10,'IN1',3); s.wire((72,10),(76,10)); s.R('R8',78,10,'150k'); s.wire((80,10),(84,10)); shunt(s,82,10,('C','C4','0.002u')); s.R('R9',86,10,'150k'); s.wire((88,10),(90,10)); s.net(90,10,'LOW',1)
s.net(72,24,'IN1',3); s.wire((72,24),(76,24)); s.C('C3',78,24,'0.002u'); s.wire((80,24),(88,24)); s.net(84,21,'J'); s.wire((84,21),(84,24),(84,26)); two_down(s,84,26,('R10','820k'),('R11','68k')); s.wire((84,31),(81,31)); s.net(81,31,'JK',3); s.C('C5',90,24,'0.002u'); s.wire((92,24),(98,24),(98,26)); s.net(95,21,'VOL'); s.wire((95,21),(95,24))
volume(s,'P1',98,28,knob='Volume',order=1,set=5); retaper(s,P1=('linear',None)); s.wire((100,28),(102,28)); s.net(102,28,'W',1)
bass=dict(positions='3',knob='Bass select',order=3,set='2')
s.part('ROTARY','S3A',114,10,**bass); s.wire((117,10),(119,10)); s.net(119,10,'VOL',1); s.wire((108,7),(111,7)); s.net(108,7,'IN1',3); s.wire((108,9),(111,9)); s.net(108,9,'LOW',3)
s.part('ROTARY','S3B',114,28,**bass); s.wire((117,28),(119,28)); s.net(119,28,'J',1); s.wire((108,25),(111,25)); s.net(108,25,'VOL',3); s.wire((108,27),(111,27)); s.net(108,27,'JK',3)
s.net(72,44,'VOL',3); s.wire((72,44),(74,44)); s.C('C6',76,44,'500p'); s.wire((78,44),(80,44)); s.part('SW','S2',82,44,knob='Ultra high',order=7,set='open'); s.wire((84,44),(88,44)); s.net(88,44,'W',1)
# bass and treble, then the two stages around the midrange control
s.dy=46
s.net(12,20,'W',3); s.wire((12,20),(17,20)); stage(s,20,20,'V3A','E',('R12','47k'),(('R','R13','1.5k'),),model='12AU7'); s.wire((20,16),(24,16)); s.C('C7',26,16,'0.1u'); s.wire((28,16),(34,16),(34,12),(42,12),(68,12),(68,16)); s.wire((42,12),(42,14)); s.R('R14',42,16,'220k',1); s.wire((42,18),(42,20),(42,22))
s.part('POT','P2',42,24,3,True,value='1M',taper='linear',knob='Bass',order=2,set=5); s.wire((42,20),(44,20)); s.C('C8',46,20,'0.001u'); s.wire((48,20),(50,20),(50,24)); s.wire((44,24),(50,24),(50,28),(48,28)); s.C('C9',46,28,'0.01u'); s.wire((44,28),(42,28)); s.wire((42,26),(42,28),(42,30)); s.R('R15',42,32,'22k',1); s.wire((42,34),(42,35)); s.gnd(42,35)
s.wire((50,24),(52,24)); s.R('R16',54,24,'120k'); s.wire((56,24),(62,24),(66,24)); s.part('POT','P3',68,24,1,value='1M',taper='linear',knob='Treble',order=6,set=5); s.C('C10',68,18,'47p',1); s.wire((68,20),(68,22)); s.wire((68,26),(68,28)); s.C('C11',68,30,'470p',1); s.wire((68,32),(68,33)); s.gnd(68,33); s.wire((62,24),(62,27)); s.net(62,27,'T',2)
s.net(76,20,'T',3); s.wire((76,20),(78,20)); s.C('C12',80,20,'0.01u'); s.wire((82,20),(91,20)); stage(s,94,20,'V3B','E',('R17','220k'),None); s.wire((94,23),(94,26)); two_down(s,94,26,('R18','560'),('R19','7.5k')); s.wire((86,20),(86,24)); s.R('R20',86,26,'1M',1); s.wire((86,28),(86,31),(94,31)); s.wire((94,25),(98,25)); s.net(98,25,'K3',1)
s.wire((94,16),(98,16)); s.C('C13',100,16,'0.01u'); s.wire((102,16),(106,16),(106,20),(113,20)); shunt(s,109,20,('R','R21','1M')); stage(s,116,20,'V4A','E',('R22','470k'),(('R','R23','3.3k'),)); s.wire((116,16),(123,16)); cf(s,126,16,'V4B','E'); s.wire((126,22),(126,24)); two_down(s,126,24,('R24','47k'),('R25','6.8k'))
s.wire((126,21),(130,21)); s.R('R26',132,21,'56k'); s.wire((134,21),(137,21)); s.net(137,21,'K3',1); s.wire((126,29),(130,29)); s.C('C14',132,29,'0.1u'); s.wire((134,29),(136,29)); s.R('R27',138,29,'100k'); s.wire((140,29),(142,29)); s.net(142,29,'MIX',1); s.wire((126,29),(122,29)); s.net(122,29,'Q',3)
s.dy=92
s.net(4,20,'K3',3); s.wire((4,20),(6,20)); s.C('C15',8,20,'0.68u'); s.wire((10,20),(12,20)); s.R('R28',14,20,'470'); s.wire((16,20),(20,20)); s.part('POT','P4',22,20,value='50k',taper='linear',knob='Midrange',order=4,set=5); s.wire((24,20),(28,20)); shunt(s,27,20,('R','R29','220k')); s.R('R30',30,20,'620'); s.wire((32,20),(34,20)); s.C('C16',36,20,'0.68u'); s.wire((38,20),(40,20)); s.net(40,20,'Q',1)
s.wire((22,22),(22,30),(46,30)); s.wire((30,30),(30,32)); s.part('L','L1',30,34,1,value='0.76',r='1.7'); s.wire((30,36),(30,38)); s.net(30,38,'M1',2)
for x,l,v,r,c,cv,n,ro in ((38,'L2','0.29','1.1','C17','0.15u','M2','R32'),(46,'L3','0.102','0.6','C18','0.033u','M3','R33')): s.wire((x,30),(x,32)); s.part('L',l,x,34,1,value=v,r=r); s.wire((x,36),(x,39)); s.wire((x,38),(x-4,38),(x-4,39)); s.R(ro,x-4,41,'220k',1); s.wire((x-4,43),(x-4,44)); s.gnd(x-4,44); s.C(c,x,41,cv,1); s.wire((x,43),(x,44)); s.net(x,44,n,2)
s.part('ROTARY','S4',62,38,positions='3',knob='Mid select',order=5,set='2'); s.wire((65,38),(67,38)); s.gnd(67,38)
for i,n in enumerate(('M1','M2','M3')): s.wire((56,33+2*i),(59,33+2*i)); s.net(56,33+2*i,n,3)
s.net(72,20,'MIX',3); s.wire((72,20),(80,20)); shunt(s,76,20,('R','R31','220k')); s.C('C19',82,20,'0.02u'); s.wire((84,20),(91,20)); cf(s,94,20,'V5','E'); two_down(s,94,26,('R35','1k'),('R36','47k')); s.wire((87,20),(87,24)); s.R('R34',87,26,'1M',1); s.wire((87,28),(87,31),(94,31)); s.wire((94,25),(98,25)); s.C('C20',100,25,'0.1u'); s.wire((102,25),(108,25)); shunt(s,105,25,('R','R37','100k')); s.net(108,25,'PA',1)
# power amp: gain stage, split-load inverter, drivers, cathode followers, two banks of three 6550s
s.dy=140
s.net(2,20,'PA',3); s.wire((2,20),(4,20)); s.R('R40',6,20,'1k'); s.wire((8,20),(10,20)); s.R('R41',12,20,'1k'); s.wire((14,20),(31,20)); s.wire((18,20),(18,22)); s.part('D','D1',18,24,1,model='1N4148'); s.wire((22,20),(22,22)); s.part('D','D2',22,24,3,model='1N4148'); s.wire((18,26),(18,27),(22,27),(22,26)); s.gnd(18,27); shunt(s,27,20,('R','R42','470k'))
stage(s,34,20,'V6A','W2',('R43','220k'),None); s.wire((34,23),(34,26)); two_down(s,34,26,('R44','2.2k'),('R45','220')); s.wire((34,31),(38,31)); s.net(38,31,'FB',1); s.wire((34,16),(38,16)); s.C('C21',40,16,'0.1u'); s.wire((42,16),(46,16),(46,20),(55,20)); shunt(s,49,20,('C','C22','120p'))
stage(s,58,20,'V6B','W2',('R46','15k'),None,model='12AU7'); s.wire((58,23),(58,26)); s.R('R47',58,28,'1k',1); s.wire((58,30),(58,32)); s.R('R48',58,34,'10k',1); s.wire((58,36),(58,38)); rheostat(s,'RV3',58,41,'15k','linear',set='2.7'); s.wire((58,43),(58,44)); s.gnd(58,44); s.wire((53,20),(53,24)); s.R('R49',53,26,'1M',1); s.wire((53,28),(53,31),(58,31))
s.wire((58,16),(62,16)); s.C('C23',64,16,'0.1u'); s.wire((66,16),(81,16)); s.wire((58,25),(62,25)); s.C('C24',64,25,'0.1u'); s.wire((66,25),(66,44),(81,44))
for i,(y,a,b,o,r,c,n) in enumerate(((16,'V7A','V7B','V9',50,'C25','BIAS1'),(44,'V8A','V8B','V10',70,'C26','BIAS2'))):
    R=lambda k: f'R{r+k}'
    shunt(s,71,y,('R',R(0),'470k')); stage(s,84,y,a,'H',(R(1),'47k'),(('R',R(2),'1.8k'),),model='12BH7'); s.wire((84,y-4),(88,y-4)); s.C(c,90,y-4,'0.047u'); s.wire((92,y-4),(98,y-4)); s.R(R(3),100,y-4,'150k'); s.wire((102,y-4),(109,y-4)); s.wire((96,y-4),(96,y)); s.R(R(4),96,y+2,'150k',1); s.wire((96,y+4),(96,y+6)); s.net(96,y+6,n,2)
    cf(s,112,y-4,b,'SC',model='12BH7'); s.R(R(5),112,y+4,'47k',1); s.wire((112,y+6),(112,y+8)); s.net(112,y+8,'NEG',2); s.wire((112,y),(118,y)); s.wire((118,y),(118,y+2)); s.R(R(6),120,y+2,'15.7k'); s.wire((122,y+2),(127,y+2)); s.part('PENTODE',o,130,y+2,model='6550',par='3'); s.wire((130,y+5),(130,y+7)); s.R(R(7),130,y+9,'1',1); s.wire((130,y+11),(130,y+12)); s.gnd(130,y+12)
    s.wire((133,y+2),(135,y+2)); s.R(R(8),137,y+2,'7.33'); s.wire((139,y+2),(141,y+2)); s.net(141,y+2,'SC',1); s.wire((130,y-1),(130,y-8),(134,y-8)); s.R(R(9),136,y-8,'3.33'); s.wire((138,y-8),(148-2*i,y-8),(148-2*i,25-6*i),(152,25-6*i))
s.part('OT','T2',154,22,zp='2k',zs='4',lp='10',ll='5m',rp='30',rs='0.05',cp='1200p',watts='300',fsat='40'); s.wire((150,22),(152,22)); s.net(150,22,'HT1',3); s.wire((156,20),(160,20),(160,21),(164,21)); s.wire((156,24),(160,24),(160,23),(164,23)); s.wire((160,24),(160,26)); s.gnd(160,26); s.part('SPK','LS1',166,22,re='3.45',le='0.33m',fs='48',qms='5.31',qes='0.42'); s.wire((160,20),(160,14),(164,14)); s.part('OUT','OUT1',166,14,fs='60')
s.wire((162,21),(162,44),(160,44)); par(s,156,44,4,('R','R90','47k'),('C','C27','120p')); s.wire((150,44),(152,44)); s.net(150,44,'FB',3)
# supplies: plates, then preamp and phase inverter from them; screens and drivers; bias
s.dy=190
x=rectifier(s,8,20,'508','8/0.45',(('D10','Silicon',None,None),)); rail(s,x,26,(None,'C40','52u','HT1'),(('R','R91','8.2k'),'C41','30u','D'),(('R','R92','8.2k'),'C42','40u','E')); s.net(62,26,'D',3); rail(s,62,26,(('R','R93','15k'),'C43','40u','W2'))
def both_halves(s,x,y,v,volts,rs,d,turn):
    """two windings in opposite phase and two diodes, a full-wave supply arriving at (x+14,y); turn=2 makes it negative"""
    for k,(n,dn,yy) in enumerate(zip(v,d,(0,12))): X=x+4-4*k; s.part('VAC',n,X,y+yy+4,2*k,value=volts,rs=rs,freq='60'); s.wire((X,y+yy+6),(X,y+yy+7)); s.gnd(X,y+yy+7); s.wire((X,y+yy+2),(X,y+yy),(x+6,y+yy)); s.part('D',dn,x+8,y+yy,turn,model='1N4007'); s.wire((x+10,y+yy),(x+12,y+yy))
    s.wire((x+12,y+12),(x+12,y),(x+14,y))
both_halves(s,84,26,('V20','V21'),'256','100',('D11','D12'),0); rail(s,98,26,(None,'C44','100u','SC'),(('R','R94','1k'),'C45','40u','H'))
both_halves(s,116,26,('V22','V23'),'125','200',('D13','D14'),2); s.wire((130,26),(138,26)); shunt(s,133,26,('C','C46','90u')); s.net(138,26,'NEG',1)
for x,k,n in ((150,1,'BIAS1'),(162,2,'BIAS2')): s.net(x,12,'NEG'); s.wire((x,12),(x,14)); s.R(f'R{94+2*k-1}',x,16,'39k',1); s.wire((x,18),(x,20)); s.part('POT',f'RV{k}',x,22,3,True,value='15k',taper='linear',set='7.7'); s.wire((x,24),(x,26)); s.R(f'R{94+2*k}',x,28,'22k',1); s.wire((x,30),(x,31)); s.gnd(x,31); s.wire((x+2,22),(x+4,22)); s.net(x+4,22,n,1)
s.save('26 Ampeg SVT.solder',OUT)

# ---------------------------------------------------------------- Marshall Silver Jubilee 2555
s=S('Marshall Silver Jubilee 2555','The 100 W head Marshall made in 1987 for its 25th year in amps. Unlike a JCM800 it has no cathode follower, it clips the lead sound with LEDs and diodes, and its tone controls come after all the gain stages. Lead is the footswitch, Rhythm clip is the pull switch on the Gain knob, and Low power runs the EL34s as triodes at about half power.\n\nEvery component value is from Marshall\'s own 2555 drawings (amp issue 3 and power supply issue 2, June 1988). They print no voltages.\n\nLeft out: the effects loop with nothing plugged in, the DI output and the relay\'s own supply. The relay is drawn as plain switches. The drawing shows a line from the input jack\'s ground to the top of the Gain control; taken literally it would silence the amp, so it is read as the shield of a cable.\n\nNot on the drawings, so estimated: transformer, choke and speaker internals, winding voltages (V20, V21, as in the 2203) and the bias trimmer setting (RV1). The LEDs are ordinary red ones. The feedback comes off the 4 ohm tap, so the 16 ohm 4x12 is drawn at its 4 ohm equivalent, which loads the tubes identically.',8)
lead=dict(knob='Lead',order=7,set='open',on='open'); rhythm=dict(knob='Lead',order=7,set='closed')
s.part('IN','J1',4,20,rs='1k'); s.wire((6,20),(9,20)); s.C('C2',11,20,'0.047u'); s.wire((13,20),(17,20)); shunt(s,15,20,('R','R2','1M')); s.R('R25',19,20,'68k'); s.wire((21,20),(25,20))
stage(s,28,20,'V1A','W',('R26','100k'),(('R','R1','2.7k'),('C','C1','0.68u'))); s.wire((28,16),(32,16),(36,16)); s.wire((32,16),(32,18)); s.C('C33',32,20,'47p',1); s.wire((32,22),(32,25))
s.C('C3',38,16,'0.022u'); s.wire((40,16),(44,16),(48,16)); s.wire((44,16),(44,18)); volume(s,'VR1',44,20,knob='Gain',order=5,set=7); s.wire((48,16),(48,16)); s.C('C5',48,18,'1n',1); s.wire((46,20),(48,20)); s.wire((48,20),(50,20)); s.R('R27',52,20,'100k'); s.wire((54,20),(57,20)); s.wire((57,20),(61,20))
s.wire((57,20),(57,22)); s.R('R6',57,24,'220k',1); s.wire((57,26),(57,40))
stage(s,64,20,'V1B','W',('R28','100k'),(('R','R3','1.5k'),('C','C4','10u'))); s.wire((64,9),(69,9),(69,10)); s.C('C19',69,12,'470p',1); s.wire((69,14),(69,15),(64,15))
s.wire((64,16),(72,16)); s.C('C20',74,16,'0.022u'); s.wire((76,16),(80,16)); s.wire((80,16),(84,16)); s.R('R29',86,16,'47k'); s.wire((80,16),(80,22)); s.R('R7',80,24,'220k',1); s.wire((80,26),(80,40))
# lead path: clipping diodes and Lead Master. The relay grounds this node for rhythm, and the other one for lead
s.wire((88,16),(116,16),(116,18)); series(s,92,16,('SW','RL1A',lead)); s.wire((98,16),(98,17)); s.part('D','LED3',98,19,1,model='LED Red'); s.wire((98,21),(98,22)); s.wire((98,22),(98,23)); s.part('D','D1',98,25,1,model='1N4007'); s.wire((98,27),(98,29)); s.part('D','D2',98,31,1,model='1N4007'); s.wire((98,33),(98,34)); s.gnd(98,34)
s.wire((104,16),(104,17)); s.part('D','LED2',104,19,3,model='LED Red'); s.wire((104,21),(104,22)); s.wire((104,22),(104,23)); s.wire((98,22),(104,22)); s.part('D','D3',104,25,3,model='1N4007'); s.wire((104,27),(104,34)); s.gnd(104,34); shunt(s,110,16,('C','C21','1n'))
s.part('POT','VR2',116,20,3,True,value='220k',taper='linear',knob='Lead Master',order=6,set=7); s.wire((116,22),(116,25)); s.gnd(116,25); s.wire((118,20),(120,20)); s.R('R11',122,20,'47k'); s.wire((124,20),(128,20)); s.wire((128,20),(139,20))
# rhythm path, with its own clipping diodes on a switch
s.wire((57,40),(120,40)); series(s,86,40,('SW','RL1B',rhythm)); s.R('R8',122,40,'10k'); s.wire((124,40),(126,40)); s.R('R10',128,40,'100k'); s.wire((130,40),(134,40)); s.net(134,40,'G',1); s.net(133,18,'G'); s.wire((133,18),(133,20))
s.wire((128,20),(128,22)); s.R('R9',128,24,'47k',1); s.wire((128,26),(128,28)); s.wire((128,28),(133,28)); s.wire((133,28),(138,28)); s.C('C6',128,30,'2200p',1); s.part('D','D4',133,30,1,model='1N4007'); s.part('D','D5',138,30,3,model='1N4007'); s.wire((128,32),(133,32)); s.wire((133,32),(138,32)); s.wire((133,32),(133,33)); s.gnd(133,33)
s.wire((128,28),(124,28)); s.part('SW','S1',122,28,knob='Rhythm clip',order=8,set='open'); s.wire((120,28),(119,28),(119,40))
stage(s,142,20,'V2A','A',('R35','100k'),(('R','R32','1.5k'),)); s.wire((142,16),(146,16)); s.C('C24',148,16,'0.1u'); s.wire((150,16),(154,16)); s.wire((154,16),(156,16)); s.wire((154,16),(154,4),(148,4)); s.R('R12',146,4,'1M'); s.wire((144,4),(137,4),(137,20))
s.R('R34',158,16,'100k'); s.wire((160,16),(166,16)); shunt(s,163,16,('R','R33','10k')); s.C('C25',168,16,'0.1u'); s.wire((170,16),(174,16),(174,20),(181,20)); shunt(s,177,20,('R','R36','1M'))
stage(s,184,20,'V2B','A',('R38','220k'),(('R','R37','470'),)); s.wire((184,16),(190,16)); s.net(190,16,'TONE',1)
# tone controls: Bass is two pots on one shaft
s.dy=48
s.net(6,16,'TONE',3); s.wire((6,16),(12,16)); s.wire((12,16),(16,16)); s.wire((12,16),(12,18)); s.C('C27',12,20,'0.1u',1); s.wire((12,22),(12,24)); s.part('POT','VR6B',12,26,3,True,value='1M',taper='audio',mid='15',knob='Bass',order=2,set=5); s.wire((12,28),(12,30)); s.R('R16',12,32,'100k',1); s.wire((12,34),(12,36)); s.gnd(12,36)
s.C('C26',18,16,'4700p'); s.wire((20,16),(22,16)); s.wire((14,26),(22,26),(22,16)); s.wire((22,16),(26,16)); s.wire((26,16),(30,16)); s.C('C8',32,16,'220p'); s.wire((34,16),(42,16)); s.wire((42,16),(48,16),(48,18))
s.wire((26,16),(26,18)); s.R('R13',26,20,'100k',1); s.wire((26,22),(26,24)); s.wire((26,24),(28,24)); s.C('C9',30,24,'0.1u'); s.wire((32,24),(34,24)); s.R('R14',36,24,'10k'); s.wire((38,24),(48,24)); s.wire((26,24),(26,28)); s.C('C10',26,30,'0.01u',1); s.wire((26,32),(26,47),(45,47),(45,40),(44,40))
s.wire((42,16),(42,30)); s.C('C11',42,32,'470p',1); s.wire((42,34),(42,38)); s.part('POT','VR5',42,40,3,True,value='100k',taper='audio',mid='15',knob='Middle',order=3,set=6); s.wire((42,42),(42,44)); s.gnd(42,44)
s.part('POT','VR4',48,20,3,True,value='220k',taper='linear',knob='Treble',order=4,set=6); s.wire((48,22),(48,24)); s.wire((48,24),(48,26)); s.wire((48,24),(54,24)); shunt(s,54,24,('C','C7','2200p')); s.R('R15',48,28,'100k',1); s.wire((48,30),(48,35)); rheostat(s,'VR6A',48,38,'1M','audio',knob='Bass',order=2,set=5); s.wire((48,40),(48,42)); s.gnd(48,42)
s.wire((50,20),(60,20),(60,22)); volume(s,'VR3',60,24,knob='Output Master',order=9,set=7); s.wire((62,24),(66,24)); s.net(66,24,'Y',1)
# phase inverter, output stage with its pentode/triode switch
s.dy=60
ltp(s,'Y','P',('V3A','V3B'),'0.022u','82k','100k','470',('C28','R45','R46','R40','R39','R41'))
s.R('R17',31,75,'10k',1); s.wire((31,77),(31,80)); s.R('R20',31,82,'4.7k',1); s.wire((31,84),(31,87)); s.C('C29',52,70,'0.1u',1); s.wire((52,72),(52,78)); s.wire((31,78),(56,78)); s.R('R44',58,78,'100k')
s.wire((31,78),(24,78)); s.C('C14',22,78,'0.1u'); s.wire((20,78),(14,78),(14,80)); s.part('POT','VR7',14,82,3,True,value='22k',taper='linear',knob='Presence',order=1,set=4); s.wire((16,82),(16,85),(14,85)); s.wire((14,84),(14,87),(31,87)); s.wire((31,87),(31,88)); s.R('R19',31,90,'10',1); s.wire((31,92),(31,93)); s.gnd(31,93)
grids(s,'0.022u',('C30','C31'),('R21','R22'),'BIAS'); s.wire((62,44),(62,48)); s.C('C15',62,50,'47p',1); s.wire((62,52),(62,56))
quad(s,(('V4','R58','R54'),('V5','R59','R53'),('V6','R60','R55'),('V7','R61','R56')),'EL34','5.6k','1.5k',dict(zp='1.7k',zs='4',lp='8.8',ll='5m',rp='32',rs='0.08',cp='1n',watts='100',fsat='55'),dict(re='3.23',le='0.3m',fs='110',qms='6',qes='1.1'),'32',triode=('G2A','G2B','PA','PB'))
s.wire((120,58),(120,78),(60,78))
for y,g,p,n in ((36,'G2A','PA','A'),(44,'G2B','PB','B')):
    s.net(140,y,'HT2',3); s.wire((140,y),(142,y)); s.part('SW','S3'+n,144,y,knob='Low power',order=10,set='closed',on='open'); s.wire((146,y),(149,y)); s.wire((149,y),(152,y)); s.net(149,y-2,g); s.wire((149,y-2),(149,y)); s.part('SW','S3'+n+'2',154,y,knob='Low power',order=10,set='open'); s.wire((156,y),(158,y)); s.net(158,y,p,1)
s.dy=70
bridge(s,'354','19/1.2',('D11','D6','D12','D7')); s.wire((28,94),(36,94)); rail(s,36,94,(None,'C36','100u','HT1'),(('L','L1',dict(value='4',r='100')),'C41B','50u','HT2'),(('R','R51','10k'),'C41A','50u','P'),(('R','R50','10k'),'C40B','50u','A'),(('R','R49','10k'),'C40A','50u','W'))
marshall_bias(s,'47k',n=('R48','D10','C17','R47','C16','R23'))
s.save('27 Marshall Silver Jubilee 2555.solder',OUT)

# ---------------------------------------------------------------- Laney Supergroup LA100BL
s=S('Laney Supergroup LA100BL','A 100 W Laney Supergroup Mk1 as built in 1969, the kind of amp Tony Iommi played on the first Black Sabbath records. It is close to a Marshall Super Lead. The differences: both channels are voiced the same, apart from one small treble cap in the mixer, the treble cap of the tone controls is smaller, the output tubes run on a much higher voltage, and less feedback is taken off a higher tap. Link channels sends the guitar into both channels, like jumpering the inputs.\n\nEvery component value is from a schematic an owner drew from a 1969 amp in 2008 (vddj, published by Ico van Diemen at drtube.com). No Laney factory drawing was found, and these amps are known to vary. The drawing gives 600 V for the high voltage and -54 V for the bias; here the bias is about -59 V, because at -54 V the simulated EL34s would idle above their 25 W limit.\n\nNot on the drawing, so estimated: transformer, choke and speaker internals, winding voltages (V20, V21), the output transformer\'s 3.2k and the pot tapers. The default cabinet, with Celestion G12H Anniversary speakers, is a stand-in: Laney used Goodmans, for which no published data was found.',20)
two_channels(s,('12AX7','U1B','U1A'),'100k',(('1.5k','25u','R8','C7'),('1.5k','25u','R13','C8')),dict(leak=('R6','R11'),s1=('R4','R5'),s2=('R9','R10'),rp=('R7','R12'),c=('C10','C11')),(('P1','Treble volume',2,6),('P2','Bass volume',1,4),'1M'),('0.022u','0.022u'),'HT5')
s.wire((38,20),(44,20)); s.R('R15',46,20,'470k'); s.wire((44,20),(44,24)); s.C('C12',46,24,'270p'); s.wire((48,24),(48,20)); s.wire((48,20),(55,20)); s.wire((51,20),(51,23)); s.net(51,23,'MIX',2); s.wire((38,48),(42,48)); s.R('R16',44,48,'470k'); s.wire((46,48),(49,48)); s.net(49,48,'MIX',1)
follower(s,58,'U2B','U2A','100k','820','100k','HT4',('R17','R18','R19'))
tmb(s,75,('270p','56k','0.022u','0.022u','250k','1M','22k'),('C13','R20','C14','C15','R23','R24','R25'),(5,3,4),17); s.net(92,16,'Y',1)
s.dy=22
ltp(s,'Y','HT3',('U3B','U3A'),'0.022u','82k','100k','470',('C16','R29','R30','R28','R26','R27')); presence_tail(s,'10k','R22','R37','C18',6,value='3.3k')
s.C('C17',52,70,'0.022u',1); s.wire((52,72),(52,78)); s.wire((31,78),(56,78)); s.R('R21',58,78,'100k'); s.wire((33,56),(34,56)); s.C('C19',36,56,'47p'); s.wire((38,56),(40,56))
grids(s,'0.1u',('C20','C21'),('R32','R31'),'BIAS')
quad(s,(('U7','R36','R43'),('U6','R35','R42'),('U5','R34','R41'),('U4','R33','R40')),'EL34','10k','470',dict(zp='3.2k',zs='16',lp='14',ll='7m',rp='50',rs='0.3',cp='1n',watts='110',fsat='50'),dict(re='12.8',le='1.1m',fs='75',qms='8',qes='0.9'),'110')
s.wire((120,58),(120,78),(60,78))
s.dy=30
bridge(s,'456','25/1.0',('D1','D3','D5','D7')); s.wire((28,94),(36,94)); rail(s,36,94,(None,'C1','33u','HT1'),(('L','T1',dict(value='20',r='200')),'C24','16.5u','HT2'),(('R','R39','2.7k'),'C22','16.5u','HT3')); s.wire((56,94),(59,94)); s.R('R38',61,94,'22k'); s.wire((63,94),(66,94)); s.net(66,92,'HT4'); s.wire((66,92),(66,94)); rail(s,66,94,(('R','R14','10k'),'C9','15u','HT5'))
s.dy=58; simple_bias(s,92,('R3','56k'),('C6','10u'),None,('R2','12k'),'D9','V21','84',on='V20')
s.save('28 Laney Supergroup LA100BL.solder',OUT)

# ---------------------------------------------------------------- Sunn Model T
s=S('Sunn Model T','The first Model T of 1973, rated 150 W: the loud, thick amp behind much doom and stoner rock. The preamp follows the tweed Bassman and the Marshalls, with a second stage that has its cathode bypassed. Behind it are four 6550s in an ultralinear output stage: their screens are fed from taps on the output transformer. Link channels is the Both input.\n\nEvery component value is from Sunn\'s own drawing D-1029 (revision A, September 1973). Its voltages with no signal: first stage plates 227 and 232 V, second stage plate 203 V, follower 205 V, phase inverter plates 271 and 251 V, output tube plates 507 V, bias -53 to -55 V, supplies 519, 419 and 351 V. The cap across R13 (C21, 22 uF) is written onto the drawing by hand.\n\nLeft out: the line output, the standby and polarity switches and the hum balance control.\n\nNot on the drawing, so estimated: transformer, choke and speaker internals, the voltage of the bias tap (V20, drawn as its own winding) and the bias setting (R44, set to give -55 V). The output transformer\'s 2.5k and its 40 % screen taps are one owner\'s figures. The two chokes in parallel are drawn as one. At Sunn\'s bias the simulated 6550s idle close to their 42 W limit. The default cabinet, with Jensen C12N speakers, is a stand-in: the 412S had Sunn\'s own alnico speakers, for which no published data was found.',21)
s.part('IN','J3',4,20,rs='1k'); s.wire((6,20),(10,20)); s.net(8,17,'GTR'); s.wire((8,17),(8,20)); s.net(1,48,'GTR',3); s.wire((1,48),(2,48)); s.part('SW','S1A',4,48,knob='Link channels',order=20,set='closed'); s.wire((6,48),(8,48)); s.wire((8,48),(10,48)); series(s,8,48,('SW','S1B',dict(knob='Link channels',order=20,set='open',on='open')))
for y,t,rs,rl,rp,cp,pot,knob,o,st in ((20,'V1A','R1','R2','R6','C2','R8','Brite',2,6),(48,'V1B','R4','R3','R7','C3','R9','Normal',1,4)):
    s.R(rs,12,y,'68k'); s.wire((14,y),(19,y)); shunt(s,16,y,('R',rl,'1M')); s.part('TRIODE',t,22,y,model='12AX7'); s.R(rp,22,y-8,'100k',1); s.wire((22,y-12),(22,y-10)); s.net(22,y-12,'C'); s.wire((22,y-6),(22,y-3)); s.wire((22,y-4),(26,y-4)); s.C(cp,28,y-4,'0.022u'); s.wire((30,y-4),(36,y-4),(36,y-2)); s.part('POT',pot,36,y,3,True,value='1M',taper='linear',knob=knob,order=o,set=st); s.wire((36,y+2),(36,y+5)); s.gnd(36,y+5)
b=cathode_rc(s,22,23,'680','250u','R5','C1'); s.wire((22,b),(22,b+1)); s.gnd(22,b+1); s.wire((22,25),(19,25)); s.net(19,25,'KV1',3); s.wire((22,51),(22,53)); s.net(22,53,'KV1',2)
s.wire((38,20),(44,20)); s.R('R10',46,20,'470k'); s.wire((44,20),(44,24)); s.C('C4',46,24,'470p'); s.wire((48,24),(48,20)); s.wire((48,20),(55,20)); s.wire((51,20),(51,23)); s.net(51,23,'MIX',2); s.wire((38,48),(42,48)); s.R('R11',44,48,'470k'); s.wire((46,48),(49,48)); s.net(49,48,'MIX',1)
follower(s,58,'V2A','V2B','100k','820','100k','C',('R12','R13','R14'),bypass=('C21','22u'))
tmb(s,75,('270p','56k','0.022u','0.022u','250k','1M','25k'),('C5','R17','C6','C7','R15','R16','R18'),(5,3,4),17,bass=dict(taper='linear')); s.wire((92,16),(94,16),(94,18)); s.part('POT','R19',94,20,3,True,value='1M',taper='linear',knob='Volume',order=6,set=4); s.wire((94,22),(94,25)); s.gnd(94,25); s.wire((96,20),(99,20)); s.net(99,20,'Y',1)
s.dy=22
ltp(s,'Y','B',('V3A','V3B'),'0.022u','82k','120k','470',('C8','R27','R28','R23','R21','R24')); s.R('R22',31,75,'4.7k',1); s.wire((31,77),(31,80)); s.R('R26',31,82,'10k',1); s.wire((31,84),(31,86)); s.gnd(31,86)
s.C('C10',52,70,'0.1u',1); s.wire((52,72),(52,78)); s.wire((31,78),(56,78)); s.R('R20',58,78,'22k'); s.wire((33,56),(34,56)); s.C('C11',36,56,'270p'); s.wire((38,56),(40,56))
s.wire((31,78),(24,78)); s.C('C9',22,78,'0.022u'); s.wire((20,78),(10,78),(10,82),(12,82)); s.wire((14,84),(12,84),(12,82)); s.wire((14,80),(17,80),(17,82)); s.gnd(17,82); s.part('POT','R25',14,82,1,value='25k',taper='reverse audio',mid='15',knob='Presence',order=7,set=4)
grids(s,'0.25u',('C12','C13'),('R29','R30'),'BIAS',leak='100k')
def quad_ul(s,tubes,model,stop,screen,plate,ot,spk,fs):
    """quad() with plate resistors and the screens on the transformer's taps. tubes: (name, grid, screen and plate resistors)"""
    s.wire((76,34),(76,46)); s.wire((76,56),(76,70))
    for (v,rg,rs,rp),y in zip(tubes,(34,46,58,70)):
        s.wire((76,y),(79,y)); s.R(rg,81,y,stop); s.wire((83,y),(87,y)); s.part('PENTODE',v,90,y,model=model); s.wire((90,y+3),(90,y+4)); s.gnd(90,y+4)
        s.wire((90,y-3),(90,y-5),(94,y-5)); s.R(rp,96,y-5,plate); s.wire((98,y-5),(106,y-5)); s.wire((93,y),(95,y)); s.R(rs,97,y,screen); s.wire((99,y),(102,y))
    s.wire((102,34),(102,46),(110,46)); s.wire((102,70),(102,50),(110,50)); s.wire((106,29),(106,45),(110,45)); s.wire((106,65),(106,51),(110,51)); s.part('OTUL','T1',112,48,2,True,**ot); s.wire((108,48),(110,48)); s.net(108,48,'A',3)
    s.part('SPK','LS1',126,48,2,True,**spk); s.wire((114,50),(120,50),(120,49),(124,49)); s.wire((114,46),(118,46),(118,47),(124,47)); s.wire((118,46),(118,42),(121,42),(121,43)); s.gnd(121,43); s.wire((120,50),(120,58),(124,58)); s.part('OUT','OUT1',126,58,fs=fs)
quad_ul(s,(('V4','R31','R36','R35'),('V5','R32','R37','R38'),('V6','R33','R40','R39'),('V7','R34','R41','R42')),'6550','1k','1.5k','47',dict(zp='2.5k',zs='16',tap='40',lp='12',ll='5m',rp='40',rs='0.25',cp='1n',watts='150',fsat='40'),dict(re='12.8',le='1.1m',fs='75',qms='8',qes='0.9'),'90')
s.wire((120,58),(120,78),(60,78))
s.dy=50
x=rectifier(s,8,68,'415','12/0.7',(('CR2','Silicon',None,None),),name='T2'); rail(s,x,74,(None,'C17','20u','HT1'),(('L','L3',dict(value='2',r='50')),'C18','20u','A'),(('R','R46','10k'),'C19','80u','B'),(('R','R47','10k'),'C20','80u','C'))
s.net(84,74,'BIAS',3); s.wire((84,74),(90,74)); shunt(s,86,74,('C','C16','50u')); s.part('POT','R44',92,74,1,value='10k',taper='linear',set=5); s.wire((92,76),(92,78)); s.R('R45',92,80,'18k',1); s.wire((92,82),(92,84)); s.gnd(92,84)
s.wire((92,72),(92,70),(98,70)); s.wire((98,70),(104,70)); shunt(s,98,70,('C','C15','50u')); s.part('D','CR1',106,70,model='1N4007'); s.wire((108,70),(110,70)); s.R('R43',112,70,'330'); s.wire((114,70),(118,70),(118,72)); s.part('VAC','V20',118,74,value='54.5',rs='10',freq='60'); s.wire((118,76),(118,78)); s.gnd(118,78)
s.save('29 Sunn Model T.solder',OUT)

# ---------------------------------------------------------------- blocks for the four boutique amps
def plate_stack(s,v,n,bright,knobs=('Treble','Bass','Middle','Volume','Bright'),order=(3,5,4,1,2),sets=(5,3,6,6,2)):
    """tone stack fed straight from the plate at (22,16), bass and middle as variable resistors, then the volume control with a three-way bright switch; output at (72,20).
    v: treble cap, slope R, bass cap, mid cap, treble, bass, middle pots with the bass taper. n: names of the same seven, the volume and the switch. bright: caps of positions 2 and 3"""
    k=[dict(knob=a,order=b,set=c) if a else dict(set=c) for a,b,c in zip(knobs,order,sets)]
    s.wire((22,16),(32,16),(32,18)); s.wire((32,16),(32,12),(36,12)); s.C(n[0],38,12,v[0]); s.wire((40,12),(44,12),(44,14)); s.part('POT',n[4],44,16,3,True,value=v[4],taper='linear',**k[0]); s.wire((44,18),(44,24))
    s.R(n[1],32,20,v[1],1); s.wire((32,22),(36,22)); s.C(n[2],38,22,v[2]); s.wire((40,22),(44,22)); rheostat(s,n[5],44,26,v[5],v[7],**k[1]); s.wire((44,28),(44,35)); s.wire((32,22),(32,34),(36,34)); s.C(n[3],38,34,v[3]); s.wire((40,34),(44,34)); rheostat(s,n[6],44,37,v[6],'linear',**k[2]); s.wire((44,39),(44,41)); s.gnd(44,41)
    s.wire((46,16),(56,16),(56,18)); volume(s,n[7],56,20,**k[3]); s.wire((56,16),(56,6),(58,6)); s.C(bright[0][0],60,6,bright[0][1]); s.wire((62,6),(65,6)); s.wire((56,10),(58,10)); s.C(bright[1][0],60,10,bright[1][1]); s.wire((62,10),(63,10),(63,8),(65,8)); s.part('ROTARY',n[8],68,9,positions='3',**k[4]); s.wire((71,9),(72,9),(72,20)); s.wire((58,20),(72,20))
def presence_shunt(s,x,y,pot,v,cap,knob='Presence',order=9,setting=4,taper='linear'):
    """from a feedback node at (x,y) to ground: a pot with less resistance clockwise, then parts in series"""
    s.wire((x,y),(x,y+2)); s.part('POT',pot,x,y+4,3,True,value=v,taper=taper,**({'mid':'15'} if taper=='audio' else {}),knob=knob,order=order,set=setting); s.wire((x+2,y+4),(x+2,y+7),(x,y+7)); s.wire((x,y+6),(x,y+7)); series(s,x,y+7,*cap)
def neg_trim(s,x,y,vac,feed,cap,trim,foot,d='D2'):
    """half-wave negative supply with a trimmer above its load resistor: BIAS is the wiper. trim: (name, value, setting)"""
    s.wire((x,y),(x+15,y)); s.part('POT',trim[0],x,y+4,3,True,value=trim[1],taper='linear',set=trim[2]); s.wire((x,y),(x,y+2)); s.wire((x+2,y+4),(x+4,y+4)); s.net(x+4,y+4,'BIAS',1); s.wire((x,y+6),(x,y+8)); s.R(foot[0],x,y+10,foot[1],1); s.wire((x,y+12),(x,y+14)); s.gnd(x,y+14)
    shunt(s,x+11,y,('C',cap[0],cap[1])); s.part('D',d,x+17,y,model='1N4007'); s.wire((x+19,y),(x+21,y)); s.R(feed[0],x+23,y,feed[1]); s.wire((x+25,y),(x+28,y),(x+28,y+2)); s.part('VAC',vac[0],x+28,y+4,value=vac[1],rs='20',freq='60'); s.wire((x+28,y+6),(x+28,y+8)); s.gnd(x+28,y+8)
def plate_cap(s,x,y,n,v):
    """capacitor across the plate resistor of stage(x,y)"""
    s.wire((x,y-11),(x+4,y-11),(x+4,y-10)); s.C(n,x+4,y-8,v,1); s.wire((x+4,y-6),(x+4,y-5),(x,y-5))

# ---------------------------------------------------------------- Dumble Overdrive Special
s=S('Dumble Overdrive Special','The Los Angeles amp Alexander Dumble built one at a time, no two quite the same. This is one particular 100 W example from late 1997 with the "skyline" tone controls. The Overdrive switch adds two more gain stages after the clean ones, with their own level.\n\nComponent values and voltages were measured by an owner with the epoxy removed: "1997 Humble Overdraft Specimen", revision 1.2, with that person\'s notes. It gives 465 V at HT1, 458 V at HT2, 433 V at P, 361 V at B4, 323 V at B5 and -40.7 V bias. The drawing marks some parts as probable: here R20 and C15. The bleeder resistors are drawn as one, R44, sized to match those readings. Two readings are swapped on the drawing: the voltages fit 2.2k at V1A\'s cathode (R7), as the notes say, and 3.3k at V1B\'s.\n\nInside the amp and not on the panel: the trimmers before the overdrive (TR1) and for its tone (TR2, TR3, TR4). Their settings are a guess; Dumble set them for each player.\n\nLeft out: the effects loop, reverb, FET input and tone switches. Not on the drawing, so estimated: transformer internals, winding voltages (T1, V20) and the speaker, here an EVM12L.',13)
clean=dict(knob='Overdrive',order=6,set='closed',on='open'); od=dict(knob='Overdrive',order=6,set='open')
s.part('IN','J1',4,20,rs='1k'); s.wire((6,20),(11,20)); shunt(s,8,20,('R','R1','1M')); s.R('R2',13,20,'22k'); s.wire((15,20),(19,20)); stage(s,22,20,'V1B','B5',('R3','220k'),(('R','R4','3.3k'),('C','C1','5u')))
s.wire((22,16),(32,16),(32,18)); s.wire((32,16),(32,12),(36,12)); s.C('C2',38,12,'330p'); s.wire((40,12),(44,12),(44,14)); s.part('POT','P2',44,16,3,True,value='250k',taper='linear',knob='Treble',order=2,set=5); s.wire((44,18),(44,24))
s.R('R5',32,20,'150k',1); s.wire((32,22),(36,22)); s.C('C3',38,22,'0.1u'); s.wire((40,22),(50,22),(50,24)); rheostat(s,'P4',44,26,'500k','audio',knob='Bass',order=4,set=5); s.C('C4',50,26,'0.001u',1); s.wire((50,28),(50,29),(44,29)); s.wire((44,28),(44,30)); s.R('R6',44,32,'9.8k',1); s.wire((44,34),(44,36)); s.gnd(44,36)
s.wire((32,22),(32,30),(34,30)); s.C('C5',36,30,'0.01u'); s.wire((38,30),(38,32)); rheostat(s,'P3',38,34,'250k','audio',knob='Middle',order=3,set=5); s.wire((38,36),(38,38)); s.gnd(38,38)
s.wire((46,16),(56,16),(56,18)); volume(s,'P1',56,20,knob='Volume',order=1,set=5); s.wire((58,20),(62,20)); par(s,66,20,-4,('R','R8','220k'),('C','C6','390p')); s.wire((70,20),(77,20)); stage(s,80,20,'V1A','B5',('R9','150k'),(('R','R7','2.2k'),('C','C7','5u')))
s.wire((80,16),(86,16)); s.C('C8',88,16,'0.047u'); s.wire((90,16),(101,16)); s.wire((94,16),(94,12)); s.net(94,12,'TO OD'); s.wire((98,16),(98,18)); volume(s,'P5',98,20,knob='Master',order=5,set=5); s.C('C9',103,16,'47p'); s.wire((105,16),(106,16),(106,20)); s.wire((100,20),(108,20)); s.part('SW','K1',110,20,**clean); s.wire((112,20),(115,20)); s.net(115,20,'PI',1)
# overdrive
s.dy=44
s.net(3,20,'TO OD',3); s.wire((3,20),(5,20)); s.R('R10',7,20,'100k'); s.wire((9,20),(18,20),(18,22)); series(s,12,20,('SW','K2',clean)); volume(s,'TR1',18,24,'100k',taper='linear',set=5); s.wire((20,24),(24,24)); s.R('R11',26,24,'68k'); s.wire((28,24),(33,24))
stage(s,36,24,'V2A','B4',('R12','180k'),(('R','R13','2.7k'),('C','C10','5u'))); s.wire((36,20),(40,20)); s.C('C11',42,20,'0.0022u'); s.wire((44,20),(46,20)); s.R('R14',48,20,'100k'); s.wire((50,20),(54,20),(54,22)); volume(s,'P6',54,24,'250k',knob='Drive',order=7,set=6); s.wire((56,24),(60,24)); s.R('R15',62,24,'180k'); s.wire((64,24),(69,24))
stage(s,72,24,'V2B','B4',('R16','120k'),(('R','R17','1.8k'),('C','C12','1u'))); s.wire((72,20),(80,20),(80,22)); tmb(s,87,('330p','33k','0.022u','0.022u','250k','1M','20k'),('C13','R20','C14','C15','TR2','TR3','TR4'),(20,21,22),22,name=lambda n:'')
s.wire((109,16),(114,16)); s.wire((111,16),(111,18)); volume(s,'P7',111,20,knob='OD Level',order=8,set=4); s.C('C16',116,16,'47p'); s.wire((118,16),(119,16),(119,20)); s.wire((113,20),(121,20)); s.part('SW','K3',123,20,**od); s.wire((125,20),(128,20)); s.net(128,20,'PI',1)
# power amp
s.dy=58
ltp(s,'PI','P',('V3A','V3B'),'0.01u','91k','110k','820',('C17','R21','R22','R23','R24','R25')); s.R('R26',31,75,'24k',1); s.wire((31,77),(31,80)); s.R('R27',31,82,'390',1); s.wire((31,84),(31,86)); s.gnd(31,86); s.C('C18',52,70,'0.1u',1); s.wire((52,72),(52,78)); s.wire((31,78),(56,78)); s.R('R28',58,78,'4.7k'); s.wire((60,78),(120,78),(120,58))
presence_shunt(s,40,78,'P8','2k',(('C','C19','1u'),))
grids(s,'0.1u',('C20','C21'),('R29','R30'),'BIAS',leak='200k')
quad(s,(('V4','R31','R35'),('V5','R32','R36'),('V6','R33','R37'),('V7','R34','R38')),'EL34','5.1k','1k',dict(zp='1.73k',zs='8',lp='8.8',ll='5m',rp='32',rs='0.14',cp='1n',watts='100',fsat='55'),dict(re='6.46',le='0.6m',fs='75',qms='6',qes='0.7'),'52')
s.dy=94
x=rectifier(s,8,68,'345','12.5/0.8',(('D1','Silicon',None,None),)); x=rail(s,x,74,(None,'C22','100u','HT1'),(('L','L1',dict(value='3',r='90')),'C23','23.5u','HT2'),(('R','R39','3k'),'C24','23.5u','P'),(('R','R40','12k'),'C25','23.5u','B4'),(('R','R41','10k'),'C26','23.5u','B5')); s.wire((x,74),(x+4,74)); shunt(s,x+4,74,('R','R44','140k'))
neg_trim(s,82,74,('V20','48.5'),('R42','1.2k'),('C27','100u'),('TR5','10k',5),('R43','15k'))
s.save('30 Dumble Overdrive Special.solder',OUT)

# ---------------------------------------------------------------- Trainwreck Express
s=S('Trainwreck Express','Ken Fischer\'s head of the 1980s: a simple three-stage amp with no master volume, whose power amp does much of the distorting. It goes from clean to roaring with the guitar\'s volume knob.\n\nComponent values are from a circuit that a person who had been inside a real one posted in the 1990s, collected at schematicheaven.net as version A1a and thought there to be the most accurate. It is not a measured drawing, and Fischer changed values from amp to amp, so treat this as one plausible Express with EL34s.\n\nBright is the three-way switch across the volume control: 1 off, 2 with 100 pF, 3 with 500 pF.\n\nThe supply is set for about 410 V at the plates (HT1) and the bias for -30 V, the figure given in the Trainwreck Pages. Not on the drawing, so estimated: transformer internals (the notes suggest a Hammond 1650H), winding voltage (T1), the bias trimmer and the speakers.',20)
s.part('IN','J1',4,20,rs='1k'); s.wire((6,20),(19,20)); shunt(s,10,20,('R','R1','1M')); stage(s,22,20,'V1A','B5',('R2','100k'),(('R','R3','1.5k'),('C','C1','22u')))
plate_stack(s,('500p','100k','0.022u','0.022u','1M','250k','25k','linear'),('C2','R4','C3','C4','P2','P4','P3','P1','S1'),(('C5','100p'),('C6','500p'))); s.wire((72,20),(77,20))
stage(s,80,20,'V1B','B5',('R5','100k'),(('R','R6','2.7k'),('C','C7','22u'))); s.wire((80,16),(86,16)); s.C('C8',88,16,'0.002u'); s.wire((90,16),(94,16),(94,20),(101,20)); shunt(s,96,20,('R','R7','150k')); stage(s,104,20,'V2A','B4',('R8','100k'),(('R','R9','10k'),)); s.wire((104,16),(110,16)); s.net(110,16,'PI',1)
s.dy=4
ltp(s,'PI','P',('V3A','V3B'),'0.1u','82k','100k','470',('C9','R10','R11','R12','R13','R14')); presence_tail(s,'10k','R15','P5','C10',6); s.C('C11',52,70,'0.1u',1); s.wire((52,72),(52,78)); s.wire((31,78),(56,78)); s.R('R16',58,78,'100k')
grids(s,'0.022u',('C12','C13'),('R17','R18'),'BIAS')
pair(s,(('V4','R21'),('V5','R22')),'EL34','1k',dict(zp='6.6k',zs='8',lp='20',ll='15m',rp='140',rs='0.2',cp='500p',watts='50',fsat='55'),dict(re='6.46',le='0.6m',fs='75',qms='6',qes='0.7'),'44',stop=(('R19','R20'),'1.5k'))
s.dy=40
x=tube_psu(s,'318','40/2.33','Silicon','D1',(('C14','80u'),('C15','40u')),('R23','1k')); winding_label(s)
for n in (('R24','18.2k','C16','20u','P'),('R25','9.1k','C17','20u','B4'),('R26','9.1k','C18','20u','B5')): x=dropper(s,x,*n)
winding_bias(s,x,('47k','R27'),'15k','220k',('R28','R29'),('C19','C20'),'D2',trim=('TR1','20k',4.3),c='10u')
s.save('31 Trainwreck Express.solder',OUT)

# ---------------------------------------------------------------- Bogner Ecstasy
s=S('Bogner Ecstasy','Reinhold Bogner\'s three-channel 100 W head of the 1990s, in the 101B form with four EL34s: a clean channel, a medium-gain Blue and a high-gain Red. Channel chooses between them: 1 Clean, 2 Blue, 3 Red. Red runs through one more gain stage than Blue; the two share tone controls. Structure and Boost add gain.\n\nNo factory drawing is public. The overdrive channels are from a schematic traced by an owner (el34world.com), which gives supplies of 240, 256 and 265 V: C, D and E here. The clean channel and power amp are from a redraw of an Ecstasy with the "83K" modification by MarkTheRence, who describes it as close to the 101B. The two agree on the overdrive circuit.\n\nOn the schematic with no panel name: the clean channel\'s bright switch (S1: 1 off, 2 with 100 pF, 3 with 220 pF) and Excursion (S2 and S3: one closed, or neither).\n\nLeft out: the effects loop, Pre EQ and plexi switches, the triode, half power and class A switches, and the second presence control. Channel relays are drawn as one rotary switch.\n\nNot on the drawings, so estimated: filter capacitors and dropping resistors, transformer internals, winding voltages (T1, V20), the bias trimmer and the speakers. The power tubes run at the redraw\'s 415 V and -36 V.',8)
ch=dict(knob='Channel',order=1,positions='3',set=3); boost=dict(knob='Boost',order=15)
s.part('IN','J1',4,20,rs='1k'); s.wire((6,20),(11,20)); s.wire((10,20),(10,16)); s.net(10,16,'GTR'); shunt(s,8,20,('R','R1','1M')); s.R('R2',13,20,'33k'); s.wire((15,20),(19,20)); stage(s,22,20,'V1A','C',('R3','100k'),(('R','R4','1.5k'),('C','C1','10u')))
plate_stack(s,('220p','100k','0.1u','0.047u','250k','250k','25k','audio'),('C2','R5','C3','C4','P2','P4','P3','P1','S1'),(('C5','100p'),('C6','220p')),('Clean Treble','Clean Bass','Clean Middle','Clean Gain',None),(3,5,4,2,0),(6,5,5,5,1)); s.wire((72,20),(77,20))
stage(s,80,20,'V1B','C',('R6','100k'),(('R','R7','1.5k'),('C','C7','10u'))); s.wire((80,16),(84,16)); s.C('C8',86,16,'0.022u'); s.wire((88,16),(90,16)); par(s,94,16,-4,('R','R8','3.3M'),('C','C9','12p')); s.wire((90,12),(90,8),(91,8)); s.R('R9',93,8,'1M'); s.wire((95,8),(96,8)); s.C('C10',98,8,'1000p'); s.wire((100,8),(101,8)); s.part('SW','K1',103,8,**boost); s.wire((105,8),(106,8),(106,16))
s.wire((98,16),(106,16),(106,20),(113,20)); shunt(s,109,20,('R','R10','220k')); stage(s,116,20,'V2A','C',('R11','100k'),(('R','R12','1.5k'),('C','C11','10u'))); s.wire((116,16),(120,16)); s.C('C12',122,16,'0.022u'); s.wire((124,16),(126,16),(126,18)); volume(s,'P5',126,20,'500k',knob='Clean Volume',order=6,set=5); s.wire((128,20),(130,20)); s.R('R13',132,20,'220k'); s.wire((134,20),(142,20)); series(s,138,20,('R','R14','330k'),('C','C13','0.047u')); s.net(142,20,'CLEAN',1)
# overdrive channels: first two stages
s.dy=44
s.net(3,20,'GTR',3); s.wire((3,20),(8,20)); s.R('R15',10,20,'68k'); s.wire((12,20),(19,20)); stage(s,22,20,'V2B','C',('R16','100k'),(('R','R17','820'),('C','C14','0.68u'))); s.wire((22,16),(32,16)); s.C('C15',34,16,'0.0047u'); s.wire((36,16),(40,16),(40,21),(43,21)); s.part('ROTARY','K2',46,21,0,True,**ch)
s.wire((49,18),(51,18),(51,6),(56,6)); s.wire((54,6),(54,8)); volume(s,'P6',54,10,'500k',knob='Blue Gain',order=7,set=6); s.C('C16',58,6,'0.001u'); s.wire((60,6),(60,10)); s.wire((56,10),(63,10),(63,18),(66,18))
s.wire((49,20),(56,20)); s.wire((54,20),(54,22)); volume(s,'P7',54,24,'500k',knob='Red Gain',order=9,set=6); s.C('C17',58,20,'0.001u'); s.wire((60,20),(60,24)); s.wire((56,24),(64,24),(64,20),(66,20)); s.part('ROTARY','K3',69,21,**ch); s.wire((72,21),(74,21),(74,20)); par(s,78,20,-4,('R','R18','470k'),('C','C18','470p'))
s.wire((82,20),(98,20)); series(s,86,20,('R','R19','100k'),('SW','K4',dict(on='open',set='closed',**boost))); shunt(s,92,20,('R','R20','500k')); stage(s,101,20,'V3A','D',('R21','100k'),(('R','R22','4.75k'),)); plate_cap(s,101,20,'C19','0.001u')
s.wire((101,25),(108,25),(108,26)); s.part('SW','K5',108,28,1,knob='Structure',order=14,set='closed'); s.wire((108,30),(112,30)); shunt(s,108,30,('R','R23','4.75k'),('C','C20','2.2u')); s.wire((101,16),(110,16)); s.C('C21',112,16,'0.0022u'); s.wire((114,16),(117,16)); s.net(117,16,'OD2',1)
# the Red channel's extra stage, then the last stage and follower, tone stack and volumes
s.dy=84
s.net(3,20,'OD2',3); s.wire((3,20),(7,20)); s.R('R24',9,20,'500k'); s.wire((11,20),(16,20)); shunt(s,13,20,('R','R25','500k')); par(s,20,20,-4,('R','R26','500k'),('C','C22','470p')); s.wire((24,20),(27,20)); stage(s,30,20,'V3B','D',('R27','100k'),(('R','R28','10k'),)); plate_cap(s,30,20,'C23','470p')
s.wire((30,16),(37,16)); s.C('C24',39,16,'0.022u'); s.wire((41,16),(42,16)); par(s,46,16,-4,('R','R29','500k'),('C','C25','470p')); s.wire((50,16),(53,16)); s.wire((5,20),(5,4),(38,4)); s.R('R30',40,4,'500k'); s.wire((42,4),(51,4),(51,14),(53,14)); s.part('ROTARY','K6',56,17,**ch); s.wire((59,17),(61,17),(61,20),(69,20)); shunt(s,64,20,('R','R31','500k'))
follower(s,72,'V4A','V4B','100k','1k','100k','E',('R32','R33','R34')); s.wire((82,22),(85,22)); tmb(s,92,('470p','33k','0.022u','0.022u','250k','1M','25k'),('C26','R35','C27','C28','P8','P10','P9'),(11,13,12),20,name=lambda n:'OD '+n); s.wire((112,16),(114,16)); s.part('ROTARY','K7',117,16,0,True,**ch)
s.wire((120,13),(122,13),(122,4),(126,4),(126,6)); volume(s,'P11',126,8,knob='Blue Volume',order=8,set=3); s.wire((120,15),(126,15),(126,17)); volume(s,'P12',126,19,knob='Red Volume',order=10,set=2.5); s.net(133,14,'CLEAN'); s.wire((133,14),(134,14)); s.wire((128,8),(131,8),(131,16),(134,16)); s.wire((128,19),(131,19),(131,18),(134,18)); s.part('ROTARY','K8',137,19,**ch); s.wire((140,19),(143,19)); s.net(143,19,'PI',1)
# power amp
s.dy=98
ltp(s,'PI','P',('V5A','V5B'),'0.022u','82k','100k','470',('C29','R36','R37','R38','R39','R40')); s.wire((50,44),(50,48)); s.C('C30',50,50,'47p',1); s.wire((50,52),(50,56)); s.R('R41',31,75,'10k',1); s.wire((31,77),(31,80)); s.R('R42',31,82,'4.7k',1); s.wire((31,84),(31,86)); s.gnd(31,86); s.C('C31',52,70,'0.1u',1); s.wire((52,72),(52,78)); s.wire((31,78),(56,78)); s.R('R43',58,78,'100k'); s.wire((60,78),(120,78),(120,58))
presence_shunt(s,38,78,'P13','5k',(('C','C32','0.68u'),),order=16); s.wire((46,78),(46,79)); s.C('C33',46,81,'10u',1); s.wire((46,83),(46,84)); s.R('R44',46,86,'5k',1); s.wire((46,88),(52,88))
for i,(sw,l,h,st) in enumerate((('S2','L2','0.5','closed'),('S3','L3','1','open'))): series(s,46+6*i,88,('SW',sw,dict(set=st)),('L',l,dict(value=h,r='60')))
grids(s,'0.1u',('C34','C35'),('R45','R46'),'BIAS',leak='180k')
quad(s,(('V6','R47','R51'),('V7','R48','R52'),('V8','R49','R53'),('V9','R50','R54')),'EL34','2.2k','470',dict(zp='1.9k',zs='8',lp='8.8',ll='5m',rp='34',rs='0.12',cp='1n',watts='110',fsat='50'),dict(re='6.46',le='0.6m',fs='110',qms='6',qes='1.1'),'50')
s.dy=142
x=rectifier(s,8,68,'310','12.5/0.8',(('D1','Silicon',None,None),)); x=rail(s,x,74,(None,'C36','110u','HT1'),(('L','L1',dict(value='3',r='60')),'C37','50u','HT2'),(('R','R55','1k'),'C38','50u','P'),(('R','R56','18k'),'C39','22u','E'),(('R','R57','1.8k'),'C40','22u','D'),(('R','R58','3.9k'),'C41','22u','C'))
neg_trim(s,92,74,('V20','44'),('R59','1.2k'),('C42','100u'),('TR1','10k',4.4),('R60','15k'))
s.save('32 Bogner Ecstasy.solder',OUT)

# ---------------------------------------------------------------- Diezel VH4
s=S('Diezel VH4','Peter Diezel\'s four-channel 100 W head, first sold in the 1990s: 1 clean, 2 crunch, 3 heavy, 4 lead. Channel chooses between them, and each has its own Gain and Volume. Every Gain is a variable resistor to ground, not the usual divider, and all four hang on the first tube.\n\nComponent values and supply voltages are from drawings of the recent version of the amp made in December 2012 by a forum member called Kojak, with a sketch of the effects loop area by MWB. Drawings of amps from about 2000 have the same layout with other values. The supply is 463 V at HT1, 460 V at HT2, 380 V at P and 367 V at C.\n\nThe real amp has four sets of tone controls, one per channel, with identical parts. Here all channels share one Bass, Middle and Treble, and the other three sets are drawn as the load they put on the tube (R31, R32, C24).\n\nThe drawing leaves the treble controls of channels 2 to 4 unconnected, which can only be a slip; they are wired here like channel 1. The bass control is wired the usual Marshall way. Diezel fits KT77 power tubes; there is no model of those here, so these are EL34s, which the amp also takes. The drawing has 100 uF at C40. With that value the simulated amp howls when channel 4\'s Gain and Volume are both on 10, so it is 220 uF here.\n\nLeft out: the effects loops, MIDI switching and the second master volume. Channel relays are drawn as rotary switches and the rectifier as a full-wave pair. Not on the drawings, so estimated: the bias supply, transformer internals and the speakers.',8)
ch=dict(knob='Channel',order=1,positions='4',set=3); bright=dict(knob='Bright',order=16,set='open')
gain=lambda n,x,y,i,st: (rheostat(s,n,x,y,'250k','audio',knob=f'Gain {i}',order=2*i,set=st),s.wire((x,y+2),(x,y+3)),s.gnd(x,y+3))
s.part('IN','J1',4,20,rs='1k'); s.wire((6,20),(19,20)); shunt(s,9,20,('R','R1','1M'),('C','C1','150p')); stage(s,22,20,'V1A','C',('R2','120k'),(('R','R3','2.2k'),('C','C2','47u')))
s.wire((22,16),(34,16)); s.wire((28,16),(28,12)); s.net(28,12,'V1'); s.C('C3',36,16,'0.22u'); s.wire((38,16),(40,16)); par(s,44,16,4,('R','R4','470k'),('C','C4','0.0022u')); s.wire((48,16),(56,16)); shunt(s,52,16,('R','R5','220k')); par(s,60,16,-4,('R','R6','470k'),('C','C5','220p')); s.wire((64,16),(66,16)); par(s,70,16,-4,('R','R7','470k'),('C','C6','220p')); s.wire((74,16),(85,16)); s.net(85,16,'CH1',1)
s.wire((38,16),(38,6),(50,6)); s.C('C7',52,6,'68p'); s.wire((54,6),(56,6)); s.R('R8',58,6,'10M'); s.wire((60,6),(77,6),(77,16)); s.wire((55,6),(55,2),(56,2)); s.part('SW','S1',58,2,**bright); s.wire((60,2),(61,2),(61,6)); s.wire((80,16),(80,18)); gain('P1',80,20,1,5)
# channel 2
s.dy=28
s.net(3,20,'V1',3); s.wire((3,20),(5,20)); s.C('C8',7,20,'0.01u'); s.wire((9,20),(14,20)); shunt(s,11,20,('R','R9','220k')); par(s,18,20,-4,('R','R10','3.3M'),('C','C9','680p')); s.wire((22,20),(33,20)); s.wire((26,20),(26,22)); gain('P2',26,24,2,6)
stage(s,36,20,'V2B','C',('R11','120k'),(('R','R12','680'),('C','C10','1u'))); s.wire((36,16),(40,16)); s.C('C11',42,16,'0.0047u'); s.wire((44,16),(48,16)); s.R('R13',50,16,'470k'); s.wire((52,16),(67,16)); shunt(s,63,16,('R','R14','1M')); s.net(67,16,'CH2',1)
s.wire((46,16),(46,10),(47,10)); s.C('C12',49,10,'470p'); s.wire((51,10),(53,10)); s.R('R15',55,10,'10M'); s.wire((57,10),(60,10),(60,16)); s.wire((52,10),(52,6),(53,6)); s.part('SW','S2',55,6,**bright); s.wire((57,6),(58,6),(58,10))
# channels 3 and 4: channel 4 has a stage of its own, then both share one
s.dy=58
s.net(3,20,'V1',3); s.wire((3,20),(5,20)); s.C('C13',7,20,'1000p'); s.wire((9,20),(10,20)); s.R('R16',12,20,'220k'); s.wire((14,20),(33,20)); s.wire((20,20),(20,22)); gain('P4',20,24,4,6); shunt(s,25,20,('R','R17','220k'))
stage(s,36,20,'V1B','C',('R18','120k'),(('R','R19','3.3k'),('C','C14','1u'))); s.wire((36,16),(40,16)); s.C('C15',42,16,'0.0022u'); s.wire((44,16),(46,16)); s.R('R20',48,16,'470k'); s.wire((50,16),(63,16)); shunt(s,53,16,('R','R21','220k'))
s.net(41,4,'V1',3); s.wire((41,4),(42,4)); s.C('C16',44,4,'1000p'); s.wire((46,4),(47,4)); s.R('R22',49,4,'220k'); s.wire((51,4),(61,4),(61,14),(63,14)); s.wire((55,4),(55,6)); gain('P3',55,8,3,6)
s.part('ROTARY','K1',66,15,**ch); s.wire((69,15),(70,15),(70,20),(71,20)); s.R('R23',73,20,'47k'); s.wire((75,20),(83,20)); shunt(s,78,20,('R','R24','3.3M')); stage(s,86,20,'V2A','C',('R25','120k'),(('R','R26','680'),('C','C17','1u')))
s.wire((86,16),(90,16)); s.C('C18',92,16,'0.0047u'); s.wire((94,16),(109,16)); shunt(s,97,16,('R','R27','1M'),('R','R28','1M')); s.wire((97,16),(101,16)); s.wire((107,16),(107,18),(109,18)); s.net(108,14,'CH2',3); s.wire((108,14),(109,14)); s.net(108,12,'CH1',3); s.wire((108,12),(109,12)); s.part('ROTARY','K2',112,17,**ch); s.wire((115,17),(118,17)); s.net(118,17,'V3',1)
# common stage and follower, tone stack, one volume per channel
s.dy=92
s.net(3,20,'V3',3); s.wire((3,20),(5,20)); s.R('R29',7,20,'470k'); s.wire((9,20),(19,20)); follower(s,22,'V3A','V3B','120k','680','120k','C',('R30','R33','R34'),bypass=('C19','2.2u'))
s.wire((32,22),(34,22)); s.C('C20',36,22,'0.22u'); s.wire((38,22),(53,22)); shunt(s,41,22,('R','R35','1M')); series(s,46,22,('C','C21','10u'),('R','R36','470k')); series(s,50,22,('R','R31','3.3k'),('R','R32','13k'),('C','C24','0.13u')); s.R('R37',55,22,'10k'); s.wire((57,22),(59,22))
tmb(s,66,('560p','39k','0.022u','0.022u','220k','1M','22k'),('C22','R38','C23','C25','P5','P7','P6'),(12,10,11),18); s.R('R39',86,16,'470k'); s.wire((88,16),(90,16)); s.part('ROTARY','K3',93,16,0,True,**ch)
s.wire((96,11),(98,11),(98,2),(106,2)); s.wire((96,13),(100,13),(100,11),(106,11)); s.wire((96,15),(102,15),(102,20),(106,20)); s.wire((96,17),(98,17),(98,29),(106,29))
for i,(y,r,st,path) in enumerate(((4,'56k',6,((114,4),(119,4),(119,13),(123,13))),(13,'680k',3.5,((114,13),(117,13),(117,15),(123,15))),(22,'680k',3,((114,22),(117,22),(117,17),(123,17))),(31,'680k',3,((114,31),(119,31),(119,19),(123,19))))): volume(s,f'P{8+i}',106,y,'470k',knob=f'Volume {i+1}',order=3+2*i,set=st); s.wire((108,y),(110,y)); s.R(f'R{40+i}',112,y,r); s.wire(*path)
s.part('ROTARY','K4',126,18,**ch); s.wire((129,18),(131,18)); s.net(131,18,'V4',1)
# loop driver and recovery, master
s.dy=128
s.net(16,20,'V4',3); s.wire((16,20),(19,20)); follower(s,22,'V4A','V4B','120k','640','120k','C',('R44','R45','R46')); s.wire((32,22),(34,22)); s.C('C26',36,22,'0.22u'); s.wire((38,22),(40,22)); s.R('R47',42,22,'100k'); s.wire((44,22),(50,22)); shunt(s,47,22,('R','R48','4.7k')); s.C('C27',52,22,'0.047u'); s.wire((54,22),(57,22),(57,20),(67,20)); shunt(s,61,20,('R','R49','1M'))
stage(s,70,20,'V5A','C',('R50','120k'),(('R','R51','680'),)); s.wire((70,16),(74,16)); s.C('C28',76,16,'0.1u'); s.wire((78,16),(80,16)); s.R('R52',82,16,'220k'); s.wire((84,16),(92,16)); s.wire((88,16),(88,18)); rheostat(s,'P12',88,20,'1M','audio',knob='Master',order=13,set=2); s.wire((88,22),(88,23)); s.gnd(88,23); s.net(92,16,'PI',1)
# power amp
s.dy=136
ltp(s,'PI','P',('V6A','V6B'),'0.022u','120k','100k','680',('C29','R53','R54','R55','R56','R57')); s.wire((50,44),(50,48)); s.C('C30',50,50,'100p',1); s.wire((50,52),(50,56)); s.R('R58',31,75,'10k',1); s.wire((31,77),(31,80)); s.R('R59',31,82,'4.7k',1); s.wire((31,84),(31,86)); s.gnd(31,86); s.C('C31',52,70,'0.1u',1); s.wire((52,72),(52,78)); s.wire((31,78),(56,78)); s.R('R60',58,78,'22k'); s.wire((60,78),(62,78)); s.C('C32',64,78,'0.1u'); s.wire((66,78),(120,78),(120,58))
presence_shunt(s,38,78,'P13','22k',(('C','C33','1u'),('R','R61','680')),order=15); presence_shunt(s,46,78,'P14','22k',(('C','C34','2.2u'),('L','L2',dict(value='0.5',r='30'))),knob='Deep',order=14)
grids(s,'0.022u',('C35','C36'),('R62','R63'),'BIAS')
quad(s,(('V7','R64','R68'),('V8','R65','R69'),('V9','R66','R70'),('V10','R67','R71')),'EL34','10k','1k',dict(zp='1.9k',zs='8',lp='8.8',ll='5m',rp='34',rs='0.12',cp='1n',watts='110',fsat='50'),dict(re='6.46',le='0.6m',fs='110',qms='6',qes='1.1'),'50')
s.dy=180
x=rectifier(s,8,68,'345','12.5/0.8',(('D1','Silicon',None,None),)); x=rail(s,x,74,(None,'C37','100u','HT1'),(('L','L1',dict(value='12',r='140')),'C38','100u','HT2'),(('R','R72','4.7k'),'C39','100u','P'),(('R','R73','1k'),'C40','220u','C'))
neg_trim(s,76,74,('V20','49'),('R74','1.2k'),('C41','100u'),('TR1','10k',5),('R75','15k'))
s.save('33 Diezel VH4.solder',OUT)

# ---------------------------------------------------------------- Fender Super Reverb AB763
s=S('Fender Super Reverb AB763','The blackface Super Reverb of 1963-67: the Twin Reverb\'s preamp into two 6L6GCs and a GZ34 rectifier, about 40 W into four 10-inch speakers. It breaks up earlier than the Twin and sags more.\n\nThe guitar goes into the Vibrato channel. The Normal channel switch moves it to the other one, which has its own knobs and no middle control, reverb or tremolo.\n\nComponent values are from Fender\'s AB763 schematic. Factory test voltages: plates 460 V, screens 460 V, phase inverter supply 450 V, preamp supply 410 V, preamp plates 270 V, phase inverter plates 230 V, bias -52 V; Fender allows +/-20%.\n\nThe two 70 uF reservoir capacitors in series are drawn as one of 35 uF, without their bleeders. Not on the drawing, so estimated: transformer and choke internals, the bias tap voltage (V20) and trimmer setting (RV2, set for -52 V), the reverb tank, and the lamp and resistor inside the optocoupler (OP1).',7)
ab763_preamp(s,(('C6','S4'),('C15','S5')),'0.022u',False)
s.dx=0; s.dy=48
ltp(s,'MIX','C',('V6A','V6B'),'0.001u','82k','100k','470',('C50','R60','R61','R62','R63','R64'),model='12AT7'); s.R('R65',31,75,'22k',1); s.wire((31,77),(31,81)); s.R('R66',31,83,'100',1); s.wire((31,85),(31,87)); s.gnd(31,87); s.C('C51',52,70,'0.1u',1); s.wire((52,72),(52,79)); s.wire((31,79),(56,79)); s.R('R67',58,79,'820')
grids(s,'0.1u',('C52','C53'),('R68','R69'),'BIAS')
duo(s,(('V7','R70','R72'),('V8','R71','R73')),'6L6GC','1.5k','470',dict(zp='4.2k',zs='2',lp='11',ll='12m',rp='120',rs='0.07',cp='700p',watts='45',fsat='55'),dict(re='1.6',le='0.15m',fs='100',qms='6',qes='1.1'),'18',fb=79)
s.dy=90
x=tube_psu(s,'360','33/1.5','GZ34','V9',(('C60','35u'),('C61','20u')),('L1','4','75')); x=dropper(s,x,'R80','1k','C62','20u','C'); x=dropper(s,x,'R81','4.7k','C63','20u','D')
x+=22; s.net(x,64,'NEG'); s.wire((x,64),(x,66),(x,68)); s.C('C65',x,70,'25u',1); s.wire((x,72),(x,74)); s.gnd(x,74); s.wire((x-9,68),(x-9,66),(x,66),(x+3,66)); s.part('POT','RV2',x-9,70,3,True,value='10k',taper='linear',set='5.6'); s.wire((x-7,70),(x-5,70)); s.net(x-5,70,'BIAS',1); s.wire((x-9,72),(x-9,74)); s.R('R82',x-9,76,'27k',1); s.wire((x-9,78),(x-9,80)); s.gnd(x-9,80)
s.part('D','D1',x+5,66,model='1N4007'); s.wire((x+7,66),(x+9,66)); s.R('R83',x+11,66,'470'); s.wire((x+13,66),(x+17,66),(x+17,68)); s.part('VAC','V20',x+17,70,value='49',rs='30',freq='60'); s.wire((x+17,72),(x+17,74)); s.gnd(x+17,74)
s.save('34 Fender Super Reverb AB763.solder',OUT)

# ---------------------------------------------------------------- Vox AC15
s=S('Vox AC15','The early 1960s AC15: two EL84s with shared cathode bias, no negative feedback and an EZ81 rectifier, about 15 W. The Normal channel is an EF86 pentode straight into the phase inverter. Brilliance thins out its bass; Top Cut takes off treble after the inverter.\n\nVib/Trem channel moves the guitar to the other channel, which has its own volume and the Vox vibrato: two phase-shifting networks that the oscillator fades between. Vibrato turns the oscillator on. Tremolo turns the pitch wobble into a change of volume.\n\nComponent values are from the JMI drawing OA/031 of April 1960, as modified in February 1961 (circuit no. 3, the "normal" voicing). Its voltages: rectifier 325 V, supply 315 V, output plates 310 V, preamp supply 210 V, EF86 plate about 90 V, phase inverter plates 220 V, oscillator plate 90 V, modulator plates 80 V.\n\nDepth is a preset inside the real amp. Not on the drawing, so estimated: transformer and choke internals, the output transformer\'s impedance, and pot tapers at half turn.',18)
vib=lambda sw,**k: (s.net(1,20,'GTR',3),s.wire((1,20),(2,20)),s.part('SW',sw,4,20,knob='Vib/Trem channel',order=4,**k),s.wire((6,20),(11,20)))
s.part('IN','J1',4,8,rs='1k'); s.wire((6,8),(9,8)); s.net(9,8,'GTR',1)
vib('S1',on='open',set='closed'); shunt(s,8,20,('R','R7','1M')); par(s,15,20,4,('R','R5','68k'),('R','R6','68k'))
s.part('PENTODE','V1',22,20,model='EF86'); s.R('R3',22,12,'220k',1); s.net(22,8,'E1'); s.wire((22,8),(22,10)); s.wire((22,14),(22,17)); s.wire((22,8),(32,8),(32,10)); s.R('R2',32,12,'1M',1); s.wire((32,14),(32,20)); s.wire((25,20),(32,20)); shunt(s,32,20,('C','C1','0.1u'))
s.wire((22,23),(22,25),(26,25)); shunt(s,22,25,('R','R1','2.2k'),('C','C2','25u'))
s.wire((22,16),(40,16)); s.C('C3',42,16,'0.01u'); s.wire((44,16),(48,16)); s.C('C5',50,16,'250p'); s.wire((52,16),(58,16),(58,18)); s.wire((46,16),(46,12),(48,12)); s.part('SW','SW5',50,12,knob='Brilliance',order=2,on='open',set='closed'); s.wire((52,12),(54,12),(54,16))
volume(s,'VR1',58,20,'500k',knob='Volume',order=1,set=5); s.wire((60,20),(64,20)); s.net(64,20,'VOL1',1)
# Vib/Trem channel: gain stage and phase splitter
s.dy=36
vib('S2',set='open'); shunt(s,8,20,('R','R28','1M')); par(s,15,20,4,('R','R26','68k'),('R','R27','68k'))
stage(s,22,20,'V5A','V',('R31','150k'),(('R','R29','2.2k'),('C','C18','25u'))); s.wire((22,16),(32,16)); s.C('C19',34,16,'0.01u'); s.wire((36,16),(42,16),(42,20),(47,20)); s.wire((42,20),(42,22)); s.R('R36',42,24,'1M',1); s.wire((42,26),(42,32),(50,32))
s.part('TRIODE','V5B',50,20,model='12AX7'); s.R('R39',50,12,'22k',1); s.net(50,8,'V'); s.wire((50,8),(50,10)); s.wire((50,14),(50,17)); s.wire((50,23),(50,25)); s.R('R38',50,27,'1.5k',1); s.wire((50,29),(50,34)); s.R('R37',50,36,'22k',1); s.wire((50,38),(50,40)); s.gnd(50,40); s.wire((50,32),(54,32)); s.net(54,32,'J',1); s.wire((50,16),(54,16)); s.net(54,16,'VP',1)
# the two phase networks and the modulator that fades between them
def vibrato_network(y,r1,c1,r2,c2,c3,r3,cg,ra,rb,lfo,tube,rp):
    s.dy=y
    s.net(4,20,'J',3); s.wire((4,20),(6,20)); par(s,10,20,4,('R',r1,'330k'),('C',*c1)); s.wire((14,20),(36,20)); shunt(s,18,20,('R',r2,'180k'),('C',*c2)); s.net(4,12,'VP',3); s.wire((4,12),(6,12)); s.C(c3[0],8,12,c3[1]); s.wire((10,12),(12,12)); s.R(r3,14,12,'68k'); s.wire((16,12),(28,12),(28,20))
    s.C(cg,38,20,'0.1u'); s.wire((40,20),(57,20)); s.wire((44,20),(44,22)); s.R(ra,44,24,'470k',1); s.wire((44,26),(44,30)); s.R(rb,44,32,'1M',1); s.wire((44,34),(44,36)); s.gnd(44,36); s.wire((40,28),(44,28)); s.net(40,28,lfo,3)
    s.part('TRIODE',tube,60,20,model='12AU7'); s.R(rp,60,12,'10k',1); s.wire((60,14),(60,17)); s.wire((60,8),(60,10)); s.wire((60,23),(60,25)); 
vibrato_network(76,'R46',('C24','100p'),'R45',('C23','200p'),('C27','500p'),'R49','C21','R40','R41','LFO A','V6A','R34'); shunt(s,60,25,('R','R42','1.5k')); s.wire((60,25),(63,25)); s.net(63,25,'KM',1)
s.wire((60,8),(64,8)); s.wire((62,6),(62,8)); s.net(62,6,'MP'); par(s,68,8,4,('R','R32','47k'),('C','C42','0.033u')); s.wire((72,8),(80,8)); s.wire((76,6),(76,8)); s.R('R30',76,4,'12k',1); s.wire((76,0),(76,2)); s.net(76,0,'V')
s.C('C13',82,8,'0.005u'); s.wire((84,8),(92,8)); shunt(s,88,8,('R','R12','1M')); s.C('C14',94,8,'0.005u'); s.wire((96,8),(104,8)); shunt(s,100,8,('R','R13','1M')); s.C('C15',106,8,'0.005u'); s.wire((108,8),(116,8)); shunt(s,112,8,('R','R14','1M')); s.C('C16',118,8,'0.005u'); s.wire((120,8),(124,8),(124,10)); volume(s,'VR2',124,12,'500k',knob='Vib/Trem volume',order=5,set=5); s.wire((126,12),(130,12)); s.net(130,12,'VOL2',1)
vibrato_network(116,'R48',('C26','500p'),'R47',('C25','750p'),('C28','0.002u'),'R50','C22','R43','R44','LFO B','V6B','R35'); s.net(60,8,'MP'); s.net(60,25,'KM',2); series(s,50,20,('C','C30','0.1u'),('SW','SW3',dict(knob='Tremolo',order=7,set='open')))
# oscillator, depth and the splitter that feeds the modulator
s.dx=66; s.dy=100
s.net(2,20,'OSC',3); s.wire((2,20),(4,20)); s.C('C34',6,20,'0.01u'); s.wire((8,20),(12,20)); s.wire((10,20),(10,24)); s.R('R54',10,26,'1M',1); s.wire((10,28),(10,33)); s.C('C35',14,20,'0.01u'); s.wire((16,20),(20,20)); s.wire((18,17),(18,20)); s.net(18,17,'SPEED'); s.C('C36',22,20,'0.01u'); s.wire((24,20),(31,20)); s.wire((26,20),(26,24)); s.R('R55',26,26,'1M',1); s.wire((26,28),(26,31),(10,31)); s.part('SW','SW2',10,35,1,knob='Vibrato',order=6,set='closed'); s.wire((10,37),(10,39)); s.gnd(10,39)
stage(s,34,20,'V7A','V',('R56','270k'),(('R','R60','3.9k'),('C','C37','25u'))); s.wire((34,16),(47,16)); s.wire((40,14),(40,16)); s.net(40,14,'OSC'); s.R('R58',49,16,'220k'); s.wire((51,16),(56,16)); shunt(s,54,16,('C','C33','0.1u')); s.C('C32',58,16,'0.1u'); s.wire((60,16),(62,16)); s.R('R59',64,16,'1M'); s.wire((66,16),(78,16)); shunt(s,68,16,('C','C39','0.02u'))
s.wire((73,16),(73,17)); rheostat(s,'VR4',73,20,'500k','audio',knob='Depth',order=9,set=7); s.wire((73,22),(73,23)); s.R('R64',73,25,'150k',1); s.wire((73,27),(73,29)); s.gnd(73,29)
s.C('C38',80,16,'0.1u'); s.wire((82,16),(84,16),(84,20),(89,20)); s.wire((84,20),(84,22)); s.R('R62',84,24,'560k',1); s.wire((84,26),(84,32),(92,32)); s.part('TRIODE','V7B',92,20,model='12AX7'); s.R('R57',92,12,'22k',1); s.net(92,8,'V'); s.wire((92,8),(92,10)); s.wire((92,14),(92,17)); s.wire((92,23),(92,25)); s.R('R61',92,27,'1.5k',1); s.wire((92,29),(92,34)); s.R('R63',92,36,'22k',1); s.wire((92,38),(92,40)); s.gnd(92,40)
s.wire((92,16),(95,16)); s.C('C31',97,16,'0.1u'); s.wire((99,16),(101,16)); s.net(101,16,'LFO A',1); s.wire((92,32),(95,32)); s.C('C29',97,32,'0.1u'); s.wire((99,32),(101,32)); s.net(101,32,'LFO B',1)
s.dx=4; s.dy=140; s.net(2,20,'SPEED',3); s.wire((2,20),(5,20)); s.part('ROTARY','SW1',8,20,0,True,knob='Speed',order=8,positions=3,set=2)
for i,(rn,r) in enumerate((('R53','1M'),('R52','560k'),('R51','330k'))): s.wire((11,15+2*i),(13,15+2*i)); s.R(rn,15,15+2*i,r)
s.wire((17,15),(17,17)); s.wire((17,17),(17,19)); s.wire((17,19),(17,22)); s.gnd(17,22)
# phase inverter: each channel drives one of its grids
s.dx=0; s.dy=138
ltp(s,'VOL1','P',('V2A','V2B'),'0.01u','100k','100k','1.2k',('C6','R17','R18','R10','R9','R11')); s.R('R8',31,75,'47k',1); s.wire((31,77),(31,79)); s.gnd(31,79); s.C('C10',52,70,'0.01u',1); s.wire((52,72),(52,74)); s.net(52,74,'VOL2',2)
grids(s,'0.01u',('C7','C9'),('R19','R20'),'gnd'); s.wire((62,44),(62,45)); s.part('POT','VR3',62,47,3,True,value='250k',taper='audio',mid='15',knob='Top Cut',order=3,set=4); s.wire((64,47),(64,49),(62,49)); s.wire((62,49),(62,50)); s.C('C11',62,52,'0.005u',1); s.wire((62,54),(62,56))
duo(s,(('V3','R21','R24'),('V4','R23','R25')),'EL84','1.5k','100',dict(zp='8k',zs='15',lp='22',ll='22m',rp='280',rs='0.9',cp='400p',watts='15',fsat='65'),dict(re='12',le='1m',fs='75',qms='8',qes='0.9'),'34',cathode='K')
s.dy=172
x=tube_psu(s,'287','60/5.5','EZ81','V8',(('C40','16u'),('C41','16u')),('CH1','15','250')); x1=dropper(s,x,'R4','22k','C4','8u','E1')
for r,c,cv,n in (('R16','C8','8u','P'),('R33','C20','32u','V')): x1+=8; s.net(x1,66,'HT2',3); x1=dropper(s,x1,r,'22k',c,cv,n)
x1+=10; s.net(x1,64,'K'); s.wire((x1,64),(x1,66),(x1+4,66)); shunt(s,x1,66,('R','R22','130'),('C','C12','50u'))
s.save('35 Vox AC15.solder',OUT)

# ---------------------------------------------------------------- Friedman BE-100
s=S('Friedman BE-100','Dave Friedman\'s 100 W hot-rodded Marshall with four EL34s. BE is the crunch channel; HBE puts one more gain stage in front of it. Clean channel has its own volume and tone controls, and its Bright switch has three positions.\n\nFat lets more bass through after the second stage. C45 swaps the divider that follows it for one that loses less, so there is more gain, most of it above the low notes. Sat clips the signal ahead of the tone controls, which adds compression and lowers the volume. Voice on is brighter with more bass; off is darker with more mids.\n\nThe circuit is not from Friedman, who publishes none. It is an amp builders\' drawing, "BE-100 v2, layout by Equinox, drawing by Patrice Frey", revision 1.5 of May 2014. Treat it as a close approximation: real amps have changed over the years.\n\nThe drawing gives no voltages. The supply is set for about 470 V on the plates and the bias for about 35 mA per tube, as owners report.\n\nAlso estimated: transformer, choke and speaker internals, the Clean Volume pot (1M) and the breakdown voltage of the two transistors that Sat uses as zener diodes (8 V). Left out: the effects loop and line out. The relays are plain switches.\n\nFriedman\'s own 4x12 mixes two Vintage 30s with two Greenbacks. A cabinet here has one kind of speaker, so this uses four Vintage 30s.',8)
hbe=dict(knob='HBE',order=7,set='open'); be=dict(knob='HBE',order=7,on='open',set='closed'); clean=dict(knob='Clean channel',order=12,set='open'); dirty=dict(knob='Clean channel',order=12,on='open',set='closed'); c45=dict(knob='C45',order=8,set='open'); plain=dict(knob='C45',order=8,on='open',set='closed')
def split_load(s,x,y,v,rp,cp,r2,k):
    """gain stage whose plate load is two resistors, the lower one with a capacitor across it. Plate node (x,y-4), tap (x,y-11)"""
    s.part('TRIODE',v,x,y,model='12AX7'); s.R(rp,x,y-8,'100k',1); s.wire((x,y-6),(x,y-3)); s.C(cp,x+4,y-8,'500p',1); s.wire((x,y-10),(x+4,y-10)); s.wire((x,y-6),(x+4,y-6)); s.wire((x,y-12),(x,y-10)); s.R(r2,x,y-14,'220k',1); s.wire((x,y-18),(x,y-16)); s.net(x,y-18,'W'); s.wire((x,y+3),(x,y+5),(x+4,y+5)); shunt(s,x,y+5,*k)
s.part('IN','J1',4,24,rs='1k'); s.wire((6,24),(12,24)); shunt(s,8,24,('R','R1','1M')); s.wire((10,20),(10,24)); s.net(10,20,'GTR'); s.R('R2',14,24,'33k'); s.wire((16,24),(19,24))
split_load(s,22,24,'V1A','R3','C8','R9',(('R','R4','2.7k'),('C','C5','0.68u'))); s.wire((22,13),(17,13)); s.net(17,13,'CLEAN IN',3)
s.wire((22,20),(28,20)); s.C('C3',30,20,'2200p'); s.wire((32,20),(33,20)); s.R('R5',35,20,'1M'); s.wire((37,20),(43,20)); shunt(s,40,20,('R','R6','68k')); s.part('SW','K1A',45,20,**hbe); s.wire((47,20),(57,20)); s.net(43,28,'GTR',3); s.part('SW','K1B',45,28,**be); s.wire((47,28),(49,28),(49,20)); shunt(s,53,20,('R','R11','10M')); s.R('R7',59,20,'33k'); s.wire((61,20),(62,20),(62,24),(63,24))
split_load(s,66,24,'V2A','R17','C13','R18',(('R','R10','2.7k'),('C','C20','0.68u'))); s.wire((66,20),(74,20)); s.C('C14',76,20,'2200p'); s.wire((78,20),(85,20)); s.wire((73,20),(73,25)); s.part('SW','S1',75,25,knob='Fat',order=9,set='open'); s.C('C15',79,25,'0.022u'); s.wire((81,25),(81,20))
s.part('SW','S2A',87,20,**plain); s.R('R19',91,20,'68k'); s.wire((93,20),(100,20)); shunt(s,96,20,('R','R16','68k')); s.part('SW','S2B',102,20,**plain); s.wire((104,20),(109,20)); s.wire((84,20),(84,30),(85,30)); s.part('SW','S2C',87,30,**c45); s.wire((89,30),(90,30)); par(s,94,30,4,('R','R20','560k'),('C','C16','680p')); s.wire((98,30),(103,30)); shunt(s,101,30,('R','R26','220k')); s.part('SW','S2D',105,30,**c45); s.wire((107,30),(107,20))
s.R('R23',111,20,'33k'); s.wire((113,20),(115,20),(115,24),(117,24)); stage(s,120,24,'V2B','W',('R21','100k'),(('R','R24','2.7k'),('C','C17','0.68u'))); s.wire((120,20),(126,20)); s.C('C19',128,20,'2200p'); s.wire((130,20),(137,20)); series(s,132,20,('SW','K2A',clean)); volume(s,'VR4',137,22,knob='Gain',order=1,set=6); s.wire((139,22),(142,22)); s.net(142,22,'GAIN',1)
# last gain stage and follower, saturation, tone controls, master
s.dy=46
s.net(4,20,'GAIN',3); s.wire((4,20),(6,20)); par(s,10,20,-4,('R','R30','470k'),('C','C26','500p')); s.wire((14,20),(21,20)); shunt(s,16,20,('R','R28','470k'))
follower(s,24,'V3A','V3B','100k','820','100k','X',('R27','R29','R31'),bypass=('C24','0.68u')); s.wire((24,10),(28,10)); s.C('C27',28,12,'500p',1); s.wire((28,14),(24,14)); s.wire((24,25),(28,25)); series(s,28,25,('C','C43','470u'),('SW','S4A',dict(knob='Voice',order=11,set='closed')))
s.wire((34,22),(44,22)); series(s,40,22,('C','C42','500p'),('SW','S4B',dict(knob='Voice',order=11,on='open',set='open'))); s.wire((42,20),(42,22)); s.net(42,20,'CF')
s.R('R33',46,22,'10k'); s.wire((48,22),(49,22)); s.C('C25',51,22,'0.1u'); s.wire((53,22),(54,22)); s.part('SW','S3',56,22,knob='Sat',order=10,set='open'); s.wire((58,22),(65,22),(65,23)); shunt(s,60,22,('R','R38','1M')); s.part('D','Q1',65,25,1,model='RD5.6E',tweak='bv=8'); s.wire((65,27),(65,28)); s.part('D','Q2',65,30,3,model='RD5.6E',tweak='bv=8'); s.wire((65,32),(65,33)); s.gnd(65,33)
s.net(71,22,'CF',3); s.wire((71,22),(73,22)); tmb(s,80,('500p','33k','0.022u','0.022u','250k','1M','25k'),('C4','R8','C1','C6','VR6','VR7','VR9'),(4,2,3),16)
s.R('R59',98,16,'220k'); s.wire((100,16),(108,16)); shunt(s,103,16,('R','R32','1M')); volume(s,'VR5',108,18,knob='Master',order=5,set=4); s.wire((110,18),(112,18)); s.part('SW','K2B',114,18,**dirty); s.wire((116,18),(118,18)); s.net(118,18,'PI',1)
# clean channel: tone controls, volume with its bright switch, second stage
s.dy=90
s.net(6,16,'CLEAN IN',3); s.wire((6,16),(10,16),(10,18)); s.wire((10,16),(10,12),(14,12)); s.C('C10',16,12,'50p'); s.wire((18,12),(22,12),(22,14)); s.R('R25',10,20,'100k',1); s.part('POT','VR2',22,16,3,True,value='1M',taper='audio',mid='15',knob='Clean Treble',order=14,set=6)
s.wire((10,22),(14,22)); s.C('C7',16,22,'0.022u'); s.wire((18,22),(22,22)); s.wire((22,18),(22,25)); s.part('POT','VR1',22,27,3,True,value='250k',taper='audio',mid='15',knob='Clean Bass',order=15,set=5); s.wire((22,29),(22,30)); s.gnd(22,30); s.wire((10,22),(10,35),(14,35)); s.C('C2',16,35,'0.022u'); s.wire((18,35),(26,35),(26,27),(24,27)); s.wire((22,35),(22,37)); s.R('R42',22,39,'10k',1); s.wire((22,41),(22,43)); s.gnd(22,43)
s.wire((24,16),(36,16)); volume(s,'VR3',36,18,knob='Clean Volume',order=13,set=5); s.wire((38,18),(51,18))
for y,sw,c,v,k in ((11,'S5A','C11','220p',{'from':2,'on':'open'}),(6,'S5B','C12','100p',{'from':3})): s.wire((29,y),(31,y)); s.part('SW',sw,33,y,knob='Clean Bright',order=16,steps=3,pos=2,**k); s.C(c,37,y,v); s.wire((39,y),(43,y))
s.wire((29,6),(29,16)); s.wire((43,6),(43,18))
stage(s,54,18,'V1B','W',('R12','100k'),(('R','R14','820'),('C','C21','10u'))); s.wire((54,14),(60,14)); s.C('C9',62,14,'0.022u'); s.wire((64,14),(66,14)); s.R('R15',68,14,'470k'); s.wire((70,14),(78,14)); shunt(s,74,14,('R','R22','470k')); s.part('SW','K2C',80,14,**clean); s.wire((82,14),(84,14)); s.net(84,14,'PI',1)
s.dy=100
ltp(s,'PI','V',('V4A','V4B'),'0.022u','82k','100k','470',('C31','R36','R35','R39','R37','R41')); s.wire((33,56),(34,56)); s.C('C32',36,56,'100p'); s.wire((38,56),(40,56)); presence_tail(s,'10k','R40','VR8','C33',6); s.C('C35',52,70,'0.1u',1); s.wire((52,72),(52,78)); s.wire((31,78),(56,78)); s.R('R50',58,78,'47k'); s.wire((60,78),(62,78)); par(s,66,78,4,('R','R51','220k'),('C','C36','4700p')); s.wire((70,78),(120,78),(120,58))
grids(s,'0.022u',('C18','C34'),('R44','R45'),'BIAS')
quad(s,(('V5',None,'R60'),('V6','R66','R61'),('V7',None,'R62'),('V8','R67','R63')),'EL34','1.5k','1k',dict(zp='1.7k',zs='16',lp='8.8',ll='5m',rp='32',rs='0.32',cp='1n',watts='100',fsat='55'),dict(re='12.9',le='1.2m',fs='75',qms='6',qes='0.6'),'64')
s.dy=150
x=rectifier(s,8,60,'352','19/1.2',(('D1','Silicon',None,None),)); x=rail(s,x,66,(None,'C37','50u','HT1'),(('L','L1',dict(value='4',r='60')),'C47','16.5u','HT2')); s.wire((x,66),(x+2,66)); s.R('R53',x+4,66,'4.7k'); s.wire((x+6,66),(x+7,66)); x=dropper(s,x+7,'R52','10k','C30','100u','V'); x=dropper(s,x,'R43','10k','C29','22u','X'); x=dropper(s,x,'R34','10k','C28','22u','W')
simple_bias(s,x,('R56','47k'),('C41','10u'),('R57','15k','C40','10u'),('R58','27k'),'D9','V20','99.5',('RV1','25k',4))
s.save('36 Friedman BE-100.solder',OUT)

# ---------------------------------------------------------------- Supro Thunderbolt
s=S('Supro Thunderbolt S6420','The 1966 Thunderbolt, a 35 W combo sold as a bass amp: one gain stage, Volume and Tone, then two cathode-biased 6L6GCs with no negative feedback. Tone fades between a bass-only and a treble-only path, so the middle of its travel scoops the mids.\n\nComponent values and supply voltages are from C. J. Poulos\'s tracing of a 1966 amp (2004), checked against two later redrawings: supply 380, 370, 330 and 230 V at the points marked HT1, HT2, C and D. The redrawings differ in V1\'s cathode resistor (3.9k instead of 3.3k) and R7 (100k or 180k instead of 110k).\n\nThe phase inverter is as drawn, a paraphase whose second half gets a rather large share of the signal, so the two output tubes are driven unevenly.\n\nThe 1964 version is said to have a tube rectifier; this one has silicon diodes, drawn as a full-wave pair instead of a bridge. One input jack is drawn.\n\nNot on the drawings, so estimated: transformer and speaker internals and the output transformer\'s impedance. The original speaker is a 15-inch Jensen C15P, whose data was not found, so the cabinet uses the C15N.',19)
s.part('IN','J1',4,20,rs='1k'); s.wire((6,20),(8,20)); s.R('R1',10,20,'47k'); s.wire((12,20),(14,20)); s.C('C1',16,20,'0.005u'); s.wire((18,20),(23,20)); shunt(s,20,20,('R','R3','270k'))
stage(s,26,20,'V1','D',('R5','100k'),(('R','R4','3.3k'),('C','C2','35u'))); s.wire((26,16),(37,16)); shunt(s,34,16,('C','C3','0.001u')); s.C('C4',39,16,'0.05u'); s.wire((41,16),(44,16),(44,18)); volume(s,'P1',44,20,'500k',knob='Volume',order=1,set=5)
s.wire((46,20),(50,20)); s.wire((50,14),(50,26)); s.wire((50,14),(54,14)); s.C('C6',56,14,'0.003u'); s.wire((58,14),(67,14),(67,18)); shunt(s,62,14,('R','R7','110k')); s.wire((50,26),(54,26)); s.R('R6',56,26,'150k'); s.wire((58,26),(67,26),(67,22)); shunt(s,62,26,('C','C5','0.01u'))
s.part('POT','P2',67,20,3,True,value='500k',taper='audio',mid='15',knob='Tone',order=2,set=6); s.wire((69,20),(73,20))
stage(s,76,20,'V2A','C',('R9','270k'),(('R','R8','3.9k'),)); s.wire((76,16),(82,16)); s.C('C7',84,16,'0.05u'); s.wire((86,16),(92,16)); s.wire((89,14),(89,16)); s.net(89,14,'G1'); s.R('R10',94,16,'270k'); s.wire((96,16),(98,16),(98,20),(105,20)); shunt(s,100,20,('R','R11','12k'))
stage(s,108,20,'V2B','C',('R13','270k'),(('R','R12','2.2k'),('C','C8','35u'))); s.wire((108,16),(116,16)); s.C('C9',118,16,'0.05u'); s.wire((120,16),(126,16)); shunt(s,123,16,('R','R14','470k')); s.net(126,16,'G2',1)
s.dy=12
s.net(72,44,'G1',3); s.wire((72,44),(76,44)); s.net(72,56,'G2',3); s.wire((72,56),(76,56))
duo(s,(('V3','R15',None),('V4','R16',None)),'6L6GC','47k',None,dict(zp='5k',zs='8',lp='10',ll='18m',rp='170',rs='0.4',cp='600p',watts='35',fsat='65'),dict(re='6.4',le='0.6m',fs='70',qms='6',qes='1.1'),'32',cathode='K')
s.dy=0
x=rectifier(s,8,60,'297','28/2.6',(('D1','Silicon',None,None),)); x=rail(s,x,66,(None,'C10','20u','HT1'),(('R','R18','1k'),'C11','30u','HT2'),(('R','R19','27k'),'C12','10u','C'),(('R','R20','100k'),'C13','4u','D'))
s.net(68,62,'K'); s.wire((68,62),(68,66)); shunt(s,68,66,('R','R17','200'))
s.save('37 Supro Thunderbolt S6420.solder',OUT)

# ---------------------------------------------------------------- Two-Rock Signature '83
s=S('Two-Rock Signature 83','John Mayer\'s 50 W Two-Rock from 2004 or 2005, a Custom Reverb Signature numbered 83. High-voltage clean stages, "skyline" tone controls, a lead channel with two more stages, a reverb that a mixer stage blends in, and two 6L6GCs. The 35 W switch runs the output tubes from the transformer\'s second, lower winding.\n\nThe circuit is "Two-Rock Signature \'83, verified master netlist", revision 3.1, by The Tone Geek. Nobody has published measurements of number 83 itself. Most values come from owners\' tracings of other Custom Reverbs of the same version (Amp Garage scans SCAN0001 to 0008), and one owner measured the supplies: 449 V at HT1, 437 V at P, 369 V at B2, 364 V at B1.\n\nThe author deduced these from photos, a sister amp and a commercial plugin of number 83: slope resistor R6 100k (150k in the tracing), feedback 12k from the 4 ohm tap (4.7k in the tracing; drawn as R52, 17k from the 8 ohm tap, which is the same), bias resistors R53 and R54 200k, V1B cathode R12 3.3k (2.2k in the tracing), and the divider R43 and R44, which the author calls the leading candidate for a blurred part of the photo. The reverb driver\'s cathode R32 is 2.2k in the netlist and 3.9k in the tracing.\n\nThe author checked only the clean 50 W sound against that plugin. Lead, reverb, Deep, Mid boost and 35 W follow the tracings.\n\nEstimated here: transformer and choke internals, winding voltages, the springs, trimmer settings (TR1 to TR3) and the speaker. The opening knob positions follow a stage photo. On the drawing only: S8 lifts the tone controls off ground, S9 grounds the feedback around V1B, S10 brightens Level. Left out: the effects loop jacks and the footswitch relays, which are plain switches here.',22)
def sw(s,n,x,y,k,turn=0): s.part('SW',n,x,y,turn,**k)
clean=dict(knob='Lead',order=9,set='closed',on='open'); lead=dict(knob='Lead',order=9,set='open'); eq1=dict(knob='EQ 2',order=6,set='closed',on='open'); eq2=dict(knob='EQ 2',order=6,set='open'); deep=dict(knob='Deep',order=7,set='open'); full=dict(knob='35 W',order=16,set='closed',on='open'); low=dict(knob='35 W',order=16,set='open')
s.part('IN','J1',4,20,rs='1k'); s.wire((6,20),(11,20)); shunt(s,8,20,('R','R1','1M')); s.R('R2',13,20,'22k'); s.wire((15,20),(19,20)); stage(s,22,20,'V1A','B1',('R3','220k'),(('R','R4','3.3k'),('C','C1','4.7u')))
# tone controls: two capacitors in series ahead of Treble, the smaller one shorted by Mid boost
s.wire((22,16),(32,16),(32,18)); s.wire((32,16),(32,12),(36,12)); s.C('C2',38,12,'0.0022u'); s.wire((40,12),(44,12)); shunt(s,42,12,('R','R5','4.7M')); s.C('C3',46,12,'390p'); s.wire((48,12),(52,12),(52,14)); s.wire((44,12),(44,8)); sw(s,'S1',46,8,dict(knob='Mid boost',order=5,set='open')); s.wire((48,8),(48,12))
s.part('POT','P2',52,16,3,True,value='250k',taper='audio',mid='15',knob='Treble',order=2,set=7); s.wire((52,18),(52,20)); s.net(52,20,'TB',2)
s.R('R6',32,20,'100k',1); s.wire((32,22),(32,24)); s.wire((32,24),(36,24)); s.C('C4',38,24,'0.1u'); s.wire((40,24),(52,24),(52,26)); s.wire((46,24),(46,22)); s.net(46,22,'BT')
s.part('POT','P4',52,28,3,True,value='500k',taper='audio',mid='15',knob='Bass',order=4,set=4); s.wire((54,28),(60,28)); s.net(60,28,'BW',1); s.wire((57,28),(57,30)); s.C('C5',57,32,'0.001u',1); s.wire((57,34),(52,34)); s.wire((52,30),(52,34)); s.wire((57,34),(61,34)); s.R('R7',63,34,'10k'); s.wire((65,34),(67,34)); s.net(67,34,'TG',1)
s.wire((32,24),(32,39),(36,39)); s.C('C6',38,39,'0.01u'); s.wire((40,39),(52,39),(52,41)); rheostat(s,'P3',52,43,'250k','audio',knob='Middle',order=3,set='6.7')
s.wire((52,45),(52,48)); s.wire((52,47),(48,47)); s.net(48,47,'TG',3); sw(s,'S8',52,50,dict(set='closed'),1); s.wire((52,52),(52,53)); s.gnd(52,53); s.wire((52,47),(57,47),(57,48)); s.R('R8',57,50,'22M',1); s.wire((57,52),(57,53)); s.gnd(57,53)
# gain, bright, second stage
s.wire((54,16),(68,16),(68,18)); s.wire((58,16),(58,13)); s.net(58,13,'TO'); shunt(s,62,16,('R','R9','22M')); volume(s,'P1',68,20,knob='Gain',order=1,set='6.3')
s.wire((68,16),(68,10),(70,10)); s.C('C7',72,10,'180p'); s.wire((74,10),(75,10)); sw(s,'S2',77,10,dict(knob='Bright',order='1.5',set='open')); s.wire((79,10),(80,10),(80,20)); s.wire((70,20),(84,20)); s.wire((74,20),(74,23)); s.net(74,23,'GW',2)
par(s,88,20,-4,('R','R10','220k'),('C','C8','470p')); s.wire((92,20),(99,20)); s.wire((95,20),(95,23)); s.net(95,23,'G1',2); stage(s,102,20,'V1B','B1',('R11','150k'),(('R','R12','3.3k'),('C','C9','4.7u')))
s.wire((102,16),(108,16)); s.wire((105,16),(105,13)); s.net(105,13,'P1'); s.C('C10',110,16,'0.022u'); s.wire((112,16),(118,16)); shunt(s,115,16,('R','R13','1M')); s.net(118,16,'CL',1)
# EQ 1/2, Deep, and the small feedback around V1B, which S9 grounds
s.dy=54
s.net(4,10,'TB',3); s.wire((4,10),(10,10)); sw(s,'K1A',12,10,eq1); s.wire((14,10),(16,10)); s.C('C11',18,10,'0.0047u'); s.wire((20,10),(22,10)); s.net(22,10,'TG',1); s.wire((7,10),(7,16),(10,16)); sw(s,'K1B',12,16,eq2); s.wire((14,16),(22,16)); s.net(22,16,'BT',1)
s.net(30,10,'BW',3); s.wire((30,10),(36,10)); sw(s,'K1C',38,10,eq1); s.wire((40,10),(42,10)); s.R('R14',44,10,'100k'); s.wire((46,10),(48,10)); s.net(48,10,'TO',1); s.wire((33,10),(33,16),(36,16)); sw(s,'K1D',38,16,eq2); s.wire((40,16),(48,16)); s.net(48,16,'BT',1)
for y,n,r,k in ((10,'GW','R15','S3A'),(16,'BT','R16','S3B')): s.net(56,y,n,3); s.wire((56,y),(58,y)); s.R(r,60,y,'270k'); s.wire((62,y),(64,y)); sw(s,k,66,y,deep)
s.wire((68,10),(74,10)); s.wire((68,16),(72,16),(72,10)); par(s,78,10,4,('C','C12','0.01u'),('R','R17','1M')); s.wire((82,10),(85,10)); shunt(s,85,10,('R','R18','10k'))
s.net(94,10,'G1',3); s.wire((94,10),(96,10)); s.R('R19',98,10,'22M'); s.wire((100,10),(106,10)); series(s,103,10,('SW','S9',dict(set='open'))); s.C('C13',108,10,'0.047u'); s.wire((110,10),(112,10)); s.R('R20',114,10,'22M'); s.wire((116,10),(118,10)); s.net(118,10,'P1',1)
# lead channel
s.dy=76
s.net(3,20,'CL',3); s.wire((3,20),(5,20)); sw(s,'K2A',7,20,lead); s.wire((9,20),(13,20)); series(s,11,20,('SW','K2B',clean)); s.R('R21',15,20,'220k'); s.wire((17,20),(20,20),(20,22)); s.part('POT','TR1',20,24,3,True,value='25k',taper='linear',set=5); s.wire((20,26),(20,28)); s.R('R22',20,30,'22k',1); s.wire((20,32),(20,33)); s.gnd(20,33); s.wire((22,24),(26,24)); s.R('R23',28,24,'68k'); s.wire((30,24),(33,24))
def lead_stage(x,v,rp,rk,c,cs,co,ro,pot,k):
    """a stage with a capacitor from plate to cathode, then coupling capacitor, resistor and level control"""
    stage(s,x,24,v,'B2',rp,(rk,c)); s.wire((x,20),(x+14,20)); s.wire((x+8,20),(x+8,23)); s.C(cs,x+8,25,'470p',1); s.wire((x+8,27),(x+8,29),(x+4,29)); s.C(co[0],x+16,20,co[1]); s.wire((x+18,20),(x+20,20)); s.R(ro[0],x+22,20,ro[1]); s.wire((x+24,20),(x+28,20),(x+28,22)); volume(s,pot,x+28,24,'100k',**k)
lead_stage(36,'V2A',('R24','220k'),('R','R25','3.3k'),('C','C14','4.7u'),'C15',('C16','0.01u'),('R26','100k'),'P6',dict(knob='Lead gain',order=10,set=6)); s.wire((66,24),(70,24)); s.R('R27',72,24,'180k'); s.wire((74,24),(79,24))
lead_stage(82,'V2B',('R28','150k'),('R','R29','2.2k'),('C','C17','4.7u'),'C18',('C19','0.0047u'),('R30','180k'),'P7',dict(knob='Lead level',order=11,set=8)); s.wire((112,24),(116,24)); sw(s,'K2C',118,24,lead); s.wire((120,24),(122,24)); s.net(122,24,'MA',1); s.net(114,12,'CL',3); s.wire((114,12),(116,12)); sw(s,'K2D',118,12,clean); s.wire((120,12),(122,12)); s.net(122,12,'MA',1)
# master, reverb driver, springs and recovery
s.dy=112
s.net(3,20,'MA',3); s.wire((3,20),(8,20)); volume(s,'P5',8,22,knob='Master',order=8,set='3.5'); s.wire((10,22),(15,22)); shunt(s,13,22,('C','C20','20p')); s.net(15,22,'MW',1)
s.net(20,20,'MW',3); s.wire((20,20),(22,20)); s.C('C21',24,20,'470p'); s.wire((26,20),(35,20)); shunt(s,30,20,('R','R31','1M')); s.part('TRIODE','V3',38,20,model='12AT7'); s.wire((38,23),(38,25),(42,25)); shunt(s,38,25,('R','R32','2.2k'),('C','C22','4.7u'))
s.part('XFMR','T3',48,14,zp='22.8k',zs='8',lp='20',ll='100m',rp='1.2k',rs='0.8',cp='100p',watts='3.5',fsat='120'); s.wire((38,17),(38,16),(46,16)); s.wire((46,12),(43,12),(43,10)); s.net(43,10,'RD'); s.wire((50,12),(54,12),(54,13),(59,13)); s.wire((50,16),(54,16),(54,15),(59,15)); s.wire((54,16),(54,18)); s.gnd(54,18)
s.part('SPRING','RV1',62,14,zin='8',zout='2250',decay='2.2',gain='0.15'); s.wire((65,15),(67,15),(67,18)); s.gnd(67,18); s.wire((65,13),(70,13),(70,20),(77,20)); shunt(s,73,20,('R','R33','220k')); stage(s,80,20,'V4A','B4',('R34','100k'),(('R','R35','1.5k'),('C','C23','4.7u')))
s.wire((80,16),(84,16)); s.C('C24',86,16,'0.0022u'); s.wire((88,16),(94,16),(94,18)); volume(s,'P8',94,20,'100k',taper='linear',mid='50',knob='Reverb',order=12,set=2); s.wire((96,20),(100,20)); s.R('R36',102,20,'180k'); s.wire((104,20),(106,20)); s.net(106,20,'MX',1)
# mixer stage with its small feedback, Level, and the divider thought to sit under the second blurred square
s.dy=140
s.net(3,20,'MW',3); s.wire((3,20),(6,20)); s.R('R37',8,20,'470k'); s.wire((10,20),(24,20)); s.wire((12,20),(12,17)); s.net(12,17,'MX'); shunt(s,15,20,('R','R38','220k'),('C','C25','40p')); par(s,28,20,-4,('R','R39','220k'),('C','C26','470p')); s.wire((32,20),(41,20)); stage(s,44,20,'V4B','B4',('R40','100k'),(('R','R41','1.5k'),('C','C27','4.7u')))
s.net(4,36,'MX',3); s.wire((4,36),(6,36)); s.R('R42',8,36,'44M'); s.wire((10,36),(12,36)); s.C('C28',14,36,'0.047u'); s.wire((16,36),(18,36)); s.net(18,36,'P4',1)
s.wire((44,16),(52,16)); s.wire((48,16),(48,13)); s.net(48,13,'P4'); s.C('C29',54,16,'0.047u'); s.wire((56,16),(64,16),(64,18)); volume(s,'P9',64,20,'250k',taper='linear',mid='50',knob='Level',order=15,set='4.8')
s.wire((60,16),(60,10),(62,10)); s.C('C30',64,10,'470p'); s.wire((66,10),(68,10)); sw(s,'S10',70,10,dict(set='open')); s.wire((72,10),(74,10),(74,20)); s.wire((66,20),(76,20)); s.R('R43',78,20,'470k'); s.wire((80,20),(88,20)); shunt(s,84,20,('R','R44','470k')); s.net(88,20,'PI',1)
# power amp; the real feedback comes from the 4 ohm tap through 12k, which is 17k from the 8 ohm one
s.dy=142
ltp(s,'PI','P',('V5A','V5B'),'0.022u','110k','120k','820',('C31','R45','R46','R47','R48','R49')); s.R('R50',31,75,'24k',1); s.wire((31,77),(31,80)); s.R('R51',31,82,'390',1); s.wire((31,84),(31,86)); s.gnd(31,86); s.C('C32',52,70,'0.1u',1); s.wire((52,72),(52,78)); s.wire((31,78),(56,78)); s.R('R52',58,78,'17k')
presence_shunt(s,40,78,'P10','2k',(('C','C33','1u'),),order=13,setting=6)
grids(s,'0.1u',('C34','C35'),('R53','R54'),'BIAS',leak='200k')
duo(s,(('V6','R55','R57'),('V7','R56','R58')),'6L6GC','3.3k','470',dict(zp='4k',zs='8',lp='72',ll='40m',rp='95',rs='0.15',cp='120p',watts='50',fsat='50'),dict(re='6.9',le='0.7m',fs='85',qms='7',qes='0.95'),'42',fb=78)
# supplies: one winding for 50 W, another for 35 W that always feeds the mixer and reverb recovery
s.dy=170
x=rectifier(s,8,68,'340','25/1.6',(('D1','Silicon',None,None),)); rail(s,x,74,(None,'C40','107u','HV1')); s.wire((x,74),(40,74)); shunt(s,x+4,74,('R','R60','440k')); sw(s,'S4A',42,74,full); s.wire((44,74),(51,74)); s.wire((48,74),(48,72)); s.net(48,72,'HT1'); s.part('L','L1',53,74,value='4',r='65'); s.wire((55,74),(58,74))
rail(s,58,74,(None,'C41','20u','HT2'),(('R','R61','2k'),'C42','20u','P'),(('R','R62','22k'),'C43','20u','B2'),(('R','R63','2.2k'),'C44','22u','B1'))
s.net(98,74,'HT2',3); s.wire((98,74),(105,74)); shunt(s,101,74,('R','R64','150k')); s.R('R65',107,74,'10k'); s.wire((109,74),(111,74)); s.net(111,74,'RD',1)
both_halves(s,120,74,('V20','V21'),'296','40',('D2','D3'),0); s.wire((134,74),(146,74)); shunt(s,137,74,('C','C45','50u')); s.R('R66',148,74,'22k'); s.wire((150,74),(156,74)); shunt(s,153,74,('C','C46','45u')); s.net(156,74,'B4',1); s.wire((141,74),(141,68),(143,68)); sw(s,'S4B',145,68,low); s.wire((147,68),(149,68)); s.net(149,68,'HT1',1)
s.wire((8,100),(36,100)); shunt(s,32,100,('C','C47','100u')); s.part('D','D4',38,100,model='1N4007'); s.wire((40,100),(42,100)); s.R('R67',44,100,'100'); s.wire((46,100),(50,100),(50,102)); s.part('VAC','V22',50,104,value='50',rs='20',freq='60'); s.wire((50,106),(50,108)); s.gnd(50,108)
for x,p,v,f,k,n in ((8,'TR2','3.5','R68',full,'S4C'),(20,'TR3','1.45','R69',low,'S4D')): s.wire((x,100),(x,102)); s.part('POT',p,x,104,3,True,value='10k',taper='linear',set=v); s.wire((x,106),(x,108)); s.R(f,x,110,'15k',1); s.wire((x,112),(x,113)); s.gnd(x,113); s.wire((x+2,104),(x+3,104)); sw(s,n,x+5,104,k); s.wire((x+7,104),(x+8,104)); s.net(x+8,104,'BIAS',1)
s.save("38 Two-Rock Signature 83.solder",OUT)

# ---------------------------------------------------------------- Marshall JMP-1
def jmp1():
    s=S('Marshall JMP-1','''Marshall's MIDI rack preamp of 1992, two ECC83s and a dozen op-amps under digital control. Channel: 1 Clean 1, 2 Clean 2, 3 OD 1, 4 OD 2. The clean channels go through one tube, the overdrive channels clip an op-amp and diodes in front of the other. Then come active tone controls, flat at 5.

There is no power amp in it, and none is drawn: this is the left master output straight into the cabinet, as through a power amp without a sound of its own. The preamp's speaker emulation isn't drawn, since the Cabinet page does that job.

The display of the real one counts Gain and Volume to 20, so halve its numbers. For tone, 5 is 0, 0 is -6 and 10 is +6. Output is the master knob. Marshall's factory patch "800's" is where the knobs start: OD 1, Gain 15, Volume 16, Bass +6, Middle 0, Treble +3, Presence +3.

Component values are from Marshall's drawings JMP1-61-04, issue 10 (December 2001). The steps of the gain, volume and tone chips (TC9176, TC9170) are from Toshiba's data sheets; here they turn smoothly.

Simplified: the 10 dB and 2 dB halves of each volume chip are one control. The chips and transistors that switch channels are plain switches. Bass shift turns both of its transistors together on the drawing, which would take bass off the clean channels; the handbook says it adds body there, so on those it works the other way round here. Op-amps that never come near their limits are simulated without them. Left out: effects loop, right output, headphones, emulated outputs, MIDI.

Not on the drawings, so estimated: the high voltage. An owner measured 160 V, which fits the 350 V capacitors in front of 53k. Also estimated: transformer resistance and the data of the M5201 op-amps. Not compared with a real JMP-1.''',2)
    AMP=dict(vcc='15',vee='-15'); easy=dict(limits='never reached',**AMP); ch=dict(knob='Channel',order=1,steps='4',pos='3'); shift=dict(knob='Bass shift',order=9,set='open')
    clean=dict(on='open',**{'from':'3'},**ch); od=dict(**{'from':'3'},**ch)
    def sw(n,x,y,turn=0,**k): s.part('SW',n,x,y,turn,**k)
    def ic(n,x,y,model='TL072',**k):
        """op-amp with + at (x-3,y+1) and - at (x-3,y-1)"""
        s.part('OPAMP',n,x,y,2,True,model=model,**k)
    def follow(x,y): s.wire((x-3,y-1),(x-3,y-4),(x+4,y-4),(x+4,y)); s.wire((x+3,y),(x+4,y))
    def invert(x,y,r,c=None):
        """feedback parts over an op-amp whose + input is grounded"""
        s.wire((x-3,y-1),(x-3,y-5)); s.wire((x-3,y-5),(x-2,y-5)); s.R(r[0],x,y-5,r[1]); s.wire((x+2,y-5),(x+4,y-5),(x+4,y)); s.wire((x+3,y),(x+4,y)); s.wire((x-3,y+1),(x-3,y+3)); s.gnd(x-3,y+3)
        if c: s.wire((x-3,y-5),(x-3,y-9),(x-2,y-9)); s.C(c[0],x,y-9,c[1]); s.wire((x+2,y-9),(x+4,y-9),(x+4,y-5))
    def feedback(x,y,minus,switch,r,c,out):
        """one of the two feedback networks of a switching op-amp, between its - input and its output. The leg to ground hangs on (x+7,y)"""
        s.net(x,y,minus,3); s.wire((x,y),(x+1,y)); sw(switch[0],x+3,y,**switch[1]); s.wire((x+5,y),(x+14,y)); par(s,x+18,y,-4,('R',*r),('C',*c)); s.wire((x+22,y),(x+24,y)); s.net(x+24,y,out,1)
    # input stage: one op-amp chip with two inputs, each with its own gain
    s.part('IN','J1',4,20,rs='1k'); x=row(s,6,20,('R','R187','10k')); s.wire((x,20),(x+2,20)); down(s,x+1,20,'C','C120','100p'); x=row(s,x+2,20,('C','C121','0.1u')); s.wire((x,20),(x+5,20)); down(s,x+2,20,'R','R188','1M')
    u=x+8; ic('IC34',u,19,'4558',**AMP); s.wire((u-3,18),(u-3,15)); s.net(u-3,15,'M1'); s.wire((u+3,19),(u+8,19)); s.net(u+5,16,'D1'); s.wire((u+5,16),(u+5,19)); x=row(s,u+8,19,('C','C89','10u')); s.wire((x,19),(x+2,19),(x+2,21))
    volume(s,'IC24B',x+2,23,'14k',mid='10',knob='Gain',order=2,set=7.5); s.wire((x+4,23),(x+7,23)); s.net(x+7,23,'DRIVE',1)
    X=58; feedback(X,20,'M1',('IC34A',od),('R190','82k'),('C122','470p'),'D1'); k=X+7
    s.wire((k,20),(k,22)); s.R('R189',k,24,'15k',1); s.wire((k,26),(k,28)); down(s,k,28,'C','C119','0.022u'); s.wire((k,28),(k+5,28),(k+5,30)); s.C('C116',k+5,32,'0.068u',1); s.wire((k+5,34),(k+5,35)); down(s,k+5,35,'R','R183','220k'); s.wire((k+5,35),(k+10,35),(k+10,36)); sw('TR14',k+10,38,1,**shift); s.wire((k+10,40),(k+10,42)); s.gnd(k+10,42)
    X=92; feedback(X,20,'M1',('IC34B',clean),('R191','56k'),('C123','100p'),'D1'); k=X+7
    s.wire((k,20),(k,22)); s.R('R192',k,24,'27k',1); s.wire((k,26),(k,30)); s.wire((k+5,20),(k+5,21)); s.R('R193',k+5,23,'15k',1); sw('TR15',k+5,27,1,**{'from':'2'},**ch); s.wire((k+5,29),(k+5,30),(k,30)); down(s,k,30,'C','C124','0.033u')
    def stack(A,y,n,v,foot,joined=None):
        """the passive tone network both tubes use, from (A,y). n, v: treble cap, slope resistor, bass cap, resistor behind it, mid cap, bass resistor. The sum of treble and bass is at (A+14,y+5)"""
        s.wire((A,y),(A+1,y)); s.C(n[0],A+3,y,v[0]); s.wire((A,y),(A,y+2)); s.R(n[1],A,y+4,v[1],1); s.wire((A,y+6),(A,y+12)); s.wire((A,y+10),(A+1,y+10)); s.C(n[2],A+3,y+10,v[2]); s.wire((A+5,y+10),(A+7,y+10)); s.R(n[3],A+9,y+10,v[3]); s.wire((A+11,y+10),(A+14,y+10))
        s.C(n[4],A,y+14,v[4],1); s.wire((A,y+16),(A,y+20)); s.wire((A+6,y+10),(A+6,y+12)); s.R(n[5],A+6,y+14,v[5],1); s.wire((A+6,y+16),(A+6,y+20)); s.wire((A,y+20),(A+6,y+20)); s.wire((A+14,y),(A+14,y+10))
        foot(A+6,y+20)
    # clean channels
    s.dy=36; s.net(3,20,'DRIVE',3); s.wire((3,20),(4,20)); x=row(s,4,20,('C','C64','0.22u'),('R','R123','1k')); s.wire((x,20),(x+5,20)); down(s,x+2,20,'R','R65','680k'); t=x+8
    stage(s,t,20,'VB1A','HT',('R63','100k'),None); s.wire((t,23),(t,24)); s.R('R223',t,26,'1.5k',1); s.wire((t,28),(t,29),(t+4,29)); shunt(s,t,29,('R','R66','1.5k'),('C','C27','2.2u')); s.wire((t,16),(t+9,16)); A=t+9
    def foot(X,Y):
        s.wire((X,Y-9),(X+5,Y-9)); s.R('R76',X+5,Y-7,'22k',1); sw('TR4',X+5,Y-3,1,**(shift|dict(set='closed',on='open'))); s.wire((X+5,Y-1),(X+5,Y),(X,Y)); down(s,X,Y,'R','R75','6.8k')
    stack(A,16,('C35','R81','C34','R78','C33','R77'),('220p','100k','0.1u','82k','0.047u','82k'),foot); s.wire((A+5,16),(A+6,16)); par(s,A+10,16,-4,('R','R80','220k'),('R','R79','330k'))
    s.wire((A+14,21),(A+16,21)); par(s,A+20,21,-4,('R','R101','680k'),('C','C56','100p')); s.wire((A+24,21),(A+30,21)); down(s,A+27,21,'R','R84','1M'); t=A+33; stage(s,t,21,'VB1B','HT',('R82','100k'),(('R','R83','2.7k'),('C','C36','2.2u')))
    s.wire((t,17),(t+6,17)); x=row(s,t+6,17,('C','C52','0.047u')); s.wire((x,17),(x+3,17)); s.wire((x+3,17),(x+3,19)); s.R('R94',x+3,21,'680k',1); s.wire((x+3,23),(x+3,24)); down(s,x+3,24,'R','R93','82k'); s.wire((x+3,24),(x+7,24)); s.net(x+7,24,'CLEAN',1)
    # overdrive channels: an op-amp with a gain of 196 clips, then diodes, then the tube
    s.dy=80; s.net(3,20,'DRIVE',3); s.wire((3,20),(3,21),(6,21)); ic('IC19A',9,20,**easy); follow(9,20); x=row(s,13,20,('C','C84','0.047u')); s.wire((x,20),(x+4,20)); down(s,x+2,20,'R','R141','68k'); x=row(s,x+4,20,('R','R143','5.1k')); s.wire((x,20),(x+3,20)); u=x+6; ic('IC19B',u,21,**AMP); invert(u,21,('R142','1M'),('C85','22p'))
    s.wire((u+4,21),(u+6,21)); x=row(s,u+6,21,('R','R144','5.6k'),('C','C86','0.22u')); g=x+22; s.wire((x,21),(g-3,21))
    for i,(n,r) in enumerate((('BR3A',1),('BR3B',3))): X=x+2+5*i; s.wire((X,21),(X,23)); s.part('D',n,X,25,r,model='1N4007',tweak='n=5.4'); s.wire((X,27),(X,28)); s.gnd(X,28)
    s.wire((x+12,21),(x+12,23)); sw('IC12A',x+12,25,1,**clean); s.wire((x+12,27),(x+12,28)); s.gnd(x+12,28); down(s,x+16,21,'R','R125','1M')
    s.dy=81; follower(s,g,'VB2A','VB2B','220k','2.2k','100k','HT',('R126','R124','R127')); x=row(s,g+10,22,('C','C51','0.047u')); s.wire((x,22),(x+3,22),(x+3,24)); s.R('R92',x+3,26,'330k',1); s.wire((x+3,28),(x+3,29)); down(s,x+3,29,'R','R91','680k'); s.wire((x+3,29),(x+7,29)); s.net(x+7,29,'OD',1)
    # OD 1 goes on through a divider, OD 2 through a tone network
    two=dict(**{'from':'4'},**ch); one=dict(on='open',**two)
    s.dy=116; s.net(3,16,'OD',3); s.wire((3,16),(5,16)); sw('IC12B0',7,16,**one); s.wire((9,16),(12,16)); s.wire((12,16),(12,18)); s.R('R122',12,20,'680k',1); s.wire((12,22),(12,24)); down(s,12,24,'R','R121','82k'); s.wire((12,24),(16,24)); s.net(16,24,'OD1',1)
    s.net(25,16,'OD',3); s.wire((25,16),(27,16)); sw('IC12B1',29,16,**two); s.wire((31,16),(36,16))
    def foot(X,Y): s.wire((X,Y),(X+4,Y)); shunt(s,X,Y,('R','R95','3.9k'),('R','R96','2.2k'))
    stack(36,16,('C55','R100','C54','R98','C53','R97'),('470p','33k','0.022u','100k','0.022u','36k'),foot); s.wire((41,16),(43,16)); s.R('R99',45,16,'100k'); s.wire((47,16),(50,16)); s.wire((50,21),(55,21),(55,22)); s.R('R119',55,24,'220k',1); s.wire((55,26),(55,28)); down(s,55,28,'R','R120','330k'); s.wire((55,28),(59,28)); s.net(59,28,'OD2',1)
    for y,n,arms in ((15,'CLEAN',(('IC12C0',clean),)),(19,'OD1',(('IC12C2',od),('IC12C2B',one))),(23,'OD2',(('IC12C3',two),))):
        s.net(77,y,n,3); x=77
        for name,k in arms: s.wire((x,y),(x+3,y)); sw(name,x+5,y,**k); x+=7
        s.wire((x,y),(92,y))
    s.wire((92,15),(92,23)); s.wire((92,21),(95,21)); ic('IC18',98,20,'4558',**easy); follow(98,20); s.wire((102,20),(105,20)); s.net(105,20,'ATI',1)
    # active tone controls: each filter's output is added to what goes out (boost) or to what comes in (cut)
    s.dy=164; s.net(3,20,'ATI',3); s.wire((3,20),(4,20)); x=row(s,4,20,('C','C87','22u'),('R','R150','10k')); s.wire((x,20),(x+6,20)); s.net(x+3,17,'CUT'); s.wire((x+3,17),(x+3,20)); u=x+9; ic('IC22A',u,21,**AMP); invert(u,21,('R152','10k'),('C94','47p'))
    s.wire((u+4,21),(u+10,21)); s.net(u+7,18,'TONE'); s.wire((u+7,18),(u+7,21)); x=row(s,u+10,21,('R','R151','10k')); s.wire((x,21),(x+6,21)); s.net(x+3,18,'BOOST'); s.wire((x+3,18),(x+3,21)); u=x+9; ic('IC22B',u,22,**AMP); invert(u,22,('R173','10k')); x=row(s,u+4,22,('R','R172','470')); s.wire((x,22),(x+2,22)); s.net(x+2,22,'ATO',1)
    def control(x,y,cap,r,pot,knob,order,setting):
        """a filter's output at (x,y), through a capacitor or not, to its control between BOOST (10) and CUT (0)"""
        x=row(s,x,y,*((('C',*cap),) if cap else ()),('R',*r)); s.wire((x,y),(x+4,y),(x+4,y-1)); s.part('POT',pot,x+4,y-3,value='100k',taper='equalizer',knob=knob,order=order,set=setting); s.wire((x+2,y-3),(x+1,y-3)); s.net(x+1,y-3,'BOOST',3); s.wire((x+6,y-3),(x+7,y-3)); s.net(x+7,y-3,'CUT',1)
    s.dy=192; s.net(3,20,'TONE',3); s.wire((3,20),(4,20)); x=row(s,4,20,('C','C104','0.22u')); s.wire((x,20),(x+4,20)); down(s,x+2,20,'R','R176','47k'); x=row(s,x+4,20,('R','R175','4.7k')); q=x+1; s.wire((x,20),(x+2,20)); x=row(s,x+2,20,('R','R174','10k')); s.wire((x,20),(x+5,20)); down(s,x+2,20,'C','C102','0.1u'); u=x+8; ic('IC22C',u,19,**easy); follow(u,19)
    s.wire((q,20),(q,11),(q+3,11)); s.C('C103',q+5,11,'0.22u'); s.wire((q+7,11),(u+4,11),(u+4,15)); s.wire((u+4,19),(u+6,19)); control(u+6,19,('C105','2.2u'),('R177','2.7k'),'IC31B','Bass',4,10)
    s.dx=70; s.net(3,20,'TONE',3); s.wire((3,20),(4,20)); x=row(s,4,20,('R','R157','10k')); q=x+2; s.wire((x,20),(x+4,20)); down(s,q,20,'C','C96','0.047u'); x=row(s,x+4,20,('C','C95','0.01u')); s.wire((x,20),(x+7,20)); down(s,x+2,20,'R','R155','22k'); u=x+10; ic('IC22D',u,19,**easy)
    s.wire((u-3,18),(u-3,15)); s.wire((u-3,15),(u-2,15)); s.R('R153',u,15,'10k'); s.wire((u+2,15),(u+4,15),(u+4,19)); s.wire((u+3,19),(u+6,19)); s.wire((u-3,18),(u-5,18),(u-5,22)); down(s,u-5,22,'R','R154','10k'); s.wire((q,20),(q,11),(q+4,11)); s.R('R156',q+6,11,'6.8k'); s.wire((q+8,11),(u+4,11),(u+4,15)); control(u+6,19,None,('R158','6.8k'),'IC31A','Middle',5,5)
    s.dx,s.dy=0,226; s.net(3,20,'TONE',3); s.wire((3,20),(4,20)); x=row(s,4,20,('C','C106','4700p')); q=x+2; s.wire((x,20),(q+15,20)); s.wire((q+15,20),(q+16,20)); s.R('R163',q+18,20,'10k'); s.wire((q+20,20),(q+23,20)); s.wire((q,20),(q,22)); s.C('C107',q,24,'4700p',1); s.wire((q,26),(q,28)); down(s,q,28,'R','R159','10k'); x=row(s,q,28,('C','C97','4700p')); s.wire((x,28),(x+4,28)); down(s,x+2,28,'R','R160','10k'); x=row(s,x+4,28,('R','R162','10k')); s.wire((x,28),(q+20,28),(q+20,22),(q+23,22)); down(s,x+2,28,'R','R161','10k')
    u=q+26; ic('IC23A',u,21,**easy); s.wire((u-3,20),(u-3,16)); s.wire((u-3,16),(u-2,16)); s.R('R164',u,16,'10k'); s.wire((u+2,16),(u+4,16),(u+4,21)); s.wire((u+3,21),(u+4,21)); x=row(s,u+4,21,('R','R180','10k')); s.wire((x,21),(x+3,21)); u=x+6; ic('IC23B',u,22,**easy); invert(u,22,('R179','10k')); s.wire((u+4,22),(u+6,22)); control(u+6,22,('C108','1u'),('R178','6.8k'),'IC32B','Presence',7,7.5)
    s.dx=88; s.net(3,20,'TONE',3); s.wire((3,20),(4,20)); x=row(s,4,20,('C','C98','0.01u')); q=x+1; s.wire((x,20),(x+2,20)); x=row(s,x+2,20,('C','C99','4700p')); s.wire((x,20),(x+5,20)); down(s,x+2,20,'R','R165','10k'); u=x+8; ic('IC23C',u,19,**easy); follow(u,19); s.wire((q,20),(q,11),(q+3,11)); s.R('R182',q+5,11,'10k'); s.wire((q+7,11),(u+4,11),(u+4,15)); s.wire((u+4,19),(u+6,19)); control(u+6,19,('C109','0.22u'),('R181','6.8k'),'IC32A','Treble',6,7.5)
    # in a second column: volume, another switching op-amp, louder on the overdrive channels
    s.dx,s.dy=150,0; s.net(3,20,'ATO',3); s.wire((3,20),(4,20)); x=row(s,4,20,('C','C80','0.1u')); s.wire((x,20),(x+5,20)); down(s,x+2,20,'R','R140','100k'); u=x+8; ic('IC17',u,19,'4558',**AMP); s.wire((u-3,18),(u-3,15)); s.net(u-3,15,'M2'); s.wire((u+3,19),(u+8,19)); s.net(u+5,16,'D2'); s.wire((u+5,16),(u+5,19)); x=row(s,u+8,19,('C','C92','10u')); s.wire((x,19),(x+2,19),(x+2,21))
    volume(s,'IC24A',x+2,23,'14k',mid='10',knob='Volume',order=3,set=8); x=row(s,x+4,23,('C','C111','10u')); s.wire((x,23),(x+3,23)); s.net(x+3,23,'DRY',1)
    X=56; feedback(X,20,'M2',('IC17A',od),('R137','47k'),('C78','1000p'),'D2'); series(s,X+7,20,('R','R136','10k'),('C','C77','2.2u'))
    X=90; feedback(X,20,'M2',('IC17B',clean),('R138','33k'),('C79','100p'),'D2'); series(s,X+7,20,('R','R139','15k'),('C','C81','10u'))
    # mixer with the effects loop turned down, master and output
    s.dy=36; s.net(3,20,'DRY',3); s.wire((3,20),(8,20)); down(s,6,20,'R','R34','40.9k'); x=row(s,8,20,('R','R169','33k')); s.wire((x,20),(x+4,20)); down(s,x+2,20,'R','IC30B','100k'); x=row(s,x+4,20,('R','R171','33k')); s.wire((x,20),(x+3,20)); u=x+6; ic('IC33A',u,21,**easy); invert(u,21,('R196','47k')); x=row(s,u+4,21,('C','C125','10u')); s.wire((x,21),(x+3,21),(x+3,22)); v=x+3
    s.part('POT','RV1',v,24,3,True,value='10k',taper='linear',knob='Output',order=8,set=7); s.wire((v,26),(v,29)); s.gnd(v,29); s.wire((v+2,24),(v+7,24)); down(s,v+5,24,'R','R29','12.7k'); x=row(s,v+7,24,('R','R23','10k')); s.wire((x,24),(x+4,24)); u=x+7; ic('IC2A',u,23,'LM741',**AMP)
    s.wire((u-3,22),(u-3,18)); s.wire((u-3,18),(u-2,18)); s.R('R22',u,18,'10k'); s.wire((u+2,18),(u+4,18),(u+4,23)); s.wire((u-3,18),(u-3,14),(u-2,14)); s.C('C9',u,14,'470p'); s.wire((u+2,14),(u+4,14),(u+4,18)); s.wire((u+3,23),(u+4,23)); s.wire((u-3,22),(u-5,22),(u-5,26)); down(s,u-5,26,'R','R21','4.7k'); x=row(s,u+4,23,('C','C8','10u')); s.wire((x,23),(x+4,23)); down(s,x+2,23,'R','R20','1M'); x=row(s,x+4,23,('R','R19','470')); s.wire((x,23),(x+4,23)); s.part('OUT','OUT1',x+6,23,fs='10')
    # high voltage
    s.dy=76; e=rectifier(s,20,28,'194','400',(('D4',dict(model='Silicon'),None,None),),name='TX1'); x=rail(s,e,34,(None,'C15','10u','RAW'),(('R','R37','5.6k'),'C14','10u','B'),(('R','R64','47k'),'C57','10u','HT'))
    s.save('39 Marshall JMP-1.solder',OUT)
jmp1()

# ---------------------------------------------------------------- Tone King Imperial MK II
s=S('Tone King Imperial MK II','The 20 W, 1x12 combo with two 6V6GTs, shared cathode bias, a GZ34 rectifier and no negative feedback. Rhythm is a blackface-style channel with treble and bass, Lead a tweed-style one with a single tone control and one more gain stage. Mid-Bite turned up tightens the lows, adds upper mids and adds gain.\n\nNo schematic of the MK II was found. This is Tone King\'s own drawing of the amp before it, the 20th Anniversary Imperial (models 200 and 202, rev B, 2011 and 2012), which has the same channels, tubes, controls and cathode bias as the MK II manual describes. Where Tone King changed values between the two, this has the older ones.\n\nThe drawing gives no voltages. The power transformer is set so that the supplies land near what a builder of this circuit reports: about 350 V at B3 and 80 V more on the plates, with the 6V6s idling at about 113 % of 14 W.\n\nThe tremolo is a MOSFET oscillator that moves the grids of the output tubes. With Depth on 10 it cuts them off completely.\n\nNot on the drawing, so estimated: transformer, choke and spring tank internals, pot tapers at half turn, and the MOSFET\'s turn-on voltage. R56 is an addition: the 220k that Fender puts across the springs. Without it the ideal coil makes the reverb howl at 26 kHz. The speaker is a stand-in, a typical American 12-inch, because Eminence publishes nothing about Tone King\'s own.\n\nLeft out: the attenuator, which on the MK II is a different one (Ironman II) with no published circuit, and the footswitch. The relays are plain switches.\n\nSettings the manual suggests. Rhythm, clean: Volume 3, Treble 4, Bass 6, Reverb 5. Lead, rock and roll: Volume 6, Tone 5, Mid-Bite 8, Reverb 2.',1)
rhythm=dict(knob='Lead',order=1,set='closed',on='open'); lead=dict(knob='Lead',order=1,set='open'); still=dict(knob='Tremolo',order=9,set='closed',on='open'); trem=dict(knob='Tremolo',order=9,set='open')
# shared first stage, Rhythm channel
s.part('IN','J1',4,20,rs='1k'); s.wire((6,20),(8,20)); s.C('C1',10,20,'0.047u'); s.wire((12,20),(16,20)); shunt(s,14,20,('R','R2','1M')); s.R('R1',18,20,'1.6k'); s.wire((20,20),(22,20)); stage(s,25,20,'V1B','B4',('R4','100k'),(('R','R3','820'),)); s.wire((25,16),(35,16)); s.wire((30,13),(30,16)); s.net(30,13,'P1')
s.wire((35,16),(35,18)); s.wire((35,16),(35,12),(39,12)); s.C('C2',41,12,'250p'); s.wire((43,12),(47,12),(47,14)); s.R('R5',35,20,'100k',1); s.wire((35,22),(39,22)); s.C('C3',41,22,'0.1u'); s.wire((43,22),(47,22)); s.wire((35,22),(35,30),(39,30)); s.C('C4',41,30,'0.02u'); s.wire((43,30),(47,30))
s.part('POT','PT1',47,16,3,True,value='250k',taper='linear',knob='Treble',order=3,set=4); s.wire((47,18),(47,24)); s.part('POT','PT2',47,26,3,True,value='250k',taper='audio',mid='15',knob='Bass',order=4,set=6); s.wire((49,26),(49,23),(47,23)); s.wire((47,28),(47,32)); s.R('R6',47,34,'10k',1); s.wire((47,36),(47,38)); s.gnd(47,38)
s.wire((49,16),(55,16),(55,18)); volume(s,'PT4',55,20,knob='Rhythm Volume',order=2,set=4); s.wire((55,16),(55,12),(57,12)); s.C('C5',59,12,'33p'); s.wire((61,12),(62,12),(62,20)); s.wire((57,20),(65,20))
stage(s,68,20,'V2A','B4',('R9','100k'),(('R','R7','1.6k'),('C','C9','22u'))); s.wire((68,16),(74,16)); s.C('C12',76,16,'0.047u'); s.wire((78,16),(88,16)); s.wire((81,13),(81,16)); s.net(81,13,'RH'); series(s,84,16,('SW','RY1A',lead)); s.R('R20',90,16,'470k'); s.wire((92,16),(95,16)); s.net(95,16,'X',1)
# Lead channel
s.dy=40
s.net(3,16,'P1',3); s.wire((3,16),(5,16)); s.C('C6',7,16,'0.047u'); s.wire((9,16),(14,16),(14,18)); volume(s,'PT5',14,20,knob='Lead Volume',order=5,set=6); s.wire((14,16),(14,12),(18,12)); s.C('C7',20,12,'500p'); s.wire((22,12),(26,12),(26,14))
s.part('POT','PT6',26,16,3,True,value='1M',taper='audio',mid='15',knob='Lead Tone',order=6,set=5); s.wire((28,16),(30,16),(30,20)); s.wire((16,20),(33,20)); s.wire((26,18),(26,22)); s.C('C8',26,24,'0.0047u',1); s.wire((26,26),(26,28)); s.gnd(26,28)
stage(s,36,20,'V1A','B4',('R10','100k'),(('R','R8','1.6k'),)); s.wire((36,16),(41,16)); s.R('R11',43,16,'51k'); s.wire((45,16),(47,16)); s.C('C13',49,16,'0.0033u'); s.wire((51,16),(61,16)); shunt(s,54,16,('R','R12','68k'))
s.wire((58,16),(58,18)); s.R('R13',58,20,'33k',1); s.wire((58,22),(58,34),(61,34)); s.C('C14',63,16,'500p'); s.wire((65,16),(67,16)); s.R('R14',69,16,'120k'); s.wire((71,16),(87,16)); s.wire((58,24),(61,24)); s.C('C15',63,24,'0.022u'); s.wire((65,24),(67,24)); s.R('R15',69,24,'120k'); s.wire((71,24),(73,24),(73,16)); shunt(s,77,16,('C','C17','200p'),('R','R16','1M'))
s.C('C16',63,34,'0.022u'); s.wire((65,34),(70,34)); s.part('POT','PT7',72,34,0,True,value='250k',taper='audio',mid='15',knob='Mid-Bite',order=7,set=8); s.wire((72,36),(72,38)); s.gnd(72,38); s.wire((74,34),(84,34)); s.C('C18',86,34,'8u'); s.wire((88,34),(94,34),(94,21),(90,21))
stage(s,90,16,'V2B','B4',('R18','100k'),(('R','R17','1.6k'),)); s.wire((90,12),(95,12)); s.C('C19',97,12,'0.047u'); s.wire((99,12),(116,12)); shunt(s,102,12,('R','R19','220k')); s.wire((106,9),(106,12)); s.net(106,9,'LD'); series(s,110,12,('SW','RY1B',rhythm)); s.C('C20',118,12,'0.0033u'); s.wire((120,12),(122,12)); s.R('R21',124,12,'470k'); s.wire((126,12),(129,12)); s.net(129,12,'X',1)
# reverb: each channel has its own way in
s.dy=80
for y,n,sw,k,c,cv,r,rv in ((16,'RH','RY2A',rhythm,'C21','500p','R30','270k'),(24,'LD','RY2B',lead,'C22','50p','R31','680k')): s.net(3,y,n,3); s.wire((3,y),(5,y)); s.part('SW',sw,7,y,**k); s.wire((9,y),(10,y)); s.C(c,12,y,cv); s.wire((14,y),(15,y)); s.R(r,17,y,rv); s.wire((19,y),(23,y))
s.wire((23,16),(23,24)); s.wire((23,20),(33,20)); shunt(s,27,20,('R','R32','1M')); s.part('TRIODE','V3',36,20,model='12AT7',par='2'); s.wire((36,23),(36,25),(40,25)); shunt(s,36,25,('R','R34','2.2k')); series(s,40,25,('C','C23','4.7u'),('R','R33','200'))
s.part('XFMR','T3',46,14,zp='22.8k',zs='8',lp='20',ll='100m',rp='1.2k',rs='0.8',cp='100p',watts='3.5',fsat='120'); s.wire((36,17),(36,16),(44,16)); s.wire((44,12),(41,12),(41,10)); s.net(41,10,'B3'); s.wire((48,12),(52,12),(52,13),(57,13)); s.wire((48,16),(52,16),(52,15),(57,15)); s.wire((52,16),(52,18)); s.gnd(52,18)
s.part('SPRING','RV1',60,14,zin='8',zout='2250',decay='2.2',gain='0.15'); s.wire((63,15),(65,15),(65,18)); s.gnd(65,18); s.wire((63,13),(68,13),(68,20),(73,20)); shunt(s,70,20,('R','R56','220k'))
stage(s,76,20,'V4B','B4',('R51','100k'),(('R','R50','1.6k'),('C','C25','0.1u'))); s.wire((76,16),(81,16)); s.C('C26',83,16,'0.047u'); s.wire((85,16),(87,16)); s.R('R52',89,16,'33k'); s.wire((91,16),(95,16),(95,18)); volume(s,'PT10',95,20,'25k',taper='linear',mid='50',knob='Reverb',order=8,set=3)
s.wire((97,20),(102,20)); stage(s,105,20,'V4A','B4',('R54','100k'),(('R','R53','1.6k'),)); s.wire((105,16),(110,16)); s.R('R55',112,16,'1M'); s.wire((114,16),(115,16)); s.C('C27',117,16,'0.0047u'); s.wire((119,16),(122,16)); s.net(122,16,'X',1)
# tremolo: a MOSFET oscillator that moves the output tubes' grids
s.dy=118
s.part('POT','PT16',6,14,3,True,value='1M',taper='reverse audio',mid='15',knob='Rate',order=10,set=5); s.wire((6,12),(6,10),(3,10),(3,12)); s.gnd(3,12); s.wire((6,16),(6,20),(7,20)); s.wire((8,14),(8,17),(6,17)); s.R('R60',9,20,'20k'); s.wire((11,20),(16,20)); s.C('C31',18,20,'0.022u'); s.wire((20,20),(21,20)); s.R('R61',23,20,'680k'); s.wire((25,20),(31,20)); shunt(s,28,20,('R','R62','470k')); s.C('C32',33,20,'0.022u'); s.wire((35,20),(42,20))
s.part('JFET','F1',44,20,model='IRF840'); s.wire((44,22),(44,24)); s.gnd(44,24); s.wire((44,14),(44,16)); s.wire((44,16),(44,18)); s.R('R64',44,12,'100k',1); s.wire((44,8),(44,10)); s.net(44,8,'B3'); s.wire((13,20),(13,16),(26,16)); s.C('C30',28,16,'0.047u'); s.wire((30,16),(62,16))
s.wire((54,16),(54,18)); s.R('R65',54,20,'1M',1); s.wire((54,22),(54,26)); s.R('R66',54,28,'20k',1); s.wire((54,30),(54,32)); s.gnd(54,32); s.wire((38,20),(38,28),(44,28)); s.R('R63',46,28,'2M'); s.wire((48,28),(50,28),(50,24),(54,24)); s.wire((54,24),(59,24)); series(s,59,24,('SW','RY3A',still))
s.C('C33',64,16,'0.33u'); s.wire((66,16),(80,16)); shunt(s,70,16,('C','C34','0.1u')); volume(s,'PT17',80,18,'250k',taper='linear',mid='50',knob='Depth',order=11,set=4); s.wire((82,18),(86,18)); s.net(86,18,'OSC',1); s.R('R68',75,12,'100k',1); s.wire((75,14),(75,16)); s.part('SW','RY3B',75,8,1,**trem); s.wire((75,4),(75,6)); s.net(75,4,'NEG')
s.wire((92,6),(92,8),(102,8)); s.net(92,6,'NEG'); series(s,92,8,('SW','RY3C',still),('R','R67','270k')); shunt(s,98,8,('C','C35','22u')); s.R('R90',104,8,'1M'); s.wire((106,8),(107,8)); s.part('D','D8',109,8,model='1N4007'); s.wire((111,8),(113,8)); s.net(113,8,'AC',1)
# paraphase inverter and output stage
s.dy=120
s.net(8,52,'X',3); s.wire((8,52),(19,52)); shunt(s,13,52,('R','R70','56k')); s.part('TRIODE','V5B',22,52,model='12AX7'); s.R('R72',22,40,'100k',1); s.wire((22,42),(22,49)); s.wire((22,38),(22,36),(42,36),(42,38)); s.net(32,36,'B4'); s.R('R73',42,40,'100k',1); s.wire((42,42),(42,59)); s.part('TRIODE','V5A',42,62,model='12AX7')
s.wire((22,44),(56,44)); s.wire((42,56),(56,56)); s.wire((30,44),(30,46)); s.C('C40',30,48,'0.01u',1); s.wire((30,50),(30,52)); s.R('R74',30,54,'470k',1); s.wire((30,56),(30,64)); s.wire((30,62),(39,62)); s.R('R75',30,66,'10k',1); s.wire((30,68),(30,70)); s.gnd(30,70); s.wire((22,55),(22,74),(42,74),(42,65)); shunt(s,32,74,('R','R71','820'))
grids(s,'0.1u',('C41','C42'),('R76','R77'),'OSC')
duo(s,(('V6','R78',None),('V7','R79',None)),'6V6GT','1.6k',None,dict(zp='6.6k',zs='8',lp='12',ll='18m',rp='250',rs='0.5',cp='450p',watts='20',fsat='65'),dict(re='6.4',le='0.6m',fs='95',qms='8',qes='1.1'),'28',cathode='K',screens='B3')
s.C('C44',104,46,'1000p',1); s.wire((104,38),(104,44)); s.wire((104,48),(104,55))
s.dy=152
winding_label(s); x=tube_psu(s,'345','61/3.26','GZ34','V8',(('C60','22u'),('C61','22u')),('L1','4','100')); x=dropper(s,x,'R87','5k','C62','22u','B3'); x=dropper(s,x,'R88','10k','C63','22u','B4')
x+=10; s.net(x,64,'K'); s.wire((x,64),(x,66),(x+4,66)); shunt(s,x,66,('R','R80','250'),('C','C43','22u'))
s.save('40 Tone King Imperial MK II.solder',OUT)
