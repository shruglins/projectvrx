"""Two original race songs as plain note data.  Times are in 16th-note steps."""
import random

# chord name -> (guitar power-chord root, pad/organ voicing)
CH = {
 'Dm':(38,(62,65,69)),'F':(41,(60,65,69)),'G5':(43,(62,67,70)),'Gm':(43,(62,67,70)),
 'C':(36+12,(60,64,67)),'Clow':(36,(60,64,67)),'Bb':(46,(58,62,65)),'A':(45,(61,64,69)),
 'Em':(40,(59,64,67)),'G':(43,(59,62,67)),'Am':(45,(60,64,69)),'AM':(45,(61,64,69)),
 'D':(38+12,(62,66,69)),'Dlow':(38,(62,66,69)),'B':(47,(59,63,66)),'Cg':(48,(60,64,67)),
}

class Song:
    def __init__(s,name,bpm,seed):
        s.name=name;s.bpm=bpm;s.bar=0;s.rng=random.Random(seed)
        # tracks: (step,len,note,vel,art)
        s.t={k:[] for k in('rhythm','lead','harm','bass','organ','strings','saw','brass','poly','clean','drums')}
        s.sections=[]
    def add(s,tr,bar,step,ln,note,vel=100,art=''):
        s.t[tr].append((bar*16+step,ln,note,vel,art))
    def line(s,tr,bar,notes,vel=104,tr_=0):
        for n in notes: s.add(tr,bar,n[0],n[1],n[2]+tr_,vel,n[3] if len(n)>3 else '')
    def power(s,bar,step,ln,ch,vel=108):
        r=CH[ch][0]
        for i,iv in enumerate((0,7,12)): s.add('rhythm',bar,step,ln,r+iv,vel-4*i,'c')
    def mute(s,bar,step,ln,root,vel=88):
        s.add('rhythm',bar,step,ln,root,vel,'m');s.add('rhythm',bar,step,ln,root+7,vel-12,'m')
    def chordv(s,tr,bar,step,ln,ch,vel=90,oct=0):
        for n in CH[ch][1]: s.add(tr,bar,step,ln,n+12*oct,vel)
    def bassn(s,bar,step,ln,ch_or_note,vel=104):
        n=ch_or_note if isinstance(ch_or_note,int) else CH[ch_or_note][0]
        while n>39: n-=12
        while n<28: n+=12
        s.add('bass',bar,step,ln,n,vel)
    def dr(self,bar,**k):
        for name,steps in k.items():
            note,v={'k':(36,116),'s':(38,118),'g':(38,48),'h':(42,78),'o':(46,82),'r':(53,72),'R':(51,84),'c':(49,108),'C':(57,106),
                    't1':(50,112),'t2':(48,112),'t3':(45,114),'t4':(41,118)}[name]
            for st in steps:
                a=v+(6 if st%4==0 and name in'hrR' else 0); self.add("drums",bar,st,1,note,min(127,a+self.rng.randint(-5,5)))
    def fill(s,bar,kind):
        if kind==0: s.dr(bar,k=(0,8),s=(4,8,9),t1=(10,11),t2=(12,13),t3=(14,),t4=(15,),h=(0,2,4,6))
        if kind==1: s.dr(bar,k=(0,6,8,14),s=(4,10,11,12),h=(0,2,4,6,8),t2=(13,),t4=(14,15))
        if kind==2:   # snare roll, crescendo
            s.dr(bar,k=(0,4,8,12))
            for st in(0,2,4,6,8,9,10,11,12,13,14,15): s.add('drums',bar,st,1,38,62+int(st*3.7)+(6 if st%4==0 else 0))
        if kind==3: s.dr(bar,k=(0,),t1=(4,5,6),t2=(7,8,9),t3=(10,11,12),t4=(13,14,15),s=(0,))
    def section(s,name,n):
        s.sections.append((name,s.bar,n));b=s.bar;s.bar+=n;return b

