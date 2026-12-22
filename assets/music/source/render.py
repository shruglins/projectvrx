"""Render the songs: sampled guitar/bass through an amp model, soundfont for the rest, 80s reverbs, mix."""
import warnings;warnings.filterwarnings('ignore')
import sys,os,glob,subprocess,re
from concurrent.futures import ThreadPoolExecutor
import numpy as np, mido
from scipy.io import wavfile
from scipy import signal as S
import pyloudnorm
import songs
SR=44100; W=sys.argv[2]; NPM=os.environ['SAMPLES']; SF=os.environ['SF2']
os.makedirs(W,exist_ok=True)
song={'1':songs.song1,'2':songs.song2}[sys.argv[1]]()
STEP=60/song.bpm/4; TAIL=4.0
LEN=int((song.bar*16*STEP+TAIL)*SR)
rng=np.random.default_rng(song.bpm)
db=lambda x:10**(x/20)

# ---------- MIDI ----------
GM={'rhythm':(1,29,'Rhythm guitars'),'lead':(2,30,'Lead guitar'),'harm':(3,30,'Harmony lead guitar'),'bass':(0,34,'Picked bass'),
    'organ':(4,18,'Rock organ'),'strings':(5,50,'Synth strings'),'saw':(6,81,'Saw lead'),'brass':(7,62,'Synth brass'),
    'poly':(8,90,'Polysynth arp'),'clean':(10,27,'Clean guitar'),'drums':(9,16,'Power drum kit')}
def mkmidi(path,only=None,filt=None,human=False):
    m=mido.MidiFile(ticks_per_beat=480);t=mido.MidiTrack();m.tracks.append(t)
    t.append(mido.MetaMessage('track_name',name=song.name,time=0));t.append(mido.MetaMessage('set_tempo',tempo=mido.bpm2tempo(song.bpm),time=0))
    t.append(mido.MetaMessage('time_signature',numerator=4,denominator=4,time=0));T=0
    for n,b,_ in song.sections:t.append(mido.MetaMessage('marker',text=n,time=b*1920-T));T=b*1920
    r=np.random.default_rng(5)
    for k,(ch,pr,nm) in GM.items():
        if (only and k!=only) or not song.t[k]:continue
        t=mido.MidiTrack();m.tracks.append(t);t.append(mido.MetaMessage('track_name',name=nm,time=0))
        t.append(mido.Message('program_change',channel=ch,program=pr,time=0));ev=[]
        by={}
        for st,l,n,v,a in song.t[k]:
            if filt and n not in filt:continue
            by.setdefault(n,{})[st]=(l,v)          # one hit per note per step
        for n,d in by.items():
            ks=sorted(d)
            for i,st in enumerate(ks):
                l,v=d[st];nx=ks[i+1] if i+1<len(ks) else 1e9
                j=int(r.normal(0,2.2)) if human and st>0 else 0
                a=max(0,int(round(st*120))+j);e=int(round(min(st+l,nx-.08)*120))
                ev+=[(a,1,n,min(127,max(1,int(v)))),(max(a+10,e),0,n,0)]
        ev.sort();T=0
        for x,on,n,v in ev:t.append(mido.Message('note_on' if on else 'note_off',channel=ch,note=n,velocity=v,time=x-T));T=x
    m.save(path)
mkmidi(W+'/song.mid')

