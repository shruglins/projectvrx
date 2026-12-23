#!/usr/bin/env python3
"""Large scenery of the asphalt circuits (D-SCN-1): writes
engine/world/props_<circuit>.c and .h. Edit this script, not those files.

    python3 tools/gen_props.py <track_geom>

<track_geom> is the program built from tools/track_geom.c (see its top): it
says where the engine puts the road, the barrier posts and the trees. Needs
Pillow, to find the trees that stand where something is built.

    python3 tools/gen_props.py <track_geom> palette

prints the colours below as they stand in vrx_palette.h and .c."""
import json,math,os,random,subprocess,sys
from PIL import Image,ImageDraw,ImageFilter
L=(-0.5,0.75,-0.43);k=math.sqrt(sum(a*a for a in L));L=tuple(a/k for a in L)
C=dict(wall=(150,150,145),roof=(70,80,100),fascia=(224,226,226),steel=(110,115,125),seatR=(190,55,50),seatB=(45,85,170),seatY=(225,185,60),seatW=(215,215,210),lamp=(255,250,215),board=(30,32,40),boardT=(236,188,64),
 rock=(150,138,120),rockdark=(128,118,106),moss=(98,122,72),hill=(70,112,62),peak=(140,134,128),dark=(74,68,62),cream=(228,214,184),brick=(160,84,66),white=(228,228,222),blue=(132,158,180),slate=(84,88,98),tile=(150,70,50),brown=(112,76,52),barn=(150,42,36),glass=(58,76,98),door=(84,54,38),metal=(172,178,184),green=(74,110,86),awnR=(196,62,52),awnG=(70,120,90),awnY=(222,170,70))