def song1():
    s=Song('Cliff Road Charge',110,11)
    H8=tuple(range(0,16,2))
    def riff(b,end=False,bass=True):
        D=38
        A=[('c',0,3,'Dm'),('m',3),('m',4),('m',5),('c',6,2,'F'),('m',8),('m',9),('c',10,3,'G5'),('m',13),('c',14,2,'F')]
        B=[('m',0),('m',1),('c',2,3,'Clow'),('m',5),('m',6),('m',7),('c',8,3,'Bb'),('m',11),('c',12,4,'Clow')]
        for bar,p in((b,A),(b+1,B)):
            for x in p:
                if x[0]=='c':
                    s.power(bar,x[1],x[2]-.25,x[3])
                    if bass:s.bassn(bar,x[1],x[2]-.2,x[3])
                else:
                    s.mute(bar,x[1],.9,D)
                    if bass:s.bassn(bar,x[1],.85,D,96)
    def run(b):   # unison blues-scale run closing a four-bar phrase
        for st,n in zip((0,1,2,3,4,6,7,8,9,10,12,14),(50,53,55,56,55,53,50,48,50,48,45,48)):
            s.add('rhythm',b,st,.95 if st not in(4,10,12,14) else 1.8,n,106,'c')
            s.bassn(b,st,.9 if st not in(4,10,12,14) else 1.7,n-12)
    def organ(b):
        for bar,h in((b,((6,1.5,'F'),(10,2,'Gm'),(14,1.6,'F'))),(b+1,((2,2,'C'),(8,2,'Bb'),(12,3.5,'C')))):
            for st,l,c in h:
                s.chordv('organ',bar,st,l,c,96,1)
                s.chordv('brass',bar,st,l*.8,c,78)
    def groove(b,n,cym='h',crash=True):
        for i in range(n):
            k=(0,3,6,10) if i%2==0 else (0,2,7,8,11)
            s.dr(b+i,k=k,s=(4,12),g=(9,) if i%2 else (15,),**{cym:H8})
            if crash and i==0:s.dr(b,c=(0,))
    def push(b,chs,n16=True):  # chugged changes, each chord anticipated by an 8th
        for i,c in enumerate(chs):
            st=0 if i==0 else -2
            s.power(b+i,st,(3 if i==0 else 5)-.3,c)
            for x in(3,4,5,8,9,10,11): s.mute(b+i,x,.9,CH[c][0])
            s.power(b+i,6,1.7,c,104); s.power(b+i,12,1.7,c,104)
            s.bassn(b+i,st,(2 if i==0 else 4)-.1,c)
            for x in(2,3,4,5,6,7,8,9,10,11,12,13): s.bassn(b+i,x,.88,c,100 if x%4 else 110)
    CHOR=[[(0,3,69),(3,3,74),(6,2,76),(8,6,77,'v'),(14,2,76)],
          [(0,6,74,'v'),(6,2,72),(8,3,70),(11,3,72),(14,2,74)],
          [(0,6,72,'v'),(6,2,69),(8,6,72,'v'),(14,2,77)],
          [(0,6,76,'v'),(6,2,79),(8,4,76),(12,2,74),(14,2,72)],
          [(0,3,74),(3,3,79),(6,2,81),(8,6,82,'v'),(14,2,81)],
          [(0,3,79),(3,3,77),(6,4,74,'v'),(10,2,77),(12,2,79),(14,2,81)],
          [(0,8,79,'v'),(8,3,81),(11,3,79),(14,2,76)],
          [(0,4,76),(4,4,73),(8,4,76),(12,4,81,'v')]]
    HARM=[[(0,3,65),(3,3,69),(6,2,72),(8,6,74,'v'),(14,2,72)],
          [(0,6,70,'v'),(6,2,69),(8,3,65),(11,3,69),(14,2,70)],
          [(0,6,69,'v'),(6,2,65),(8,6,69,'v'),(14,2,72)],
          [(0,6,72,'v'),(6,2,76),(8,4,72),(12,2,71),(14,2,67)],
          [(0,3,70),(3,3,74),(6,2,77),(8,6,79,'v'),(14,2,77)],
          [(0,3,74),(3,3,74),(6,4,70,'v'),(10,2,74),(12,2,74),(14,2,77)],
          [(0,8,76,'v'),(8,3,77),(11,3,76),(14,2,72)],
          [(0,4,73),(4,4,69),(8,4,73),(12,4,76,'v')]]
    CC=('Dm','Bb','F','Clow','Gm','Bb','Clow','A')
    def chorus(b,last=False):
        push(b,CC)
        for i,c in enumerate(CC):
            s.chordv('organ',b+i,0 if i==0 else -2,15,c,74,1)
            s.chordv('strings',b+i,0,15.5,c,78)
            s.line('lead',b+i,CHOR[i],110); s.line('saw',b+i,CHOR[i],88)
            if last: s.line('harm',b+i,HARM[i],100)
            k=(0,3,6,8,14) if i<7 else (0,)
            if i<7: s.dr(b+i,k=k,s=(4,12),r=H8,g=(7,))
            if i in(0,4): s.dr(b+i,c=(0,))
        s.fill(b+7,1 if last else 0)
    # --- form
    b=s.section('Intro',4)
    riff(b,bass=False);riff(b+2)
    s.dr(b,c=(0,),k=(0,),h=(4,8,12));s.dr(b+1,k=(2,8,12),h=(0,4),o=(12,))
    s.dr(b+2,c=(0,),k=(0,6,10,14),h=H8);s.fill(b+3,3)
    b=s.section('Riff A',8)
    riff(b);riff(b+2);organ(b);organ(b+2);riff(b+4);organ(b+4);riff(b+6);
    groove(b,8,'h')
    # last bar of the phrase: swap riff bar for the unison run
    def cutbar(bar):
        for k in('rhythm','bass','organ','brass','drums'):
            s.t[k]=[n for n in s.t[k] if not(bar*16<=n[0]<bar*16+16)]
    cutbar(b+7);run(b+7);s.fill(b+7,1)
    s.line('lead',b+3,[(4,2,81),(6,1,79),(7,1,77),(8,2,79),(10,1,77),(11,1,74),(12,4,74,'bv')])
    s.line('lead',b+5,[(0,2,69),(2,2,72),(4,2,74),(6,2,77),(8,3,79,'b'),(11,1,77),(12,4,74,'v')])
    b=s.section('Climb',4)
    for i,c in enumerate(('Gm','A','Bb','Clow')):
        for x in range(0,16,2):
            (s.power(b+i,x,1.8,c) if x in(0,6,12) else s.mute(b+i,x,1.4,CH[c][0]))
            s.bassn(b+i,x,.9,c);s.bassn(b+i,x+1,.85,c,92)
        s.chordv('strings',b+i,0,15.8,c,88,1);s.chordv('organ',b+i,0,15.5,c,70)
        s.line('brass',b+i,[(0,6,(74,76,77,79)[i]),(6,6,(70,73,74,76)[i]),(12,4,(74,76,77,79)[i])],92)
        s.dr(b+i,k=(0,4,8,12),s=(4,12),t4=(2,6,10) if i<3 else (),t3=(14,) if i<3 else (),c=(0,) if i==0 else ())
    cut=b+3;s.t['drums']=[n for n in s.t['drums'] if n[0]<cut*16];s.fill(cut,2)
    b=s.section('Chorus 1',8);chorus(b)
    b=s.section('Riff B',4)
    riff(b);organ(b);riff(b+2);groove(b,4,'R');cutbar(b+3);run(b+3);s.fill(b+3,0)
    s.line('organ',b+2,[(2,1,81),(3,1,84),(4,2,86),(6,1,84),(7,1,81),(8,2,84),(10,1,81),(11,1,79),(12,3,81)],98)
    b=s.section('Guitar solo',8)
    SC=('Dm','Dm','Bb','Clow','Dm','Dm','Gm','A');push(b,SC)
    for i,c in enumerate(SC):
        s.chordv('strings',b+i,0,15.5,c,72);s.chordv('organ',b+i,6,1.5,c,80,1);s.chordv('organ',b+i,12,1.5,c,80,1)
        if i<7:s.dr(b+i,k=(0,3,6,10) if i%2==0 else(0,2,7,10),s=(4,12),R=H8,c=(0,) if i in(0,4) else (),g=(9,))
    s.fill(b+7,3)
    q=lambda ns:[(i,1,n) for i,n in enumerate(ns)]
    SOLO=[[(0,5,81,'bv'),(5,1,77),(6,2,74),(8,2,77),(10,2,79),(12,4,81,'v')],
     q((84,81,79,77,79,77,74,72))+[(8,3,74,'b'),(11,1,69),(12,4,74,'v')],
     [(0,2,70),(2,2,74),(4,2,77),(6,2,82),(8,6,81,'v'),(14,2,77)],
     [(0,3,79,'b'),(3,1,76),(4,2,72),(6,2,76),(8,1,79),(9,1,81),(10,1,84),(11,1,81),(12,4,79,'v')],
     q((86,84,81,84,81,79,81,79,77,79,77,74,77,74,72,74)),
     [(0,4,69,'bv'),(4,2,72),(6,2,74),(8,1,77),(9,1,79),(10,1,80),(11,1,81),(12,4,84,'bv')],
     [(0,6,86,'bv'),(6,2,82),(8,2,79),(10,2,82),(12,2,81),(14,2,79)],
     q((76,73,76,79,76,79,82,79))+[(8,8,81,'bv')]]
    for i,l in enumerate(SOLO):s.line('lead',b+i,l,112)
    b=s.section('Chorus 2',8);chorus(b,True)
    b=s.section('Ending',3)
    riff(b);organ(b);groove(b,2,'R');cutbar(b+1);run(b+1);s.fill(b+1,1)
    b+=2
    s.power(b,0,15,'Dm',118);s.bassn(b,0,15,38,116);s.chordv('organ',b,0,14,'Dm',96,1);s.chordv('strings',b,0,15,'Dm',92)
    s.line('lead',b,[(0,15,86,'bv')],112);s.dr(b,k=(0,),c=(0,),C=(0,),s=(0,))
    return s