# ---------- soundfont stems ----------
def fluid(name,only,filt=None):
    mid=f'{W}/{name}.mid';wav=f'{W}/{name}.wav';old=open(mid,'rb').read() if os.path.exists(mid) and os.path.exists(wav) else b''
    mkmidi(mid,only,filt,True)
    if old!=open(mid,'rb').read(): subprocess.run(['fluidsynth','-ni','-q','-R','0','-C','0','-g','0.5','-r',str(SR),'-O','float','-T','wav','-F',wav,SF,mid],check=True,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
    _,x=wavfile.read(wav);x=x.astype(np.float64).T
    y=np.zeros((2,LEN));n=min(LEN,x.shape[1]);y[:,:n]=x[:,:n];return y
jobs={'kick':('drums',{36}),'snare':('drums',{38}),'toms':('drums',{50,48,45,41}),'cym':('drums',{42,46,49,51,53,57})}
for k in('organ','strings','saw','brass','poly'):
    if song.t[k]:jobs[k]=(k,None)
with ThreadPoolExecutor(2) as ex: st=dict(zip(jobs,ex.map(lambda k:fluid(k,*jobs[k]),jobs)))

# ---------- sampled guitar / bass ----------
NN={'C':0,'Cs':1,'D':2,'Ds':3,'E':4,'F':5,'Fs':6,'G':7,'Gs':8,'A':9,'As':10,'B':11}
def loadset(p):
    out={}
    for f in glob.glob(f'{NPM}/{p}/package/*.wav'):
        a,o=re.match(r'([A-G]s?)(\d)',os.path.basename(f)).groups();n=NN[a]+12*(int(o)+1)
        _,x=wavfile.read(f);x=x.astype(np.float64);x/=np.abs(x).max()
        on=np.argmax(np.abs(x)>.04);x=x[max(0,on-40):on+int(6*SR)]
        # measure real pitch near nominal by harmonic-product on a long FFT
        seg=x[int(.12*SR):int(1.4*SR)];N=1<<19;X=np.abs(np.fft.rfft(seg*np.hanning(len(seg)),N));f0=440*2**((n-69)/12)
        c=np.linspace(-60,60,241);sc=np.zeros(241)
        for h in range(1,5):sc+=np.log(np.interp(f0*h*2**(c/1200),np.arange(len(X))*SR/N,X)+1e-9)
        cents=c[np.argmax(sc)]
        x/=np.sqrt(np.mean(x[:int(.5*SR)]**2))*4
        out[n]=(S.resample_poly(x,2,1),cents)
    return out
GTR=loadset('guitar-electric');BASS=loadset('bass-electric')
if sys.argv[1]=='1':print('sample tuning (cents):','gtr',{k:round(v[1]) for k,v in sorted(GTR.items())},'bass',{k:round(v[1]) for k,v in sorted(BASS.items())})
def voice(bank,note,dur,vel,art='',alt=0,detune=0.,tone=None,tau=None):
    ks=sorted(bank,key=lambda k:abs(k-note)+(.1 if k>note else 0));k=ks[alt] if abs(ks[alt]-note)<=4 else ks[0]
    x,c=bank[k];n=int((dur+.03)*SR);t=np.arange(n)/SR
    semi=np.full(n,note-k-c/100+detune/100)
    if 'b' in art: semi+=-2*(1-S.windows.hann(2*int(.13*SR))[:int(.13*SR)])[np.minimum(np.arange(n),int(.13*SR)-1)]*(np.arange(n)<int(.13*SR))
    if 'v' in art: semi+=.28*np.sin(2*np.pi*5.6*t)*np.clip((t-.18)/.25,0,1)
    pos=np.cumsum(2*2**(semi/12))-2;y=np.interp(pos,np.arange(len(x)),x,right=0)
    v=vel/110
    if tone:
        y=S.sosfilt(S.butter(2,tone*(.7+.5*v),'low',fs=SR,output='sos'),y)
    if tau:y*=np.exp(-t/tau)
    r=int(.025*SR);y[-r:]*=np.linspace(1,0,r)**2;y[:30]*=np.linspace(0,1,30)
    return y*v
def play(bank,tr,jit,det,altp=0.,mute=False):
    out=np.zeros(LEN);off={};L=sorted(song.t[tr])
    mono=tr in('lead','harm')
    for i,(s_,l,n,v,a) in enumerate(L):
        if s_ not in off:off[s_]=max(-.012,min(.012,rng.normal(0,jit))) if s_>0 else 0
        dur=l*STEP
        if mono and i+1<len(L) and abs(L[i+1][0]-(s_+l))<.01:dur+=.012      # legato
        m=a=='m'
        y=voice(bank,n,dur,v*rng.uniform(.93,1.05),a if not m else '',int(rng.random()<altp),det+rng.normal(0,2),
                1500 if m else (2600 if bank is BASS else None),.10 if m else None)
        if m:y*=1.5
        p=max(0,int((s_*STEP+off[s_])*SR));e=min(LEN,p+len(y));out[p:e]+=y[:e-p]
    return out
def bq(x,f,g,q=.8):    # peaking eq
    A=10**(g/40);w=2*np.pi*f/SR;al=np.sin(w)/2/q;c=np.cos(w)
    b=np.array([1+al*A,-2*c,1-al*A]);a=np.array([1+al/A,-2*c,1-al/A]);return S.lfilter(b/a[0],a/a[0],x)
hp=lambda x,f,o=2:S.sosfilt(S.butter(o,f,'high',fs=SR,output='sos'),x)
lp=lambda x,f,o=2:S.sosfilt(S.butter(o,f,'low',fs=SR,output='sos'),x)
def amp(x,gain,bright=0.):
    x=hp(x,110);x=bq(x,850,6,.6);x=lp(x,7000)
    u=S.resample_poly(x,4,1)
    u=np.tanh(gain*u+.25)-np.tanh(.25)
    sos=S.butter(1,120,'high',fs=4*SR,output='sos');u=S.sosfilt(sos,u);u=np.tanh(2.2*u)
    x=S.resample_poly(u,1,4)[:LEN]
    x=hp(x,85);x=bq(x,130,2.5);x=bq(x,420,-3);x=bq(x,2600,4+bright,.9);return lp(x,4900,4)   # 4x12-ish cabinet
st['gtrL']=np.stack([amp(play(GTR,'rhythm',.004,-3),7),np.zeros(LEN)])
st['gtrR']=np.stack([np.zeros(LEN),amp(play(GTR,'rhythm',.004,4,.8),6,1)])
st['rhythm']=st.pop('gtrL')+st.pop('gtrR')
st['rhythm']=np.stack([st['rhythm'][0]+.15*st['rhythm'][1],st['rhythm'][1]+.15*st['rhythm'][0]])
ld=amp(play(GTR,'lead',.003,0),14,1);st['lead']=np.stack([ld,ld])
if song.t['harm']:
    h=amp(play(GTR,'harm',.004,3),13);st['harm']=np.stack([.55*h,h])
def chorus(x,ms=9,depth=2.2,rate=.7,mix=.5):
    t=np.arange(LEN)/SR;o=[]
    for ch,ph in((0,0),(1,np.pi/2)):
        d=(ms+depth*np.sin(2*np.pi*rate*t+ph))*SR/1000;o.append((1-mix)*x[ch]+mix*np.interp(np.arange(LEN)-d,np.arange(LEN),x[ch]))
    return np.stack(o)
if song.t['clean']:
    c=hp(play(GTR,'clean',.003,0),150);c=np.tanh(1.5*c);st['clean']=chorus(np.stack([c,c]),mix=.5)
b=play(BASS,'bass',.003,0);b=hp(b,38);b=np.tanh(1.6*b)*.8+.35*hp(np.tanh(6*bq(b,900,5)),500);b=lp(b,4500);st['bass']=np.stack([b,b])
for k in('strings','poly','organ','brass'):
    if k in st:st[k]=chorus(st[k],mix=.4 if k!='brass' else .25)

# ---------- 80s spaces ----------
def noise(n):return rng.standard_normal((2,n))
def plate(rt,pre,lo=250,hi=8500):
    n=int(rt*1.2*SR);t=np.arange(n)/SR;x=noise(n)
    y=np.zeros_like(x)
    for f1,f2,m in((lo,900,1.0),(900,3500,.9),(3500,hi,.55)):   # highs die first
        y+=S.sosfilt(S.butter(2,(f1,f2),'band',fs=SR,output='sos'),x)*10**(-3*t/(rt*m))
    y*=1-np.exp(-t/.004);y=np.concatenate([np.zeros((2,int(pre*SR))),y],1);return y/np.sqrt((y**2).sum()/2)
def gated(ms):                                                   # dense, flat, then cut dead
    n=int(ms/1000*SR);x=S.sosfilt(S.butter(2,(180,9000),'band',fs=SR,output='sos'),noise(n));t=np.linspace(0,1,n)
    e=np.interp(t,[0,.02,.85,1],[0,1,.75,0]);x*=e;return x/np.sqrt((x**2).sum()/2)
conv=lambda x,ir:np.stack([S.fftconvolve(x[i],ir[i])[:LEN] for i in(0,1)])
def delay(x,steps,fb,n=5):
    o=np.zeros_like(x);d=int(steps*STEP*SR);m=x.mean(0)
    for i in range(1,n+1):
        m=lp(m,3800,1)
        if i*d<LEN:o[i%2,i*d:]+=m[:LEN-i*d]*fb**(i-1);o[1-i%2,i*d:]+=.25*m[:LEN-i*d]*fb**(i-1)
    return o
def level(x,target):    # RMS over the parts where the stem actually plays
    e=np.sqrt(S.fftconvolve((x**2).mean(0),np.ones(4410)/4410,'same').clip(0));a=e>e.max()*.1
    return x*db(target)/np.sqrt((x[:,a]**2).mean())
LV={'kick':-15,'snare':-15.5,'toms':-15,'cym':-28,'bass':-19,'rhythm':-19,'lead':-21,'harm':-24,'organ':-27,'strings':-29,'saw':-29,'brass':-26,'poly':-31,'clean':-22}
st['kick']=bq(bq(bq(st['kick'],70,2),300,-4),3500,12,.7);st['snare']=bq(bq(st['snare'],200,4),4000,2);st['toms']=bq(st['toms'],110,3)
for k in('organ','strings','saw','brass','poly','clean'):
    if k in st:st[k]=hp(st[k],180)
st={k:level(v,LV[k]) for k,v in st.items()}
send=lambda d:sum(st[k]*g for k,g in d.items() if k in st)
wet_g=conv(send({'snare':.75,'toms':.7,'kick':.12}),gated(260))
wet_p=conv(send({'snare':.30,'toms':.22,'cym':.25,'lead':.34,'harm':.4,'rhythm':.10,'organ':.35,'brass':.45,'saw':.4,'clean':.5,'poly':.35}),plate(2.0,.028))
wet_h=conv(send({'strings':.6,'brass':.2,'lead':.12,'clean':.3}),plate(3.0,.045,200,6000))
wet_d=delay(send({'lead':.30,'harm':.2,'saw':.25}),6,.42);wet_d+=.4*conv(wet_d,plate(1.6,.02))
dry=sum(st.values());mix=dry+wet_g+hp(wet_p,220)+hp(wet_h,220)+wet_d
rms=lambda x:20*np.log10(np.sqrt((x**2).mean())+1e-12)
print(song.name,'dry %.1f gated %.1f plate %.1f hall %.1f delay %.1f dB'%tuple(map(rms,(dry,wet_g,wet_p,wet_h,wet_d))))

# ---------- master ----------
mix=hp(mix,30)
env=np.sqrt(S.sosfilt(S.butter(1,6,'low',fs=SR,output='sos'),(mix**2).mean(0)).clip(1e-9));thr=np.percentile(env,60)
mix*=np.minimum(1,(thr/env)**.35)                              # gentle bus compression
fade=int(1.5*SR);mix[:,-fade:]*=np.linspace(1,0,fade)**1.5
def limit(x,ceil):
    u=np.abs(S.resample_poly(x,4,1,axis=1)).max(0).reshape(-1,4).max(1)[:LEN];g=np.minimum(1,ceil/np.maximum(u,1e-9))
    from scipy.ndimage import minimum_filter1d,uniform_filter1d
    return x*uniform_filter1d(minimum_filter1d(g,441),441)
M=pyloudnorm.Meter(SR)
for _ in range(4): mix=limit(mix*db(-14-M.integrated_loudness(mix.T)),db(-1.5))
d=(rng.random(mix.shape)-rng.random(mix.shape))/32768
wavfile.write(W+'/song.wav',SR,(np.clip(mix+d,-1,1)*32767).astype(np.int16).T)
np.savez(W+'/stems.npz',**{k:v[:,::1].astype(np.float32) for k,v in st.items()})