import re
def cname(k):return re.sub(r'(?<=[a-z])(?=[A-Z])','_',k).upper()
def sub(a,b):return[a[i]-b[i] for i in range(3)]
def cross(a,b):return[a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]]
def dot(a,b):return sum(x*y for x,y in zip(a,b))
class Scene:
    def __init__(s,cid):
        s.g=json.loads(subprocess.check_output([sys.argv[1],str(cid)]));s.cid=cid;s.items=[];s.rp=[]
    def item(s,name,lod=60,kind='BLOCK',front=(0,1),at=None):
        """front: unit x, z out of the front (WALL), along the road (TUNNEL);
        at: centre of the road (TUNNEL)"""
        l=math.hypot(*front);s.k=0
        s.cur=dict(name=name,lod=lod,kind=kind,front=(front[0]/l,front[1]/l),at=at,q=[]);s.items.append(s.cur);return s.cur
    def quad(s,p,col,out=None,lod=2,two=0,flat=False):
        """p: 4 points; out: an outward direction or a point inside ('in',pt)"""
        p=[list(map(float,a)) for a in p]
        n=cross(sub(p[2],p[0]),sub(p[3],p[1]));l=math.sqrt(dot(n,n)) or 1;n=[a/l for a in n]
        c=[sum(a[i] for a in p)/4 for i in range(3)]
        if out is not None:
            ref=sub(c,out[1]) if out[0]=='in' else out
            if dot(n,ref)<0:n=[-a for a in n]
        lev=0 if flat else (0,1,3,4,5)[round(4*(1-max(0,min(1,0.45+0.6*dot(n,L)))))]
        s.cur['q'].append(dict(p=p,n=n,c=col,lev=lev,lod=lod,two=two,k=s.k))
    def box(s,o,ux,uz,w,h,d,col,lod=2,y0=0,top=None,skip=''):
        """centre o (x,z), unit axis ux along w, uz along d (uz = towards the front)"""
        P=lambda a,y,b:(o[0]+ux[0]*a+uz[0]*b,y,o[1]+ux[1]*a+uz[1]*b)
        a,b=w/2,d/2;y1=y0+h;U=(ux[0],0,ux[1]);V=(uz[0],0,uz[1]);neg=lambda v:tuple(-t for t in v)
        F={'f':([P(-a,y0,b),P(a,y0,b),P(a,y1,b),P(-a,y1,b)],V),'b':([P(-a,y0,-b),P(a,y0,-b),P(a,y1,-b),P(-a,y1,-b)],neg(V)),
           'r':([P(a,y0,b),P(a,y0,-b),P(a,y1,-b),P(a,y1,b)],U),'l':([P(-a,y0,b),P(-a,y0,-b),P(-a,y1,-b),P(-a,y1,b)],neg(U)),
           't':([P(-a,y1,b),P(a,y1,b),P(a,y1,-b),P(-a,y1,-b)],(0,1,0))}
        for k,(q,n) in F.items():
            if k not in skip:s.quad(q,top if k=='t' and top else col,n,lod)
        return P
    def finish(s):
        for it in s.items:
            it['q'].sort(key=lambda q:q['k'])
            ps=[p for q in it['q'] for p in q['p']];f=it['front']
            u=[p[0]*f[1]-p[2]*f[0] for p in ps];v=[p[0]*f[0]+p[2]*f[1] for p in ps]
            cu,cv=(min(u)+max(u))/2,(min(v)+max(v))/2;it['hw'],it['hd']=(max(u)-min(u))/2,(max(v)-min(v))/2
            x,z=cu*f[1]+cv*f[0],cv*f[1]-cu*f[0]
            if it['at']:x,z=it['at'];it['hw']=18
            it['x'],it['z']=x,z;it['r']=max(math.hypot(p[0]-x,p[2]-z) for p in ps);it['top']=max(p[1] for p in ps)
        # footprint
        g=s.g;S=4;xs=[a[0] for a in g['seg']];zs=[a[2] for a in g['seg']];M=170;x0,z0=min(xs)-M,min(zs)-M
        W,H=int((max(xs)+M-x0)*S),int((max(zs)+M-z0)*S);im=Image.new('L',(W,H));d=ImageDraw.Draw(im)
        P=lambda x,z:((x-x0)*S,(z-z0)*S)
        for it in s.items:
            for q in it['q']:d.polygon([P(p[0],p[2]) for p in q['p']],fill=255,outline=255)
        im2=im.filter(ImageFilter.MaxFilter(13))
        rt=[i for i,t in enumerate(g['tree']) if im2.getpixel(tuple(map(int,P(t[0],t[1]))))]
        # intrusions into the driven zone (0.4 m tolerance)
        bad={}
        for it in s.items:
            if it.get('over'):continue
            for q in it['q']:
                for a in range(4):
                    for t in(0,.25,.5,.75):
                        p=q['p'][a];r=q['p'][(a+1)%4];x=p[0]+(r[0]-p[0])*t;z=p[2]+(r[2]-p[2])*t;y=p[1]+(r[1]-p[1])*t
                        for i in range(0,len(g['seg']),2):
                            e=g['seg'][i];cx,cz=(e[0]+e[3])/2,(e[2]+e[5])/2
                            lim=math.hypot(e[0]-e[3],e[2]-e[5])/2+e[6]-0.6
                            if (x-cx)**2+(z-cz)**2<lim*lim:bad[it['name']]=max(bad.get(it['name'],0),lim-math.hypot(x-cx,z-cz))
        s.rt=sorted(set(rt)|set(getattr(s,'thin',[])))
        if bad:print('INTRUDES',s.cid,{k:round(v,1) for k,v in bad.items()})
        return s
    def save(s,name,title,autumn=0):
        P,F,I=[],[],[];Q=16384;cm=lambda v:int(round(v*100));fx=lambda v:int(round(v*65536))
        for it in s.items:
            idx={};p0,f0=len(P),len(F)
            for q in it['q']:
                v=[]
                for p in q['p']:
                    k=(cm(p[0]-it['x']),cm(p[1]),cm(p[2]-it['z']))
                    assert max(map(abs,k))<32768
                    if k not in idx:idx[k]=len(idx);P.append(k)
                    v.append(idx[k])
                fl={0:'N',1:'D',2:'B'}[q['lod']]+(' | T' if q['two'] else '')
                F.append('{ { %d, %d, %d, %d }, { %d, %d, %d }, C(%s, %d), %s }'%(*v,*[int(round(c*Q)) for c in q['n']],cname(q['c']),q['lev'],fl))
            assert len(idx)<=32,(it['name'],len(idx))
            I.append('    /* %s */\n    { %d, %d, %d, %d, %d, %d, %d,\n      { %d, %d }, %d, %d, %d, %d, VRX_PROP_%s },'%(it['name'],fx(it['x']),fx(it['z']),fx(it['r']),fx(min(it['lod'],1900)),fx(it['top']),fx(it['hw']),fx(it['hd']),round(it['front'][0]*Q),round(it['front'][1]*Q),p0,f0,len(P)-p0,len(F)-f0,it['kind']))
        def rows(a,n):return '\n'.join('    '+' '.join(x+',' for x in a[i:i+n]) for i in range(0,len(a),n))
        up='VRX_PROPS_'+name.upper()
        note='/* Large scenery of %s (D-SCN-1).\n *\n * GENERATED by tools/gen_props.py. Edit the script, not this file. */\n'%title
        d=os.path.join(os.path.dirname(os.path.abspath(__file__)),'..','engine','world','props_'+name)
        open(d+'.h','w',newline='\n').write('#ifndef VRX_WORLD_%s_H\n#define VRX_WORLD_%s_H\n\n%s\n#include "world/vrx_props.h"\n\nextern const vrx_props vrx_props_%s;\n\n#endif /* VRX_WORLD_%s_H */\n'%(('PROPS_'+name.upper(),)*2+(note,name,'PROPS_'+name.upper())))
        o=[note,'#include "world/props_%s.h"\n'%name,'#include "graphics/vrx_palette.h"\n',
           '#define C(name, level) VRX_COLOR_WORD(VRX_COLOR_SCN_##name, level)','#define N VRX_PROP_NEAR','#define D VRX_PROP_DISTANT','#define B (VRX_PROP_NEAR | VRX_PROP_DISTANT)','#define T VRX_PROP_TWO_SIDED\n',
           '/* x, y, z in cm */','static const vrx_prop_point g_point[%d] = {'%len(P),rows(['{ %d, %d, %d }'%p for p in P],4),'};\n',
           '/* corners, normal, colour, when */','static const vrx_prop_face g_face[%d] = {'%len(F),rows(F,1),'};\n',
           '/* x, z, reach, lod, top, half width, half depth, front, first point and\n * face, how many of each, kind */','static const vrx_prop g_prop[%d] = {'%len(I),'\n'.join(I),'};\n']
        if s.rp:o+=['/* barrier posts that rock stands in for: side, first, last */','static const vrx_props_gap g_gap[%d] = {'%len(s.rp),rows(['{ %d, %d, %d }'%r for r in s.rp],4),'};\n']
        if s.rt:o+=['/* trees that make room */','static const uint8_t g_tree[%d] = {'%len(s.rt),rows(list(map(str,s.rt)),12),'};\n']
        o+=['const vrx_props vrx_props_%s = {'%name,'    g_prop, g_point, g_face, %s, %s,'%('g_gap' if s.rp else '0','g_tree' if s.rt else '0'),'    %d, %d, %d, %d'%(len(I),len(s.rp),len(s.rt),autumn),'};']
        open(d+'.c','w',newline='\n').write('\n'.join(o)+'\n')
        print(name,'props',len(I),'corners',len(P),'faces',len(F),'trees out',len(s.rt),'gaps',len(s.rp))

