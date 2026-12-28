"""Builds kits/ from the licensed sources (see CREDITS.md). usage: build_kits.py REF_DIR F32_DIR OUT_DIR"""
import sys,os,subprocess,wave,numpy as np
ref,f32,out=sys.argv[1:4]
S=f"{ref}/sampled/DM/"; H=f"{ref}/hydrogen/data/drumkits/"
def load(p):
    if p.endswith('.f32'): return np.fromfile(p,np.float32).astype(float)
    raw=subprocess.run(['ffmpeg','-v','error','-i',p,'-ac','1','-ar','44100','-f','f32le','-'],capture_output=True,check=True).stdout
    return np.frombuffer(raw,np.float32).astype(float)
# peak level per role, so every kit is balanced as soon as it loads
PK=dict(KICK=.95,SNARE=.85,CLAP=.75,RIM=.6,HATCL=.5,HATOP=.5,TOM=.8,PERC=.6)
def role(n):
    for k in PK:
        if n.startswith(k): return PK[k]
    return .6
def x(k,v): return f"{f32}/{k}_{v}.f32"
L=S+"LM-2/samples/";C=S+"CR-78/samples/";T=S+"TR-505/samples/tr505-";M=S+"MRK-2/samples/";E8=H+"TR808EmulationKit/808_";G=H+"GMRockKit/"
def rx(k): return [("KICK",x(k,"BD")),("SNARE",x(k,"SD")),("CLAP",x(k,"CP")),("RIM",x(k,"RS")),("HATCL",x(k,"CH")),("HATOP",x(k,"OH")),("TOM",x(k,"MT")),("PERC CRASH",x(k,"CC")),("RIDE",x(k,"RC")),("TOM LOW",x(k,"LT")),("TOM HIGH",x(k,"HT"))]
KITS={
"808":[("KICK",E8+"Kick_Long.flac"),("SNARE",E8+"Snare_1.flac"),("CLAP",E8+"Clap.flac"),("RIM CLAVE",E8+"Clave.flac"),("HATCL",E8+"Hat_Closed.flac"),("HATOP",E8+"Hat_Open.flac"),("TOM",E8+"Tom_Mid.flac"),("PERC COWBELL",E8+"Cowbell.flac"),("KICK SHORT",E8+"Kick_Short.flac"),("SNARE TIGHT",E8+"Snare_2.flac"),("TOM LOW",E8+"Tom_Low.flac"),("TOM HIGH",E8+"Tom_Hi.flac"),("CONGA",E8+"Conga.flac"),("CYMBAL",E8+"Cymbal.flac"),("SHAKER",E8+"Shaker.flac")],
"909":rx("909"),"707":rx("707"),
"LINNDRUM":[("KICK",L+"kick.wav"),("SNARE",L+"snare-m.wav"),("CLAP",L+"clap.wav"),("RIM STICK",L+"stick-m.wav"),("HATCL",L+"hihat-closed.wav"),("HATOP",L+"hihat-open.wav"),("TOM",L+"tom-m.wav"),("PERC TAMB",L+"tamb.wav"),("KICK ALT",L+"kick-alt.wav"),("SNARE HIGH",L+"snare-h.wav"),("SNARE LOW",L+"snare-l.wav"),("TOM LOW",L+"tom-l.wav"),("TOM HIGH",L+"tom-h.wav"),("CONGA HIGH",L+"conga-h.wav"),("CONGA LOW",L+"conga-l.wav"),("CABASA",L+"cabasa.wav"),("COWBELL",L+"cowb.wav"),("CRASH",L+"crash.wav"),("RIDE",L+"ride.wav")],
"CR-78":[("KICK",C+"kick.wav"),("SNARE",C+"snare.wav"),("CLAP TAMB",C+"tamb-short.wav"),("RIM",C+"rim.wav"),("HATCL",C+"hihat.wav"),("HATOP CYMBAL",C+"cymbal.wav"),("TOM CONGA",C+"conga-l.wav"),("PERC COWBELL",C+"cowbell.wav"),("KICK ACCENT",C+"kick-accent.wav"),("SNARE ACCENT",C+"snare-accent.wav"),("BONGO HIGH",C+"bongo-h.wav"),("BONGO LOW",C+"bongo-l.wav"),("GUIRO",C+"guiro-long.wav"),("HAT METAL",C+"hihat-metal.wav")],
"505":[("KICK",T+"kick.wav"),("SNARE",T+"snare.wav"),("CLAP",T+"clap.wav"),("RIM",T+"rim.wav"),("HATCL",T+"hihat-closed.wav"),("HATOP",T+"hihat-open.wav"),("TOM",T+"tom-m.wav"),("PERC COWBELL",T+"cowb-h.wav"),("TOM LOW",T+"tom-l.wav"),("TOM HIGH",T+"tom-h.wav"),("CONGA",T+"conga-h.wav"),("TIMBAL",T+"timbal.wav"),("CRASH",T+"crash.wav"),("RIDE",T+"ride.wav")],
"RHYTHM KING":[("KICK",M+"kick.wav"),("SNARE",M+"snare.wav"),("CLAP CLAVE",M+"clave.wav"),("RIM BLOCK",M+"block.wav"),("HATCL",M+"hihat-closed.wav"),("HATOP",M+"hihat-open.wav"),("TOM",M+"tom.wav"),("PERC BONGO",M+"bongo.wav"),("CYMBAL",M+"cymball-long.wav")],
"ROCK KIT":[("KICK",G+"Kick-Hard.wav"),("SNARE",G+"Snare-Hard.wav"),("CLAP",G+"HandClap.wav"),("RIM STICK",G+"SideStick-Hard.wav"),("HATCL",G+"HatClosed-Hard.wav"),("HATOP",G+"HatOpen-Hard.wav"),("TOM",G+"Tom2-Hard.wav"),("PERC CRASH",G+"Crash-Hard.wav"),("SNARE SOFT",G+"Snare-Soft.wav"),("RIMSHOT",G+"SnareRimshot-Hard.wav"),("TOM HIGH",G+"Tom1-Hard.wav"),("TOM FLOOR",G+"TomFloor-Hard.wav"),("RIDE",G+"Ride-Hard.wav"),("COWBELL",G+"Cowbell-Hard.wav"),("SPLASH",G+"Splash-Hard.wav"),("HAT PEDAL",G+"HatPedal-Hard.wav")],
}
for k,items in KITS.items():
    os.makedirs(f"{out}/{k}",exist_ok=True)
    for i,(n,p) in enumerate(items):
        a=load(p); a=a-(a.mean() if len(a)>4000 else 0); pk=np.abs(a).max(); a=a/pk
        on=np.where(np.abs(a)>.01)[0]; a=a[max(0,on[0]-20):]
        e=np.where(np.abs(a)>.001)[0][-1]+1; a=a[:min(e,int(44100*3.0))]
        f=min(400,len(a)//4); a[-f:]*=np.linspace(1,0,f); a*=role(n)
        w=wave.open(f"{out}/{k}/{i+1:02d} {n}.wav","wb");w.setparams((1,2,44100,0,'NONE',''));w.writeframes((a*32767).astype('<i2').tobytes());w.close()
    print(k,len(items),[round(len(load(p))/44100,2) for _,p in items[:8]])
