"""Plays eight original two-bar breaks on Glen MacArthur's AVL drum kits (CC BY-SA 3.0) and ages them the
way jungle records did: a small room, one microphone, tape, a 12-bit sampler, then pitched up.
usage: make_breaks.py AVL_DIR OUT_DIR"""
import sys,os,wave,subprocess,numpy as np
from scipy.signal import butter,sosfilt,resample_poly,fftconvolve
avl,out=sys.argv[1:3]; SR=44100; BPM=165; rng=np.random.default_rng(36)
cache={}
def hit(name,layer):
    k=(name,layer)
    if k not in cache:
        raw=subprocess.run(['ffmpeg','-v','error','-i',f'{avl}/{name}-{layer}.wav','-ac','1','-ar',str(SR),'-f','f32le','-'],capture_output=True,check=True).stdout
        a=np.frombuffer(raw,np.float32).astype(float); on=np.where(np.abs(a)>.01*np.abs(a).max())[0][0]; cache[k]=a[max(0,on-20):]
    return cache[k]
def flt(x,kind,f,o=2): return sosfilt(butter(o,f,kind,fs=SR,output='sos'),x)
PEARL=dict(K='36-Pearl22Kick',S='38-PearlSnare',H='42-SabianRockHatClosed',O='46-SabianRockHatSemiOpen',R='51-SabianAAX20Ride',B='53-SabianAAX20RideBell',C='49-SabianAA16Crash',T='45-Pearl12Tom',F='41-Pearl16FloorTom',P='44-SabianRockHatPedal',M='54-Tambourine',X='37-SideStick')
LUD=dict(PEARL,K='36-Ludwig26Kick',S='38-PorkpieSnare',R='51-ZildjianA24Ride',B='53-ZildjianA24RideBell',C='49-ZildjianA20Crash',T='45-Ludwig14Tom',F='41-Ludwig16FloorTom',X='37-Sidestick2')
P2=dict(PEARL,S='38-PearlSnare2')
VOL=dict(K=1.0,S=.95,H=.42,O=.45,R=.42,B=.35,C=.5,T=.8,F=.9,P=.35,M=.3,X=.6)
# X loud, x medium, o ghost, f = flam/drag into the next step. 32 sixteenths. pitch = how far it was sped up, sw = swing
B=[
("ROLLER",PEARL,1.30,.10,dict(K="X.x.......x..x..x.x.......X...x.",S="....X..o.o..X.o.....X..o.oo.X..x",R="X.x.x.x.X.x.x.x.X.x.x.x.X.x.x.x.")),
("SHUFFLER",P2,1.22,.26,dict(K="X..x..x...X..x..X..x..x..X....x.",S="...oX..o.o..X..o.o..X.oo.o..X.ox",H="XoxoXoxoXoxoXoxoXoxoXoxoXoxoX.xo",O="..............................X.")),
("STEAMER",LUD,1.35,.06,dict(K="X.X...x...X.x...X.X...x.x.......",S="....X.....o.X..x....X..x..X.x.Xx",H="X.x.X.x.X.x.X.x.X.x.X.x.X.x.....",C="........................X.......")),
("GHOSTS",P2,1.18,.18,dict(K="X......x..x.....X..x...x..x.....",S="..o.X.oo.oo.X.o.o.o.X.oo.o.oX.oo",H="x.x.x.x.x.x.x.x.x.x.x.x.x.x.x.x.",P="....o.......o.......o.......o...")),
("TAMBO",PEARL,1.28,.14,dict(K="X..x......X...x.X..x......X.x...",S="....X.......X..o....X..o....X.o.",H="x.x.x.x.x.x.x.x.x.x.x.x.x.x.x.x.",M="xoxoXoxoxoxoXoxoxoxoXoxoxoxoXoxo")),
("TUMBLE",LUD,1.25,.10,dict(K="X.....x.x.x.....X.....x.........",S="....X..o....X.......X..o........",R="X.x.x.x.X.x.x.x.X.x.x.x.........",T="........................XxXx....",F="............................XxXx")),
("HALF STEP",LUD,1.15,.08,dict(K="X.x.......x...x.X..x......x.x...",S="........X..o...o........X.....xo",H="x.x.X.x.x.x.X.x.x.x.X.x.x.x.X.x.",O="......x...............x.........")),
("CHOPPER",PEARL,1.40,.04,dict(K="X...x.X...x...x.X.x...X.x.......",S="..x...X.x...X.o...X..x..x.X.XxXX",R="x.x.x.x.x.x.x.x.x.x.x.x.x.x.....",B="X.......X.......X.......X.......")),
]
LEV=dict(X=(5,1.0),x=(3,.74),o=(1,.34))
n=int(SR*2.2); ir=rng.standard_normal(n)*np.exp(-np.arange(n)/(SR*.16)); ir=flt(flt(ir,'high',180),'low',5200); ir[:int(.008*SR)]=0; ir/=np.sqrt((ir**2).sum())
def crackle(n):
    c=np.zeros(n); k=rng.integers(0,n,int(n/SR*9)); c[k]=rng.standard_normal(len(k))*.02; return flt(c,'low',6000)+flt(rng.standard_normal(n),'low',5000)*.0011