# ------------------------------------------------ stadium
def section(s,a,b,na,nb,rnd,roof,seats,ends=(0,0),name='stand'):
    """a,b: ground points on the front line, na,nb outward unit"""
    s.item(name,lod=55,kind='WALL',front=(-na[0]-nb[0],-na[1]-nb[1]))
    P=lambda t,o,y:(a[0]+(b[0]-a[0])*t+(na[0]+(nb[0]-na[0])*t)*o,y,a[1]+(b[1]-a[1])*t+(na[1]+(nb[1]-na[1])*t)*o)
    out=(na[0]+nb[0],0,na[1]+nb[1]);inn=tuple(-v for v in out);up=(inn[0],2,inn[2])
    s.k=3;s.quad([P(0,0,0),P(1,0,0),P(1,0,1.6),P(0,0,1.6)],'wall',inn)
    s.k=2;R=[(0,1.6),(3.4,3.9),(6.8,6.2),(10.2,8.5)]
    for i in range(3):
        (o0,y0),(o1,y1)=R[i],R[i+1]
        for h in(0,1):
            s.quad([P(h/2,o0,y0),P(h/2+.5,o0,y0),P(h/2+.5,o1,y1),P(h/2,o1,y1)],seats[rnd.randrange(len(seats))],up,0)
    s.quad([P(0,0,1.6),P(1,0,1.6),P(1,5.1,5.05),P(0,5.1,5.05)],seats[0],up,1)
    s.quad([P(0,5.1,5.05),P(1,5.1,5.05),P(1,10.2,8.5),P(0,10.2,8.5)],seats[1],up,1)
    top=12.2 if roof else 8.5;s.k=6
    s.quad([P(0,10.2,0),P(1,10.2,0),P(1,10.2,top),P(0,10.2,top)],'steel',out)
    if roof:
        s.k=0;s.quad([P(0,10.2,8.5),P(1,10.2,8.5),P(1,10.2,12.2),P(0,10.2,12.2)],'steel',inn)
        s.k=1;s.quad([P(0,2,11.2),P(1,2,11.2),P(1,10.2,12.2),P(0,10.2,12.2)],'roof',(0,-1,0),0)
        s.k=5;s.quad([P(0,2,12),P(1,2,12),P(1,10.2,12.2),P(0,10.2,12.2)],'roof',(0,1,0))
        s.quad([P(0,2,11.2),P(1,2,11.2),P(1,2,12),P(0,2,12)],'fascia',inn)
    d=(b[0]-a[0],0,b[1]-a[1]);s.k=4
    for e,t,o in((ends[0],0,tuple(-v for v in d)),(ends[1],1,d)):
        if e:s.quad([P(t,0,0),P(t,0,1.6),P(t,10.2,8.5),P(t,10.2,0)],'wall',o)
