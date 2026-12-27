#pragma once
#include <cmath>
#include <complex>
#include <cstdint>
#include <vector>
#include <algorithm>

namespace ff {
// 0-8 knobs (0..1), 9-15 choices (index), 16-31 step values, 32-47 step types
enum { CUT,RES,DEPTH,DRIVE,GLIDE,FOLLOW,STEREO,MIX,OUTGAIN,TYPE,SHAPE,POL,RATE,SLOPE,TURN,SIDE,STEP=16,STYPE=32,NP=48 };
struct Preset{const char* name; const char* k; const char* c; const char* s; const char* t;};
// k: cut res depth drive glide follow stereo mix | c: type shape polarity rate slope | s: 16 levels | t: 16 types (0 = main type)
static const int NPRE=24;
static const Preset P[NPRE]={
 {"Filth Opener","25537009","00141","0123456789012345","0000000000000000"},
 {"Acid Staircase","37641009","00131","9630852196308529","0000000000000000"},
 {"Trade Winds","34702039","01130","0000000000000000","0000000000000000"},
 {"Gate Crasher","45920009","00031","9090099090900999","0000000000000000"},
 {"Shape Shifter","55551019","00130","2468135797531864","1234567812345678"},
 {"Talking Swamp","46633019","60151","0369258147036925","0000000000000000"},
 {"Jet Toilet","58842049","54120","0000000000000000","0000000000000000"},
 {"Metal Throat","48730009","50131","9182736455463728","6666666666662222"},
 {"Saw Ripper","26755009","03141","0000000000000000","0000000000000000"},
 {"Falling Knives","76751009","14240","0000000000000000","0000000000000000"},
 {"Robot Sneeze","55820009","06151","0000000000000000","1155228866771144"},
 {"Frog Bounce","34760019","07131","0000000000000000","0000000000000000"},
 {"Liquid Peaks","45853069","41121","1593715948262604","0000000000000000"},
 {"Square Pusher","47640009","25141","0000000000000000","0000000000000000"},
 {"Hollow Wobble","55652089","31120","0000000000000000","4444444488888888"},
 {"Envelope Biter","26732909","01051","0000000000000000","0000000000000000"},
 {"Duck Call","34620809","20061","0009000900090909","0000000000000000"},
 {"Phase Worm","55746069","71130","0000000000000000","0000000000000000"},
 {"Triplet Demon","45831029","00121","9519518408407362","1231231231231233"},
 {"Zipper Mouth","36901009","00051","0246897531024689","0000666600003333"},
 {"Slow Portal","14605087","01200","0000000000000000","0000000000000000"},
 {"Broken Modem","55940009","06051","0000000000000000","6543217865432178"},
 {"Kick Window","73601007","10031","9999000099990000","0000000000000000"},
 {"Total Filth","46978059","00151","7092581436709258","6158273461582734"}};
static const int spbT[6]={1,2,3,4,6,8};

struct Svf{float a=0,b=0,lp=0,bp=0,hp=0;
 void run(float x,float g,float k){float a1=1/(1+g*(g+k)),v3=x-b,v1=a1*a+g*a1*v3,v2=b+g*v1;a=2*v1-a;b=2*v2-b;lp=v2;bp=v1;hp=x-k*v1-v2;}};
struct Chan{ Svf s[4],s2[4],form[3]; std::vector<float> comb; int w=0; float ap[6]={},fb=0; };

struct Engine{
 float sr=44100,p[NP]={},weight[8]={},freq[2]={1000,1000},env=0,lg[2]={10,10},turnMix=1,sampHold=.5f;
 double beats=0; long long last=-1; int curStep=0; Chan ch[2];
 // smoothed values used by the display
 float vF=1000,vRes=0;
 void prepare(double s){sr=(float)s; for(auto& c:ch){c=Chan(); c.comb.assign((size_t)(sr/15)+4,0.f);} for(auto& w:weight)w=0; env=0;last=-1;turnMix=1;lg[0]=lg[1]=10;}
 static float rnd(long long n){uint32_t x=(uint32_t)n*2654435761u;x^=x>>15;x*=2246822519u;x^=x>>13;return (x&0xffffff)/16777216.f;}
 float shapeAt(int shape,double pos) const { // pos in steps
  const float c=(float)(pos/4-std::floor(pos/4));
  switch(shape){
   case 1: return .5f-.5f*std::cos(6.2831853f*c);
   case 2: return 1-std::fabs(2*c-1);
   case 3: return c;
   case 4: return 1-c;
   case 5: return c<.5f?1.f:0.f;
   case 6: return rnd((long long)std::floor(pos));
   case 7: return std::fabs(std::sin(9.42478f*c))*(1-c);
   default: return p[STEP+((int)std::floor(pos)&15)]; } }
 float g(float f) const {return std::tan(3.14159265f*f/sr);}
 static float kOf(float res){return 1.8f-res*1.73f;}