for name,kit,pitch,sw,pat in B:
    step=60/(BPM/pitch)/4; L=int(round(step*32*SR)); mix=np.zeros(L*3+SR*4); push=dict(K=-.002,S=.004,H=0,R=0,O=0)
    drift=np.cumsum(rng.normal(0,.0012,32)); drift-=np.linspace(0,drift[-1],32)          # a player leans, and comes back
    for ins,s in pat.items():
        for i,c in enumerate(s):
            if c=='.': continue
            lay,g=LEV[c]; 
            for rep in range(3):                                                            # three times round, so that tails wrap
                t=(rep*32+i+(sw if i%2 else 0))*step+push.get(ins,0)+drift[i]+rng.normal(0,.0016)
                a=hit(kit[ins],int(np.clip(lay+(rng.random()<.25)*rng.choice([-1,1]),1,5))); a=a/np.abs(hit(kit[ins],5)).max()
                p=max(0,int((t+.02)*SR)); gg=VOL[ins]*g*(1+rng.normal(0,.05))/max(.2,np.abs(a).max()) if c!='o' else VOL[ins]*g*(1+rng.normal(0,.1))/max(.12,np.abs(a).max())
                e=min(len(a),len(mix)-p); mix[p:p+e]+=a[:e]*gg
    room=fftconvolve(mix,ir)[:len(mix)]; x=mix*.95+room*.24                                  # one mic in a small room
    x=flt(x,'high',42); x=x+.35*flt(x,'low',110)+.25*flt(x,'high',3000)
    e=np.sqrt(np.maximum(sosfilt(butter(1,9,'low',fs=SR,output='sos'),x**2),1e-9)); x=x*(e.max()*.35/np.maximum(e,e.max()*.16))**.42      # squash: the room pumps
    x=np.tanh(x/np.percentile(np.abs(x),99.9)*1.25)                                           # tape
    x=x[int(.0165*SR):]; x=x[L:2*L+60].copy()                                                # start 3 ms before the beat, so no attack is cut
    f=np.linspace(0,1,60); x[:60]=x[:60]*f+x[L:L+60]*(1-f); x=x[:L]                     # joins up without a click
    x=x+crackle(L)
    q=np.interp(np.arange(0,L,SR/30000),np.arange(L),flt(x,'low',12500,4)); q=np.round(q*2047)/2047                       # a 12-bit, 30 kHz sampler
    N=int(round(60/BPM*8*SR)); y=np.interp(np.arange(N)*len(q)/N,np.arange(len(q)),q)        # and up it goes, to 165 BPM
    y=flt(np.concatenate([y,y]),'low',13500)[N:]; y=y/np.abs(y).max()*.92
    d=f"{out}/BREAK {name}"; os.makedirs(d,exist_ok=True)
    def save(fn,a):
        w=wave.open(f"{d}/{fn}.wav","wb"); w.setparams((1,2,SR,0,'NONE','')); w.writeframes((a*32767).astype('<i2').tobytes()); w.close()
    for i in range(16):
        a=y[N*i//16:N*(i+1)//16].copy(); a[:24]*=np.linspace(0,1,24); a[-300:]*=np.linspace(1,0,300); save(f"{i+1:02d} SLICE {i+1}",a)
    save("17 FULL LOOP 165 BPM",y)
    print(f"{name:10s} {N/SR:.3f}s rms {20*np.log10(np.sqrt((y**2).mean())):.1f} dB  first hit {np.argmax(np.abs(y[:4000])>.3)/SR*1000:.1f} ms  loop join {abs(y[0]-y[-1]):.3f}")