def flood(s,x,z,tx,tz):
    s.item('floodlight',lod=70);h=24;d=math.hypot(tx-x,tz-z);f=((tx-x)/d,(tz-z)/d);u=(f[1],-f[0])
    s.box((x,z),u,f,.7,h,.7,'steel',skip='tb')
    P=lambda a,y,b:(x+u[0]*a+f[0]*b,y,z+u[1]*a+f[1]*b)
    s.quad([P(-3,h-2.5,.5),P(3,h-2.5,.5),P(3,h+1.5,1.2),P(-3,h+1.5,1.2)],'lamp',(f[0],-.2,f[1]),flat=True)
    s.quad([P(-3,h-2.5,.4),P(3,h-2.5,.4),P(3,h+1.5,1.1),P(-3,h+1.5,1.1)],'steel',(-f[0],.2,-f[1]))
def stadium():
    s=Scene(0);r=random.Random(4);S1=['seatR','seatB','seatW','seatR','seatB'];S2=['seatB','seatY','seatB','seatW']
    X=19.5
    for i in range(8):
        z=-60+15*i;section(s,(X,z),(X,z+15),(1,0),(1,0),r,1,S1,(i==0,i==7),'main grandstand')
    for i in range(6):
        w=20;z=-60+w*i;n=6
        section(s,(-80-X,z),(-80-X,z+w),(-1,0),(-1,0),r,0,S2,(i==0,i==n-1),'back-straight bleachers')
    for sg in(1,-1):
        for i in range(8):
            a0,a1=[math.radians(6+21*(i+t)) for t in(0,1)]
            n0,n1=(math.cos(a0),sg*math.sin(a0)),(math.cos(a1),sg*math.sin(a1));R=59.5
            section(s,(-40+R*n0[0],sg*60+R*n0[1]),(-40+R*n1[0],sg*60+R*n1[1]),n0,n1,r,0,S1 if i%2 else S2,(i==0,i==7),'curve bleachers')
    # scoreboard in the infield, facing both straights' ends
    for sg in(1,-1):
        s.item('scoreboard',lod=90);s.k=1;P=s.box((-40,sg*52),(1,0),(0,-sg),14,6,1,'board',y0=5,top='steel',skip='')
        s.quad([P(-6,6,.55),P(6,6,.55),P(6,7.2,.55),P(-6,7.2,.55)],'boardT',(0,0,-sg),0,flat=True)
        s.quad([P(-6,8.2,.55),P(2,8.2,.55),P(2,9.6,.55),P(-6,9.6,.55)],'seatW',(0,0,-sg),0,flat=True)
        s.k=0
        for e in(-5,5):s.quad([P(e-.4,0,0),P(e+.4,0,0),P(e+.4,5,0),P(e-.4,5,0)],'steel',(0,0,-sg),two=1)
    for x,z in((34,72),(34,-72),(-114,72),(-114,-72)):flood(s,x,z,-40,0)
    return s.finish()

# ------------------------------------------------ mountains
class Path:
    def __init__(s,g):
        s.g=g;s.n=len(g['post'][0])
        s.c=[((e[0]+e[3])/2,(e[2]+e[5])/2) for e in g['seg']]
        s.lim=[math.hypot(e[0]-e[3],e[2]-e[5])/2+e[6] for e in g['seg']]
    def post(s,k,i):
        i%=s.n;p=s.g['post'][k][i];c=s.c[i*2];d=(p[0]-c[0],p[2]-c[1]);l=math.hypot(*d);return (p[0],p[1],p[2]),(d[0]/l,d[1]/l)
    def ok(s,k,i):return s.g['post'][k][i%s.n][3]
    def clear(s,p,n,mx=30):
        """metres outwards before another part of the driven zone"""
        o=1.0
        while o<mx:
            x,z=p[0]+n[0]*o,p[2]+n[1]*o
            for i in range(0,len(s.c),2):
                if (x-s.c[i][0])**2+(z-s.c[i][1])**2<(s.lim[i]-.05)**2:return o
            o+=1
        return mx
def patch(s,p,col,out,lod=2,flat=.45):
    """A quad of rock; two triangles when its corners are not in one plane
    (seen edge on, a twisted quad folds over itself). The fold points out."""
    n=cross(sub(p[2],p[0]),sub(p[3],p[1]));l=math.sqrt(dot(n,n)) or 1;n=[c/l*(1 if dot(n,out)>=0 else -1) for c in n]
    bend=dot(sub(p[1],p[0]),n) # corners 1 and 3 over (+) or under 0 and 2
    if abs(bend)<flat:s.quad(p,col,out,lod);return
    for t in(((0,1,3),(1,2,3)) if bend>0 else ((0,1,2),(0,2,3))):s.quad([p[t[0]],p[t[1]],p[t[2]],p[t[2]]],col,n,lod)