 void process(float* L,float* R,int n,float bpm){
  const int shape=(int)p[SHAPE],pol=(int)p[POL],rate=spbT[(int)p[RATE]],slope=(int)p[SLOPE],side=(int)p[SIDE];
  const double turnBeats=1<<(int)p[TURN];
  const float res=p[RES],k=kOf(res);
  const float gl=1-std::exp(-1/((.0008f+p[GLIDE]*p[GLIDE]*.2f)*sr)), xf=1-std::exp(-1/(.004f*sr));
  for(int i=0;i<n;++i){
   const double pos=beats*rate; curStep=((int)std::floor(pos+1e-6))&15;
   const float m=shapeAt(shape,pos+1e-6);
   const float mod=pol==0?m:(pol==1?2*m-1:-m);
   const float in[2]={L[i],R[i]};
   const float a=std::min(1.f,std::max(std::fabs(in[0]),std::fabs(in[1]))*2);
   env+=(a-env)*(1-std::exp(-1/((a>env?.005f:.08f)*sr)));
   const float base=std::log2(20.f)+p[CUT]*9.6f+mod*p[DEPTH]*7+env*p[FOLLOW]*5;
   int type=(int)p[STYPE+curStep]; type=type==0?(int)p[TYPE]:type-1;
   for(int t=0;t<8;++t) weight[t]+=((t==type?1.f:0.f)-weight[t])*xf;
   bool mine=true; if(side>0){ const bool even=(((long long)std::floor(beats/turnBeats+1e-6))&1)==0; mine=side==1?even:!even; }
   turnMix+=((mine?1.f:0.f)-turnMix)*xf;
   float out[2];
   for(int c=0;c<2;++c){
    Chan& h=ch[c];
    lg[c]+=(base+(c?1.f:-1.f)*p[STEREO]*.6f-lg[c])*gl;
    const float f=std::min(std::max(std::pow(2.f,lg[c]),20.f),sr*.42f); freq[c]=f;
    float x=in[c];
    x+=p[DRIVE]*(std::tanh(x*(1+8*p[DRIVE]))*.8f-x);
    float v[8]; const float gg=g(f);
    for(int t=0;t<4;++t){ h.s[t].run(x,gg,k);
     float y=t==0?h.s[t].lp:(t==1?h.s[t].hp:(t==2?h.s[t].bp*k:x-k*h.s[t].bp));
     h.s2[t].run(y,gg,1.414f);
     if(slope==1) y=t==0?h.s2[t].lp:(t==1?h.s2[t].hp:(t==2?h.s2[t].bp*1.414f:y-1.414f*h.s2[t].bp));
     v[t]=y; }
    v[4]=x+h.s[2].bp*k*res*4;
    const int len=(int)h.comb.size(); float d=std::min((float)(len-2),std::max(1.f,sr/std::max(f,20.f)));
    float rp=h.w-d; while(rp<0) rp+=len; const int r0=(int)rp; const float fr=rp-r0;
    const float dv=h.comb[r0%len]*(1-fr)+h.comb[(r0+1)%len]*fr;
    const float cf=res*.92f, cy=x+cf*dv; h.comb[h.w]=cy; h.w=(h.w+1)%len; v[5]=cy*(1-.5f*cf);
    static const float fm[3]={.9f,1.45f,3.3f}; const float vk=.25f-res*.2f; v[6]=0;
    for(int j=0;j<3;++j){ h.form[j].run(x,g(std::min(f*fm[j],sr*.42f)),vk); v[6]+=h.form[j].bp*vk*(j==2?1.2f:2.f); }
    const float ac=(gg-1)/(gg+1); float y=x+h.fb*res*.7f;
    for(int j=0;j<6;++j){ const float o=ac*y+h.ap[j]; h.ap[j]=y-ac*o; y=o; }
    h.fb=y; v[7]=.5f*(x+y);
    float wet=0; for(int t=0;t<8;++t) wet+=v[t]*weight[t];
    if(std::fabs(wet)>.9f) wet=(wet>0?1.f:-1.f)*(.9f+.6f*std::tanh((std::fabs(wet)-.9f)/.6f));
    const float mix=p[MIX]*turnMix;
    out[c]=(in[c]+(wet-in[c])*mix)*p[OUTGAIN]*p[OUTGAIN]*1.78f;
   }
   L[i]=out[0]; R[i]=out[1]; beats+=bpm/60.0/sr;
  }
  vF=freq[0]; vRes=res;
 }
 // magnitude of the wet filter at frequency hz, for the display
 float response(float hz) const {
  using C=std::complex<float>; const float k=kOf(vRes), gg=g(vF), w=std::min(hz,sr*.49f);
  const C s=C(0,std::tan(3.14159265f*w/sr)/gg), z1=std::polar(1.f,-6.2831853f*w/sr);
  C h(0,0);
  for(int t=0;t<8;++t){ if(weight[t]<.001f) continue; C v(0,0); const C den=s*s+k*s+1.f, d2=s*s+1.414f*s+1.f;
   if(t<4){ v=t==0?1.f/den:(t==1?s*s/den:(t==2?k*s/den:(s*s+1.f)/den));
    if((int)p[SLOPE]==1) v*=t==0?1.f/d2:(t==1?s*s/d2:(t==2?1.414f*s/d2:(s*s+1.f)/d2)); }
   else if(t==4) v=1.f+k*vRes*4.f*s/den;
   else if(t==5){ const float cf=vRes*.92f, d=sr/vF; v=(1-.5f*cf)/(1.f-cf*std::polar(1.f,-6.2831853f*w*d/sr)); }
   else if(t==6){ static const float fm[3]={.9f,1.45f,3.3f}; const float vk=.25f-vRes*.2f;
    for(int j=0;j<3;++j){ const C q=C(0,std::tan(3.14159265f*w/sr)/g(std::min(vF*fm[j],sr*.42f))); v+=(j==2?1.2f:2.f)*vk*q/(q*q+vk*q+1.f); } }
   else { const float ac=(gg-1)/(gg+1); const C a=(ac+z1)/(1.f+ac*z1); C A(1,0); for(int j=0;j<6;++j) A*=a;
    v=.5f*(1.f+A/(1.f-vRes*.7f*z1*A)); }
   h+=v*weight[t]; }
  return std::abs(h); }
};
}