def song2():
    s=Song('Midnight Headland',128,22)
    H8=tuple(range(0,16,2));E=40
    q=lambda ns:[(i,1,n) for i,n in enumerate(ns)]
    def riff(b,chords=(('G',8),('AM',11)),tail=((14,None),(15,None))):
        for x in(0,2,3,4,6,7): s.mute(b,x,.9 if x%4 else 1.6,E,96 if x%4==0 else 86);s.bassn(b,x,.9 if x%4 else 1.6,E)
        for c,x in chords: s.power(b,x,2.7,c);s.bassn(b,x,2.7,c)
        for x,c in tail:
            if c: s.power(b,x,1.7,c);s.bassn(b,x,1.7,c)
            else: s.mute(b,x,.9,E);s.bassn(b,x,.9,E)
    def riff2(b):
        riff(b);riff(b+1,(('Dlow',8),('B',11)),((14,'Dlow'),))
    def arp(b,c,vel=74,tr='poly'):
        a,m,h=CH[c][1]
        for i,n in enumerate((h+12,m+12,a+12,m+12)*4): s.add(tr,b,i,.8,n,vel+(12 if i%4==0 else 0))
    def gallop(b,c):
        r=CH[c][0]
        s.power(b,0,1.9,c)
        for x in(2,3,6,7,10,11,14,15): s.mute(b,x,.9,r)
        for x in(4,8,12): s.power(b,x,1.7,c,100)
        for x in(0,2,3,4,6,7,8,10,11,12,14,15): s.bassn(b,x,1.7 if x%4==0 else .88,c,110 if x%4==0 else 96)
    def beat(b,n,cym='h',kind=0,crash=True):
        for i in range(n):
            k=((0,6,8,14),(0,3,8,10)) if kind==0 else ((0,2,3,8,10,11),(0,2,6,8,11,14))
            s.dr(b+i,k=k[i%2],s=(4,12),**{cym:H8});
            if crash and i%4==0:s.dr(b+i,c=(0,))
    def cutdr(bar): s.t['drums']=[n for n in s.t['drums'] if not(bar*16<=n[0]<bar*16+16)]
    CC=('Clow','Dlow','G','Em','Clow','Dlow','Em','B')
    M=[[(0,3,76),(3,3,79),(6,2,76),(8,6,79,'v'),(14,2,78)],
       [(0,6,78,'v'),(6,2,74),(8,6,81,'v'),(14,2,79)],
       [(0,6,83,'v'),(6,2,81),(8,4,79),(12,4,74)],
       [(0,11,76,'v'),(12,2,79),(14,2,81)],
       [(0,3,79),(3,3,76),(6,2,79),(8,6,84,'v'),(14,2,83)],
       [(0,6,81,'v'),(6,2,78),(8,4,81),(12,4,86,'v')],
       [(0,6,83,'v'),(6,2,79),(8,4,76),(12,2,79),(14,2,78)],
       [(0,4,78),(4,4,75),(8,4,71),(12,2,75),(14,2,78)]]
    H=[[(0,3,72),(3,3,76),(6,2,72),(8,6,76,'v'),(14,2,74)],
       [(0,6,74,'v'),(6,2,69),(8,6,78,'v'),(14,2,76)],
       [(0,6,79,'v'),(6,2,78),(8,4,74),(12,4,71)],
       [(0,11,71,'v'),(12,2,76),(14,2,78)],
       [(0,3,76),(3,3,72),(6,2,76),(8,6,79,'v'),(14,2,79)],
       [(0,6,78,'v'),(6,2,74),(8,4,78),(12,4,81,'v')],
       [(0,6,79,'v'),(6,2,76),(8,4,71),(12,2,76),(14,2,74)],
       [(0,4,75),(4,4,71),(8,4,66),(12,2,71),(14,2,75)]]
    def chorus(b,last=False):
        for i,c in enumerate(CC):
            gallop(b+i,c);s.chordv('strings',b+i,0,15.6,c,84);arp(b+i,c,66)
            s.line('lead',b+i,M[i],110);s.line('brass',b+i,M[i],92,-12);s.line('saw',b+i,M[i],84)
            if last:s.line('harm',b+i,H[i],102)
        beat(b,8,'r',1);cutdr(b+7);s.fill(b+7,0)
    b=s.section('Fanfare',4)
    for i,h in enumerate((((0,6,'Em'),(6,9,'D')),((0,6,'Cg'),(6,9,'D')),((0,6,'Em'),(6,9,'G')),((0,6,'Am'),(6,4,'Cg'),(10,6,'B')))):
        for st,l,c in h:
            s.chordv('brass',b+i,st,l-.4,c,104);s.chordv('strings',b+i,st,l-.1,c,80,1)
            if i>=2:s.power(b+i,st,l-.4,c)
        for x in range(0,16,2):s.bassn(b+i,x,1.6,E if i<3 else h[min(2,x//5)][2],96)
        for x in(2,3,6,7,10,11,14,15):
            if i<2:s.mute(b+i,x,.9,E,80)
        s.dr(b+i,k=(0,4,8,12),c=(0,) if i in(0,2) else (),h=H8 if i>1 else(),t4=(6,) if i<2 else (),t3=(14,15) if i==1 else())
    cutdr(b+3);s.fill(b+3,2)
    b=s.section('Riff A',8)
    for i in range(0,8,2):riff2(b+i)
    for i in range(8):arp(b+i,'Em',70)
    for i in(2,6):
        s.chordv('brass',b+i,8,2.5,'G',90);s.chordv('brass',b+i,11,2.5,'AM',90)
        s.chordv('brass',b+i+1,8,2.5,'D',90);s.chordv('brass',b+i+1,11,2.5,'B',90)
    beat(b,8,'h');cutdr(b+7);s.fill(b+7,1)
    s.line('lead',b+4,[(0,3,83,'bv'),(3,1,81),(4,2,79),(6,2,76),(8,3,79),(11,5,81,'v')],100)
    s.line('lead',b+5,[(0,2,79),(2,1,76),(3,1,74),(4,4,76,'v')],100)
    b=s.section('Verse',8)
    VC=('Em','Em','G','AM','Em','Em','Clow','B')
    V=[[(2,2,71),(4,2,74),(6,4,76,'v'),(10,2,74),(12,4,76,'v')],[(0,3,79),(3,3,76),(6,2,74),(8,6,71,'v')],
       [(2,2,71),(4,2,74),(6,4,79,'v'),(10,2,78),(12,4,74)],[(0,3,76),(3,3,73),(6,2,69),(8,7,76,'v')],
       [(2,2,76),(4,2,79),(6,4,81,'v'),(10,2,79),(12,4,81,'v')],[(0,3,83),(3,3,81),(6,2,79),(8,6,76,'v')],
       [(0,4,79,'v'),(4,4,76),(8,4,72),(12,4,76)],[(0,6,78,'v'),(6,2,75),(8,8,71,'v')]]
    for i,c in enumerate(VC):
        r=CH[c][0];s.power(b+i,0,3,c)
        for x in(4,6,8,10,12,14):s.mute(b+i,x,1.5,r,90)
        for x in range(0,16,2):s.bassn(b+i,x,1.7,c)
        s.chordv('strings',b+i,0,15.6,c,70);s.line('lead',b+i,V[i],106)
        s.chordv('organ',b+i,6,1.4,c,74);s.chordv('organ',b+i,14,1.4,c,74)
    beat(b,8,'h');cutdr(b+7);s.fill(b+7,2)
    b=s.section('Chorus 1',8);chorus(b)
    b=s.section('Riff B',4);riff2(b);riff2(b+2);beat(b,4,'R')
    for i in range(4):arp(b+i,'Em',78)
    s.line('brass',b,[(8,3,79),(11,5,81)],96);s.line('brass',b+1,[(8,3,78),(11,3,75),(14,2,78)],96)
    s.line('brass',b+2,[(8,3,79),(11,5,81)],96);s.line('brass',b+3,[(8,3,78),(11,3,75),(14,2,78)],96)
    b=s.section('Break',4)
    for i,c in enumerate(('Am','Cg','D','B')):
        s.chordv('strings',b+i,0,15.9,c,92);s.chordv('strings',b+i,0,15.9,c,70,1);arp(b+i,c,92,'clean')
        s.bassn(b+i,0,7,c);s.bassn(b+i,8,3,c,90);s.bassn(b+i,14,1.8,c,90)
        s.dr(b+i,k=(0,10),s=(8,),h=(0,4,8,12),t2=(12,) if i in(1,) else(),t3=(13,) if i==1 else(),t4=(14,15) if i==1 else(),c=(0,) if i==0 else())
    cutdr(b+3);s.fill(b+3,3);s.power(b+3,0,15.5,'B',96)
    b=s.section('Guitar solo',8)
    SC=('Em','Em','Clow','Dlow','Em','Em','Clow','B')
    SOLO=[[(0,6,83,'bv'),(6,2,79),(8,2,76),(10,2,79),(12,2,81),(14,2,79)],
      [(0,3,76,'v'),(3,1,74),(4,2,71),(6,2,74),(8,8,76,'bv')],
      q((72,76,79,76,72,76,79,84,79,76,79,84,88,84,79,76)),
      q((74,78,81,78,74,78,81,86,81,78,81,86))+[(12,4,90,'v')],
      [(0,4,88,'bv'),(4,2,86),(6,2,83)]+[(8+i,1,n) for i,n in enumerate((86,83,81,79,81,79,76,74))],
      [(0,3,76,'b'),(3,3,79),(6,2,81),(8,2,82),(10,6,83,'v')],
      [(0,3,84,'v'),(3,3,83),(6,2,79),(8,3,76),(11,3,79),(14,2,83)],
      [(0,2,83),(2,2,87),(4,2,90),(6,2,87),(8,8,83,'bv')]]
    for i,c in enumerate(SC):gallop(b+i,c);s.line('lead',b+i,SOLO[i],112);s.chordv('strings',b+i,0,15.6,c,72)
    beat(b,8,'R',1);cutdr(b+7);s.fill(b+7,0)
    b=s.section('Chorus 2',8);chorus(b,True)
    b=s.section('Ending',3);riff2(b);beat(b,1,'R');s.fill(b+1,1)
    for i in(0,1):arp(b+i,'Em',78)
    b+=2
    s.power(b,0,15,'Em',118);s.bassn(b,0,15,E,116);s.chordv('strings',b,0,15,'Em',96);s.chordv('brass',b,0,8,'Em',100)
    s.line('lead',b,[(0,15,88,'bv')],112);s.dr(b,k=(0,),c=(0,),C=(0,),s=(0,))
    return s