def cliff(s,pa,k,a,b,hi,r,name='rock wall',step=4):
    def sag(i,j):
        A,_=pa.post(k,i);B,_=pa.post(k,j);dx,dz=B[0]-A[0],B[2]-A[2];l=math.hypot(dx,dz) or 1;m=0
        for t in range(i+1,j):
            q,n=pa.post(k,t);D=((q[0]-A[0])*dz-(q[2]-A[2])*dx)/l
            m=max(m,D if n[0]*dz-n[1]*dx>0 else -D)
        return m
    idx=[a]
    while idx[-1]<b:
        i=idx[-1];st=min(step,b-i)
        while st>2 and sag(i,i+st)>.7:st-=1
        idx.append(i+st)
    sg=[0]+[sag(x,y) for x,y in zip(idx,idx[1:])]+[0];push=[max(sg[t],sg[t+1]) for t in range(len(idx))]
    V=[]
    for i,pu in zip(idx,push):
        j=i
        while not pa.ok(k,j):j+=1
        p,n=pa.post(k,j);p=(p[0]+n[0]*pu,p[1],p[2]+n[1]*pu);cl=pa.clear(p,n);e=0.55 if i in(idx[0],idx[-1]) else 1
        h=hi*r.uniform(.6,1.15)*e;o1=min(r.uniform(.8,2.2),cl*.3);o2=min(r.uniform(4.5,8),cl*.47);h2=h+(r.uniform(2,5)*e if cl>8 else .6)
        o3=min(o2+r.uniform(4,7),max(cl-.8,o2+.3))
        V.append([p,n,o1,h,o2,h2,o3])
    # inside a bend the sections lean together: shorter where they would cross
    at=lambda v,o:(v[0][0]+v[1][0]*o,v[0][2]+v[1][1]*o)
    again=1
    while again:
        again=0
        for A,B in zip(V,V[1:]):
            dx,dz=B[0][0]-A[0][0],B[0][2]-A[0][2]
            for j in(2,4,6):
                e,f=at(A,A[j]),at(B,B[j])
                if (f[0]-e[0])*dx+(f[1]-e[1])*dz<.3*(dx*dx+dz*dz):
                    again=1
                    for v in(A,B):v[j]*=.9
    def section(p,n,o1,h,o2,h2,o3):
        P=lambda o,y:(p[0]+n[0]*o,p[1]+y,p[2]+n[1]*o)
        return P(0,0),P(o1,h),P(o2,h2),(p[0]+n[0]*o3,0,p[2]+n[1]*o3),n
    V=[section(*v) for v in V]
    for q in range(len(V)-1):
        A,B=V[q],V[q+1];n=(-A[4][0]-B[4][0],.3,-A[4][1]-B[4][1]);dx,dz=B[0][0]-A[0][0],B[0][2]-A[0][2];g=1 if -dz*n[0]+dx*n[2]>0 else -1
        s.item(name,lod=70,kind='WALL',front=(-dz*g,dx*g))
        c='rock' if q%2 else 'rockdark';up=(n[0],2,n[2]);bk=(-n[0],1.2,-n[2])
        patch(s,[A[0],B[0],B[1],A[1]],c,n,0);patch(s,[A[1],B[1],B[2],A[2]],'moss' if q%3!=1 else 'rock',up,0)
        patch(s,[A[0],B[0],B[2],A[2]],c,n,1)
        patch(s,[A[2],B[2],B[3],A[3]],'moss' if q%2 else 'rockdark',bk)
        # ends
        if q==0:s.quad([A[0],A[1],A[2],A[3]],'rockdark',tuple(x-y for x,y in zip(A[0],B[0])))
        if q==len(V)-2:s.quad([B[0],B[1],B[2],B[3]],'rockdark',tuple(x-y for x,y in zip(B[0],A[0])))
    if b-a>1:s.rp.append((k,a+1,b-1))
def ring(s,pts,r,h0,h1,name):
    """closed polyline of mountains facing the middle"""
    n=len(pts);H=[r.uniform(h0,h1) for _ in pts];cx=sum(p[0] for p in pts)/n;cz=sum(p[1] for p in pts)/n
    V=[]
    for (x,z),h in zip(pts,H):
        d=math.hypot(x-cx,z-cz);u=((x-cx)/d,(z-cz)/d);m=h*r.uniform(.4,.55)
        V.append(((x,0,z),(x+u[0]*h*.55,m,z+u[1]*h*.55),(x+u[0]*h*.95,h,z+u[1]*h*.95),(x+u[0]*h*1.6,0,z+u[1]*h*1.6)))
    for i in range(n):
        A,B=V[i],V[(i+1)%n];s.item(name,lod=1e4,kind='BACKDROP');inn=('in',(A[0][0]*1.0+(A[0][0]-cx)*2,-60,A[0][2]+(A[0][2]-cz)*2))
        s.quad([A[0],B[0],B[1],A[1]],'hill',inn);s.quad([A[1],B[1],B[2],A[2]],'peak',inn)
        s.quad([A[2],B[2],B[3],A[3]],'hill',(A[0][0]-cx,30,A[0][2]-cz))
def tunnel(s,pa,a,b,r,name,step=4):
    idx=list(range(a,b+1,step));H=6.5;V=[]
    for i in idx:
        l,nl=pa.post(0,i);q,nr=pa.post(1,i);t=r.uniform(9.5,13)
        o=min(9,pa.clear(l,nl)*.9);o2=min(9,pa.clear(q,nr)*.9);m=((l[0]+q[0])/2,(l[2]+q[2])/2);y=l[1]
        V.append(dict(l=(l[0],y,l[2]),r=(q[0],y,q[2]),L=(l[0],y+H-1.5,l[2]),R=(q[0],y+H-1.5,q[2]),M=(m[0],y+H+1,m[1]),T=(m[0]+r.uniform(-2,2),y+t+1,m[1]),
          a=(l[0]+nl[0]*o,y,l[2]+nl[1]*o),b=(q[0]+nr[0]*o2,y,q[2]+nr[1]*o2),A=(l[0]+nl[0]*o*.6,y+t*.7,l[2]+nl[1]*o*.6),B=(q[0]+nr[0]*o2*.6,y+t*.7,q[2]+nr[1]*o2*.6)))
    for q in range(len(V)-1):
        A,B=V[q],V[q+1];s.item(name,lod=90,kind='TUNNEL',front=(B['M'][0]-A['M'][0],B['M'][2]-A['M'][2]),at=((A['M'][0]+B['M'][0])/2,(A['M'][2]+B['M'][2])/2))['over']=1
        rl=(A['r'][0]-A['l'][0],0,A['r'][2]-A['l'][2]);lr=tuple(-v for v in rl)
        for x,X,n in(('l','L',rl),('r','R',lr)):s.quad([A[x],B[x],B[X],A[X]],'dark',n)
        s.quad([A['L'],B['L'],B['M'],A['M']],'dark',(0,-1,0));s.quad([A['M'],B['M'],B['R'],A['R']],'dark',(0,-1,0))
        s.k=1;s.quad([A['a'],B['a'],B['A'],A['A']],'rock',lr);s.quad([A['b'],B['b'],B['B'],A['B']],'rockdark',rl)
        s.quad([A['A'],B['A'],B['T'],A['T']],'moss',(0,1,0));s.quad([A['T'],B['T'],B['B'],A['B']],'moss',(0,1,0))
    for E,F in((V[0],V[1]),(V[-1],V[-2])):
        n=tuple(x-y for x,y in zip(E['M'],F['M']));s.item(name+' mouth',lod=90,kind='TUNNEL',front=(n[0],n[2]),at=(E['M'][0],E['M'][2]))['over']=1
        s.quad([E['a'],E['l'],E['L'],E['A']],'rock',n);s.quad([E['b'],E['r'],E['R'],E['B']],'rockdark',n)
        s.quad([E['A'],E['L'],E['M'],E['T']],'rockdark',n);s.quad([E['B'],E['R'],E['M'],E['T']],'rock',n)
    for k in(0,1):s.rp.append((k,a+1,b-1))
def outer(pa,off,step):
    """rounded outline round the circuit"""
    cx,cz=0,0;R=[]
    for k in range(step):
        t=2*math.pi*k/step;u=(math.cos(t),math.sin(t));d=max(c[0]*u[0]+c[1]*u[1] for c in pa.c)
        # radial distance at which nothing is nearer than off
        lo=20
        while any((cx+u[0]*lo-c[0])**2+(cz+u[1]*lo-c[1])**2<off*off for c in pa.c[::4]) or lo<max([c[0]*u[0]+c[1]*u[1] for c in pa.c[::4] if abs(c[0]*u[1]-c[1]*u[0])<25]+[0]):lo+=2
        R.append(lo)
    return [(math.cos(2*math.pi*k/step)*R[k],math.sin(2*math.pi*k/step)*R[k]) for k in range(step)]
def mountain():
    s=Scene(4);pa=Path(s.g);r=random.Random(11)
    W=[(1,12,76,8),(1,84,124,7),(1,134,156,7),(1,178,212,9),(1,216,240,7),(1,252,290,8),(0,110,136,8),(0,80,100,6),(0,216,256,8),(0,14,30,5),(0,286,302,4)]
    for k,a,b,h in W:cliff(s,pa,k,a,b,h,r)
    tunnel(s,pa,160,176,r,'rock tunnel')
    ring(s,outer(pa,46,26),r,20,42,'mountain ring')
    return s.finish()

# ------------------------------------------------ village
def house(s,x,z,yaw,w,d,h,rh,wall,roof,name='house',win=2,door=1,lod=50):
    """yaw degrees: direction the front faces (0 = +z, 90 = +x); the ridge runs along w"""
    s.item(name,lod=lod);a=math.radians(yaw);f=(math.sin(a),math.cos(a));u=(f[1],-f[0])
    P=s.box((x,z),u,f,w,h,d,wall,skip='t');U=(u[0],0,u[1]);W,D=w/2,d/2;e=.5
    for sg in(1,-1):
        s.k=2;s.quad([P(-W-e,h-.35,sg*(D+e)),P(W+e,h-.35,sg*(D+e)),P(W+e,h+rh,0),P(-W-e,h+rh,0)],roof,(f[0]*sg,1,f[1]*sg))
        s.k=1;s.quad([P(sg*W,h,D),P(sg*W,h,-D),P(sg*W,h+rh,0),P(sg*W,h+rh,0)],wall,(u[0]*sg,0,u[1]*sg))
    F=(f[0],0,f[1]);g=D+.06
    if door:s.quad([P(-.6,0,g),P(.6,0,g),P(.6,2.2,g),P(-.6,2.2,g)],'door',F,0)
    for i in range(win):
        c=(-1,1)[i%2]*W*.58;s.quad([P(c-.9,1.2,g),P(c+.9,1.2,g),P(c+.9,2.5,g),P(c-.9,2.5,g)],'glass',F,0)
    return P
def barn(s,x,z,yaw,silo=1):
    P=house(s,x,z,yaw+90,14,9,4.2,3.8,'barn','slate','red barn',0,0)
    a=math.radians(yaw);f=(math.sin(a),math.cos(a));u=(f[1],-f[0]);Q=lambda c,y,b:(x+u[0]*c+f[0]*b,y,z+u[1]*c+f[1]*b)
    s.quad([Q(-1.7,0,7.06),Q(1.7,0,7.06),Q(1.7,3.4,7.06),Q(-1.7,3.4,7.06)],'white',(f[0],0,f[1]),0)
    if silo:
        s.item('silo',lod=70);cx,cz=Q(7.5,0,-3)[0],Q(7.5,0,-3)[2];R=1.9
        V=[(cx+R*math.cos(t*math.pi/3),cz+R*math.sin(t*math.pi/3)) for t in range(6)]
        for i in range(6):
            A,B=V[i],V[(i+1)%6];o=('in',(cx,0,cz));o=(A[0]+B[0]-2*cx,0,A[1]+B[1]-2*cz)
            s.quad([(A[0],0,A[1]),(B[0],0,B[1]),(B[0],9.5,B[1]),(A[0],9.5,A[1])],'metal',o)
            s.quad([(A[0],9.5,A[1]),(B[0],9.5,B[1]),(cx,11.4,cz),(cx,11.4,cz)],'slate',(o[0],1,o[2]))
def church(s,x,z,yaw):
    house(s,x,z,yaw+90,13,8,5,4.2,'white','slate','church',0,0,lod=70)
    a=math.radians(yaw);f=(math.sin(a),math.cos(a));u=(f[1],-f[0]);cx,cz=x+f[0]*8,z+f[1]*8
    s.item('church tower',lod=70);P=s.box((cx,cz),u,f,3.6,11,3.6,'white',skip='t')
    for A,B,n in((( -2,2),(2,2),f),((2,2),(2,-2),u),((2,-2),(-2,-2),(-f[0],-f[1])),((-2,-2),(-2,2),(-u[0],-u[1]))):
        s.quad([P(A[0],11,A[1]),P(B[0],11,B[1]),P(0,19,0),P(0,19,0)],'slate',(n[0],.3,n[1]))
    s.quad([P(-.8,0,1.86),P(.8,0,1.86),P(.8,2.6,1.86),P(-.8,2.6,1.86)],'door',(f[0],0,f[1]),0);s.quad([P(-.6,7,1.86),P(.6,7,1.86),P(.6,9.2,1.86),P(-.6,9.2,1.86)],'glass',(f[0],0,f[1]),0)
def shops(s,x,z,yaw,n,w=9,r=None):
    a=math.radians(yaw);f=(math.sin(a),math.cos(a));u=(f[1],-f[0]);cols=['brick','cream','blue','white','green'];aw=['awnG','awnR','awnY','awnR','awnY']
    for i in range(n):
        o=(i-(n-1)/2)*w;c=(x+u[0]*o,z+u[1]*o);h=(6.5,7.6,5.8,7,6.2)[i%5]
        s.item('shop',lod=55,kind='WALL',front=f);P=s.box(c,u,f,w,h,8,cols[i%5],top='slate');g=4.06;W=w/2-.8;F=(f[0],0,f[1])
        s.quad([P(-W,.5,g),P(W,.5,g),P(W,2.7,g),P(-W,2.7,g)],'glass',F,0);s.quad([P(-W,4,g),P(W,4,g),P(W,5.1,g),P(-W,5.1,g)],'glass',F,0)
        s.quad([P(-W-.3,2.7,5.3),P(W+.3,2.7,5.3),P(W+.3,3.5,4),P(-W-.3,3.5,4)],aw[i%5],(f[0],1,f[1]))
def pits(s,x0,x1,z,n,lod=60):
    w=(x1-x0)/n
    for i in range(n):
        c=(x0+w*(i+.5),z);s.item('pit building',lod=lod,kind='WALL');P=s.box(c,(1,0),(0,1),w,7.2,8,'white',top='steel',skip=''.join(k for k,t in(('l',i>0),('r',i<n-1)) if t))
        F=(0,0,1);g=4.06
        for e in(-w/4,w/4):s.quad([P(e-w/4+.5,0,g),P(e+w/4-.5,0,g),P(e+w/4-.5,3,g),P(e-w/4+.5,3,g)],'slate',F,0)
        s.quad([P(-w/2,4,g),P(w/2,4,g),P(w/2,5.8,g),P(-w/2,5.8,g)],'glass',F)
        s.quad([P(-w/2,6.4,g),P(w/2,6.4,g),P(w/2,7.2,g),P(-w/2,7.2,g)],'awnR',F)
def watertower(s,x,z):
    s.item('water tower',lod=80);P=s.box((x,z),(1,0),(0,1),5,4.5,5,'metal',y0=12,top='slate')
    s.quad([P(-2.5,12,-2.5),P(2.5,12,-2.5),P(2.5,12,2.5),P(-2.5,12,2.5)],'steel',(0,-1,0))
    for a,b in((-2,-2),(2,2),(-2,2),(2,-2)):s.quad([P(a-.25,0,b),P(a+.25,0,b),P(a+.25,12,b),P(a-.25,12,b)],'steel',(0,0,1),two=1)
def village():
    s=Scene(3)
    pits(s,-26,30,-113.5,4,45)
    s.thin=[3,5,7,12,16,57,56]
    church(s,-119,-94,90)
    house(s,-114,-76,95,9,7,3.6,2.8,'cream','tile');house(s,-113,-60,100,8,7,3.4,2.8,'blue','brown');house(s,-112,-112,70,9,7,3.6,3,'brick','slate')
    barn(s,56,62,200)
    house(s,63,-40,95,9,7,3.6,2.8,'white','tile');house(s,66,-18,90,9,7,3.4,2.8,'cream','brown');house(s,66,6,85,9,7,3.6,3,'brick','slate')
    house(s,2,-46,120,10,8,3.6,3,'cream','tile','farmhouse')
    shops(s,116,-8,-90,5);house(s,113,-46,-85,9,7,3.6,2.8,'white','tile');house(s,115,42,-80,9,7,3.6,2.8,'blue','slate');house(s,112,58,-90,8,7,3.4,2.8,'cream','brown')
    house(s,-57,-22,70,9,7,3.6,2.8,'brick','slate');house(s,-59,0,85,9,7,3.4,2.8,'white','tile');house(s,-56,22,95,9,7,3.6,2.8,'cream','brown');house(s,-46,52,130,9,7,3.6,2.8,'blue','slate')
    house(s,30,118,160,9,7,3.6,2.8,'cream','tile');house(s,52,121,180,9,7,3.6,2.8,'brick','slate');house(s,74,118,200,9,7,3.4,2.8,'white','brown')
    watertower(s,-74,-71);house(s,61,-60,100,8,7,3.4,2.8,'blue','brown')
    barn(s,-116,-34,110)
    return s.finish()

if __name__=='__main__':
    if 'palette' in sys.argv:
        for k in C:print('    VRX_COLOR_SCN_%s,'%cname(k))
        for k,v in C.items():print('    { %3d, %3d, %3d }, /* %s */'%(*v,cname(k).lower().replace('_',' ')))
    else:
        stadium().save('test_circuit','the test circuit')
        mountain().save('trial_mountain','Trial Mountain')
        village().save('maple_valley','Maple Valley',1)
