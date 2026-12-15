#pragma once
#include <cmath>
#include <algorithm>
#include <array>
#include <vector>
#include <utility>
#include <initializer_list>
using namespace std;
constexpr int W=2244,H=2804;
constexpr float SX=W/1408.f, SY=H/1759.f, tau=6.28318530718f, DEG=.0174532925f;
struct V{float x=0,y=0;
 V operator+(V p)const{return {x+p.x,y+p.y};}
 V operator-(V p)const{return {x-p.x,y-p.y};}
 V operator*(float q)const{return {x*q,y*q};}
 V& operator+=(V t){x+=t.x;y+=t.y;return *this;}
};
float ramp(float a,float b,float x){float t=clamp((x-a)/(b-a),0.f,1.f);return t*t*(3-2*t);}
float sq(float x){return x*x;}
float bell(float x,float y,float u,float v,float a,float b){return expf(-.5f*(sq((x-u)/a)+sq((y-v)/b)));}
// Displacement produced by turning (x,y) about the origin; positive angles turn clockwise on screen.
V rotate(float x,float y,float a){return {x*(cosf(a)-1)-y*sinf(a),x*sinf(a)+y*(cosf(a)-1)};}
enum Family{ANCHOR,HEAD,LONG,LEFTWING,RIGHTWING,DRAPE,SKIRT,LEGS,LEFTARM,RIGHTARM,NEAR,NUM};
int family(int n){
 if(n<=24 || (n>=31&&n<=42))return LONG;
 if(n<=30)return n%2?LEFTWING:RIGHTWING;
 if(n>=46&&n<=49)return LEGS;
 if(n>=43&&n<=51)return SKIRT;
 if(n>=66&&n<=75)return LEFTARM;
 if((n>=76&&n<=83)||n==87)return RIGHTARM;
 if(n>=84&&n<=86)return NEAR;
 if(n>=88&&n<=107)return HEAD;
 return ANCHOR;
}
// Blended weights are sampled from the labelled mesh, never from the brightness of the drawing.
struct Bone {
 array<float,NUM> w{};
 // Wide (about 100 px) blur of the wing, left-arm and right-arm weights. Large turns use them on the
 // nearby hair, so the strain of a big move spreads over a broad band instead of tearing at the contour.
 float wing=0,larm=0,rarm=0;
};
struct Params {float strength=1,head=1,hair=1,wings=1,cloth=1,tail=1,blink=1,arms=1,jewels=1;};
Params config;

// ---------------------------------------------------------------------------
// 27-second choreography on the climax of the music clip (clip time = song time - 52 s).
// The climax starts at T0 and is counted in 3.2 s groups: kick +0, snare +0.8, kicks +1.2 and +1.8,
// snare +2.4, then 0.8 s open. Body and arms change only at group boundaries; the drums are answered by
// wings (first kick), tail (the two middle kicks) and tassels (snares). Every channel is exactly zero at
// t = 0 and from END on, so the first and the last frames are the original drawing and the film loops.
namespace tl{
// END sits just before frame 806 (26.867 s), so frames 806-809 are exactly the drawing before the loop.
constexpr float DUR=27.f, END=26.85f, FADE=26.4f, RATE=240.f, BAR=3.2f, T0=1.285f;
constexpr int NS=int(DUR*RATE)+8;
inline float U(float n){return T0+BAR*n;}
inline float c01(float x){return x<0?0:x>1?1:x;}
// Symmetric C2 ease, and the "elegant" one: about 30% of the time accelerating, the rest landing.
inline float smooth(float s){s=c01(s);return s*s*s*(s*(6*s-15)+10);}
inline float glide(float s){s=c01(s);float g=1-powf(1-s,1.5f);return g*g*(3-2*g);}
struct Key{float t,v;};
inline float keys(float t,initializer_list<Key> k){
 auto a=k.begin();int n=int(k.size());
 if(t<=a[0].t)return a[0].v;
 for(int i=0;i+1<n;i++)if(t<a[i+1].t)return a[i].v+(a[i+1].v-a[i].v)*glide((t-a[i].t)/(a[i+1].t-a[i].t));
 return a[n-1].v;
}
inline float bump(float t,float a,float b,float c){return glide((t-a)/(b-a))*(1-smooth((t-b)/(c-b)));}
// One closed swing over [a, a+len]: starts and ends at rest.
inline float wave(float t,float a,float len){return sinf(tau*smooth((t-a)/len));}
enum Ch{SINK,LEAN,BREATH,TILT,NOD,RARM,RREACH,RWRIST,RSCALE,LARM,LFORE,LWRIST,
 SWEEPL,SWEEPR,FOLD,WIND,GOUT,GX,GY,HEM,SLEEVEL,SLEEVER,CURL,ZOOM,EYE,AMP,
 TAIL,TASSEL,LEAN_S,TILT_S,RARM_S,LARM_S,LFORE_S,NCH};
struct Timeline{
 vector<float> v[NCH];
 float at(int c,float t)const{
  float f=t*RATE;if(f<=0)return v[c][0];
  int i=int(f);if(i>=NS-1)return v[c][NS-1];
  f-=i;return v[c][i]*(1-f)+v[c][i+1]*f;
 }
 // Inertial copy of a channel: a damped spring chasing it (drag, slight overshoot, settle).
 void follow(int src,int dst,float hz,float zeta){
  float w=tau*hz,x=0,vel=0,dt=1/RATE;
  for(int i=0;i<NS;i++){vel+=(w*w*(v[src][i]-x)-2*zeta*w*vel)*dt;x+=vel*dt;v[dst][i]=x;}
 }
 // Damped ringing struck at the given times; a unit strike peaks at about 1.
 void ring(int dst,float hz,float zeta,vector<pair<float,float>> hits){
  sort(hits.begin(),hits.end());
  float w=tau*hz,dt=1/RATE,peak=0;
  for(float x=0,vel=1,i=0;i<RATE*4;i++){vel+=(-w*w*x-2*zeta*w*vel)*dt;x+=vel*dt;peak=max(peak,x);}
  float x=0,vel=0;size_t h=0;
  for(int i=0;i<NS;i++){
   while(h<hits.size()&&hits[h].first<=i/RATE)vel+=hits[h++].second/peak;
   vel+=(-w*w*x-2*zeta*w*vel)*dt;x+=vel*dt;v[dst][i]=x;
  }
 }
 Timeline(){
  for(auto &c:v)c.assign(NS,0.f);
  const float u0=U(0),u1=U(1),u2=U(2),u3=U(3),u4=U(4),u5=U(5),u6=U(6),u7=U(7),u8=U(8),L=.17f,PI=tau/2;
  for(int i=0;i<NS;i++){
   float t=i/RATE;
   // Body. Sink in px (+ down); lean in degrees about the waist (+ toward screen right).
   v[SINK][i]=keys(t,{{0,0},{.8f,5},{.95f,5},{u0,.5f},{2.4f,0},{u1,0},{5.6f,2},{u2+.4f,0},{u3,0},{u3+2.4f,-4},{u4,-4},
     {u4+1.2f,-2},{u6,-2},{u6+1.6f,-3},{u6+2.4f,-6},{u7,-6},{u7+2.3f,0},{26.585f,2},{END,0}});
   v[LEAN][i]=keys(t,{{0,0},{u0,0},{u1,.4f},{u1+2.4f,1.5f},{u2,1.5f},{u3,.3f},{u3+2.4f,.5f},{u4,.5f},{u4+2.4f,-2.5f},
     {u5,-2.5f},{u5+2.4f,.8f},{u6,.8f},{u6+1.6f,.6f},{u6+2.4f,0},{u7,0},{u7+1.f,.4f},{u8-.6f,0}});
   // Breath leads: the chest rises just before the big downbeats.
   float br=bump(t,.95f,u0,u0+1.5f)+bump(t,u4-.6f,u4+.05f,u4+2.2f)+bump(t,u6+1.9f,u6+2.4f,u7+1.4f);
   for(int n:{1,2,3,5,7})br+=.45f*bump(t,U(n)-.55f,U(n)+.05f,U(n)+2.f);
   v[BREATH][i]=br;
   // Head roll toward the leading hand, five frames behind it; nod (+ down, crown more than chin).
   v[TILT][i]=keys(t,{{0,0},{u0+L,0},{u0+2.4f+L,3},{u1+L,3},{u1+2.4f+L,1.5f},{u2,1.5f},{u3,1},{u3+2.4f+L,2.5f},{u4+L,2.5f},
     {u4+2.4f+L,-4},{u5,-4},{u5+2.4f+L,3},{u6,3},{u6+1.6f,2},{u6+2.4f+L,0},{u7,0},{u7+1.f,1},{u8-.6f,0}})
     +2*wave(t,u2+L,BAR);
   v[NOD][i]=keys(t,{{0,0},{.8f,6},{1.f,6},{u0,0},{u1,0},{u1+2.4f,2.5f},{u2+.8f,0},{u6+1.6f,0},{u6+2.4f,-6},{u7,-6},{u7+1.3f,0}});
   // Right arm, the one offered toward the viewer: raise about the shoulder (deg), reach along the
   // forearm (px), wrist roll (deg, + fingers up) and size of the hand (+ toward the viewer).
   float th=tau*smooth((t-(u0+2.4f))/.8f);                  // small wrist circle in the first hold
   v[RARM][i]=keys(t,{{0,0},{.8f,-2},{u0,-2},{u0+2.4f,12},{u1,12},{u1+2.4f,-3},{u2,-3},{u3,-3},{u3+2.4f,10},{u4,10},
     {u4+1.9f,2},{u5,2},{u5+2.4f,11},{u6,11},{u6+1.6f,12.5f},{u6+2.4f,18},{u7,18},{u7+2.3f,0}})
     +4*sinf(2*tau*smooth((t-u2)/BAR))+1.5f*sinf(th);
   v[RREACH][i]=keys(t,{{0,0},{u0,0},{u0+.9f,15},{u0+2.4f,5},{u1,5},{u1+2.4f,12},{u2,12},{u3,12},{u3+2.4f,6},{u4,6},
     {u4+1.9f,-20},{u5,-20},{u5+2.4f,8},{u6,8},{u6+2.4f,14},{u7,14},{u7+2.3f,0}})
     +32*wave(t,u2,BAR)+4*(cosf(th)-1)+10*sinf(tau*(t-u7)/1.6f)*sq(sinf(PI*c01((t-u7)/2.3f)));
   v[RWRIST][i]=keys(t,{{0,0},{.8f,-5},{u0,-5},{u0+2.4f,12},{u1,12},{u1+2.4f,-10},{u2,-10},{u3,-4},{u3+2.4f,6},{u4,6},
     {u4+1.9f,-6},{u5,-6},{u5+2.4f,10},{u6,10},{u6+2.4f,14},{u7,14},{u7+2.3f,0}})
     +5*wave(t,u2+.27f,BAR)+3*sinf(th);
   v[RSCALE][i]=keys(t,{{0,0},{.8f,-.03f},{u0,-.03f},{u0+2.4f,.04f},{u1,.04f},{u1+2.4f,0},{u3,0},{u3+2.4f,.03f},{u4,.03f},
     {u4+1.9f,-.03f},{u5,-.03f},{u5+2.4f,.03f},{u6,.03f},{u6+2.4f,.05f},{u7,.05f},{u7+2.3f,0}});
   // Left arm, hanging with the bracelet: shoulder abduction and forearm lift (deg, + outward and up),
   // wrist (deg, + fingers outward). It falls back later than the right one.
   v[LARM][i]=keys(t,{{0,0},{u3,0},{u3+2.4f,1},{u4,1},{u4+2.4f,2.5f},{u5,2.5f},{u5+2.1f,1.5f},{u6,1.5f},{u6+1.6f,2},{u6+2.2f,3},{u7,3},{u7+2.6f,0}});
   v[LFORE][i]=keys(t,{{0,0},{u3,0},{u3+2.4f,3},{u4,3},{u4+2.4f,7.5f},{u5,7.5f},{u5+2.1f,5},{u6,5},{u6+1.6f,6},{u6+2.2f,9},{u7,9},{u7+2.6f,0}});
   v[LWRIST][i]=8*bump(t,u1+1.6f,u1+2.f,u1+2.9f)
     +keys(t,{{0,0},{u4+1.6f,0},{u4+2.4f,10},{u5,10},{u5+2.1f,0},{u6,0},{u6+2.2f,8},{u7,8},{u7+2.4f,0}})
     +14*wave(t,u5,1.4f);
   // Wings sweep down and in on the first kick of a group, heaviest at phrase starts; the apex sweep is
   // the slowest and largest. They never open further than the drawing, which already touches the frame.
   auto sweep=[&](float t2){auto b=[&](float t0,float a,float d,float r){return a*bump(t2,t0,t0+d,t0+d+r);};
     return b(u0,3.5f,.32f,1.5f)+b(u1,1.8f,.3f,1.2f)+b(u2,1.8f,.3f,1.2f)+b(u3,1.2f,.3f,1.f)+b(u4,5,.38f,1.8f)+b(u5,2.2f,.3f,1.3f)
       +b(u6+2.4f,6.5f,.533f,1.6f)+b(25.485f,1.2f,.15f,.45f);};
   v[SWEEPL][i]=sweep(t);v[SWEEPR][i]=.94f*sweep(t-.05f);
   v[FOLD][i]=keys(t,{{0,0},{.8f,.015f},{u0-.1f,.015f},{u0+.15f,0},{u3,0},{u3+2.4f,.035f},{u4,.04f},{u4+.35f,0}});
   // Hair: the wind, then three gusts - burst outward, fling to the upper left, float up.
   v[WIND][i]=keys(t,{{0,0},{.4f,.15f},{u0,.15f},{u0+.35f,1},{u3+2.4f,1},{u3+2.7f,.4f},{u4,.4f},{u4+.3f,1.1f},{u6,1},{u6+.4f,.6f},
     {u6+1.6f,.6f},{u6+2.4f,1.15f},{u7,1},{u8,0}});
   v[GOUT][i]=25*bump(t,u0,u0+.45f,u0+2.4f);
   v[GX][i]=-30*bump(t,u4,u4+.55f,u4+2.9f);
   v[GY][i]=-4*bump(t,u4,u4+.55f,u4+2.9f)-18*bump(t,u6+1.9f,u6+2.7f,u7+1.3f);
   // Liveliness of the idle cloth, wing and tail motion: 30% gathering, 70% phrase A, full phrase B.
   v[AMP][i]=keys(t,{{0,0},{.4f,.3f},{u0,.3f},{u0+.4f,.7f},{u4,.7f},{u4+.4f,1},{u6+2.4f,1.1f},{u7,1},{u8,0}});
   v[HEM][i]=12*bump(t,u0,u0+.4f,u0+1.9f)+14*bump(t,u4,u4+.5f,u4+2.2f)+10*bump(t,u6+2.4f,u6+2.9f,u7+1.5f);
   v[SLEEVEL][i]=keys(t,{{0,0},{u3,0},{u3+2.4f,45},{u4,45},{u4+1.2f,130},{u4+2.4f,110},{u5,100},{u5+2.1f,70},{u6,70},
     {u6+1.6f,75},{u6+2.4f,120},{u7,110},{u8-.6f,0}});
   v[SLEEVER][i]=keys(t,{{0,0},{u0,0},{u0+2.4f,15},{u1,15},{u1+2.4f,6},{u3,6},{u3+2.4f,18},{u4,18},{u4+1.9f,6},{u5,6},
     {u5+2.4f,20},{u6,20},{u6+2.4f,30},{u7,30},{u7+2.3f,0}});
   v[CURL][i]=bump(t,u3+1.8f,u3+2.1f,u3+3.f)+.8f*bump(t,25.485f,25.75f,26.5f);
   // Camera pulls back a little for phrase B so horns and wing tips keep a margin, then returns.
   v[ZOOM][i]=keys(t,{{0,0},{u3,0},{u4,.035f},{u6+1.6f,.035f},{u6+2.4f,.045f},{u7,.045f},{u8-.6f,0}});
   // Eyes: blinks only in three open bars; half closed at the apex.
   auto blink=[&](float c,float close,float hold,float open){return ramp(c-close,c,t)*(1-ramp(c+hold,c+hold+open,t));};
   v[EYE][i]=max(max(blink(4.32f,.12f,.03f,.15f),blink(10.72f,.12f,.03f,.15f)),
     max(blink(17.12f,.12f,.03f,.15f),keys(t,{{0,0},{22.3f,0},{23.f,.5f},{u7,.5f},{24.085f,0}})));
  }
  follow(LEAN,LEAN_S,.8f,.55f);follow(TILT,TILT_S,1.f,.55f);
  follow(RARM,RARM_S,1.1f,.6f);follow(LARM,LARM_S,.85f,.5f);follow(LFORE,LFORE_S,.85f,.5f);
  vector<pair<float,float>> kicks,snares{{.685f,.35f},{1.085f,.35f}};
  const float tailA[8]={.7f,.7f,.7f,.7f,1,1,.4f,.5f},tasA[8]={.7f,.7f,.7f,.7f,1,1,.5f,.6f};
  for(int n=0;n<8;n++){
   kicks.push_back({U(n)+1.2f,tailA[n]});kicks.push_back({U(n)+1.8f,.8f*tailA[n]});
   snares.push_back({U(n)+.8f,n==6?.3f:tasA[n]});if(n<7)snares.push_back({U(n)+2.4f,tasA[n]});
  }
  ring(TAIL,.7f,.35f,kicks);ring(TASSEL,1.25f,.22f,snares);
  for(int c=0;c<NCH;c++)for(int i=0;i<NS;i++){
   float t=i/RATE;
   if(t>=END)v[c][i]=0;
   else if(t>FADE&&c!=EYE)v[c][i]*=1-smooth((t-FADE)/(END-FADE));
  }
 }
};
}
const tl::Timeline TL;

struct Pose{
 float t,u,eye,fade,c[tl::NCH];
 Pose(float seconds):t(seconds){
  for(int k=0;k<tl::NCH;k++)c[k]=TL.at(k,t);
  // Delayed reads look back at moments before the ending fade; fade them with the present.
  fade=t>=tl::END?0:1-tl::smooth((t-tl::FADE)/(tl::END-tl::FADE));
  u=tau*(t-tl::T0)/6.4f;                  // idle cycles lock to two music groups
  eye=min(1.f,c[tl::EYE]*config.blink);
 }
 float at(int k,float lag)const{return lag<=0?c[k]:TL.at(k,t-lag)*fade;}
 // Coordinates are in the 1408 × 1759 drawing's local space.
 V wind(float x,float y)const{
  float L=x<715?1:-1, d=fabs(x-716),distance=hypotf((x-719)*.87f,y-255);
  float s=ramp(54,415,d)*(.68f+.32f*ramp(250,670,d));
  float lag=.0021f*distance+.0011f*y+.21f*L;
  float a=(11.7f*sin(u-lag)+4.6f*sin(2*u-1.6f*lag+.007f*y+L*.7f));
  float b=5.9f*sin(2*u-lag+.005f*x)+3.6f*cos(u-lag+L);
  float tight=.74f+.30f*ramp(370,734,y);
  V drift={s*a*tight,s*b};
  auto loop=[&](float cx,float cy,float width,float height,float phase,float ax,float ay){
    float r=bell(x,y,cx,cy,width,height);
    return (V{ax*sin(2*u-phase),ay*cos(2*u-phase+.32f)}+rotate(x-cx,y-cy,.07f*sin(u-phase)))*r;
  };
  drift+=loop(464,110,153,126,.61,8.5,9.4);
  drift+=loop(274,271,111,119,1.83,5.6,6.8);
  drift+=loop(126,407,139,96,2.24,8.8,5);
  drift+=loop(338,562,131,84,3.21,6.2,6.4);
  drift+=loop(180,894,143,143,4.28,10.8,9.7);
  drift+=loop(143,1042,67,58,5.34,4,6.5);
  drift+=loop(1090,283,124,109,2.09,10.2,8.7);
  drift+=loop(1267,444,99,125,3.41,7.3,8.1);
  drift+=loop(1075,667,98,128,2.26,7.0,7.1);
  drift+=loop(1174,867,113,109,3.99,9,7.8);
  drift+=loop(1252,978,136,104,4.65,7.2,8.1);
  return drift*config.hair;
 }
 // Ground displacement. Takes local coordinates, works in canvas pixels, returns local units.
 V motion(float x,float y,const Bone &b)const{
  using namespace tl;
  auto &w=b.w;
  const float X=x*SX,Y=y*SY,amp=c[AMP];
  V D;
  float foot=1-w[LEGS];
  float bodyW=ramp(1833,980,Y)*foot;
  // Upper body: lean about the waist (the hips counter by themselves below the pivot) and sink.
  D+=rotate(X-1159,Y-1062,c[LEAN]*DEG)*bodyW;
  D.y+=c[SINK]*bodyW;
  // Breath: the chest lifts and opens a little.
  float core=ramp(1618,647,Y)*foot,torso=bell(X,Y,1148,748,194,177),br=c[BREATH];
  D.y-=(2.2f*core+2.4f*torso)*br;   // the chest rises more than the head, which sits near the top edge
  D.x+=(X-1140)*.012f*torso*br;
  // Head: roll about the neck; the loose hair of the head area trails it; the nod tips the crown.
  float headArea=ramp(438,263,y)*ramp(331,101,fabsf(x-718));
  float head=max(w[HEAD],headArea);
  float tilt=c[TILT]*DEG*config.head;
  D+=rotate(X-1163,Y-556,tilt)*head;
  float loose=max(0.f,head-w[HEAD]);
  if(loose>1e-4f)D+=(rotate(X-1163,Y-556,at(TILT_S,.08f)*DEG*config.head)-rotate(X-1163,Y-556,tilt))*(.6f*loose);
  D.y+=c[NOD]*config.head*head*ramp(560,180,Y);
  D+=V{1.3f*sinf(u-.6f)*SX,.9f*sinf(u-.5f)*SY}*(.7f*amp*config.head*head);
  // Hair: the wind field, gusts that reach longer strands later, and inertia against the lean.
  float hs=config.hair*amp;
  D.x+=SX*hs*(bell(x,y,728,54,45,31)*3.2f*sinf(2*u-1.52f)+bell(x,y,726,211,41,33)*1.38f*sinf(2*u-1.9f)
      +bell(x,y,811,255,12,21)*1.52f*sinf(2*u+1.21f)+w[NEAR]*ramp(314,490,y)*1.75f*sinf(2*u+.3f));
  float hairW=(w[LONG]+.6f*w[NEAR])*config.hair, loose2=w[LONG]+w[NEAR];
  if(hairW>1e-4f){
   V idle=wind(x,y);
   D+=V{idle.x*SX,idle.y*SY}*(w[LONG]*c[WIND]*1.35f);
   float dx=X-1160,dy=Y-330,d=hypotf(dx,.8f*dy);
   float flex=ramp(110,720,d)*hairW*(1-.6f*b.wing),lag=.04f+.5f*ramp(150,1400,d);   // locks over a wing ride with it
   float r=max(1.f,hypotf(dx,.45f*dy));
   D+=V{dx/r,.45f*dy/r}*(at(GOUT,lag)*flex);
   D+=V{at(GX,lag),at(GY,lag)*ramp(1250,850,Y)}*flex;   // the apex lift raises the crown hair, not the locks under the wings
   D+=(rotate(X-1159,Y-1062,at(LEAN_S,lag)*DEG)-rotate(X-1159,Y-1062,c[LEAN]*DEG))*(bodyW*flex);
  }
  // Wings: sweep about the root, stiff near the body and free toward the tip; fold toward the root.
  float wing=w[LEFTWING]+w[RIGHTWING]+.7f*b.wing*loose2;
  if(wing>2e-4f){
   float side=X<1132?-1.f:1.f;
   V R=side<0?V{918,869}:V{1347,869};
   float span=clamp((X-R.x)*side/890.f,0.f,1.15f),f=powf(span,1.6f),lag=.06f*span;
   float sw=(side<0?at(SWEEPL,lag):at(SWEEPR,lag))*DEG,fold=at(FOLD,lag);
   V Wd=rotate(X-R.x,Y-R.y,side*sw)*f+V{-(X-R.x)*fold,-(Y-R.y)*fold*.5f}*f;
   // The original idle flap in local units, kept inside the canvas.
   float s2=x<710?-1.f:1.f;
   float sp=clamp((x-(s2<0?576:845))*s2/558,0.f,1.12f);
   float fl=sinf(2*u-.17f*s2-1.01f-.50f*sp)+.15f*sinf(4*u-2.63f-.33f*s2);
   float chord=ramp(410,792,y),bend=sinf(u+.3f*s2-.8f*sp);
   V flap=rotate(x-(s2<0?576:845),y-545,-.030f*fl*s2);
   flap.x+=s2*sp*(-4.6f*fl+3.5f*bend-3.2f*chord);
   flap.y+=sp*(2.9f*bend-3.0f*fl*chord);
   flap.x=clamp(flap.x,-5.1f,5.1f);
   Wd+=V{flap.x*SX,flap.y*SY}*amp;
   D+=Wd*(wing*config.wings);
  }
  // Left arm: shoulder abduction, forearm lift about the elbow inside the sleeve; the long sleeve hangs,
  // follows later and blooms outward and upward into the white around it.
  if(w[LEFTARM]+b.larm>1e-4f){
   float wl=(w[LEFTARM]+.85f*b.larm*loose2)*config.arms;
   const V S={1035,640},E0={880,1045},Wr={668,1418};
   float lagC=.1f+.5f*ramp(1350,2550,Y)+.12f*ramp(700,250,X);
   float a1=c[LARM]*DEG,a2=c[LFORE]*DEG,c1=at(LARM_S,lagC)*DEG,c2=at(LFORE_S,lagC)*DEG;
   V ew=Wr-E0;float len2=ew.x*ew.x+ew.y*ew.y;
   float s=((X-E0.x)*ew.x+(Y-E0.y)*ew.y)/len2,sc=clamp(s,0.f,1.f);
   float perp=hypotf(X-(E0.x+ew.x*sc),Y-(E0.y+ew.y*sc));
   float fore=ramp(-.6f,.3f,s)*ramp(330,60,perp);
   float upper=ramp(1250,880,Y)*ramp(700,880,X);
   float rigid=max(fore,upper);
   auto arm=[&](float t1,float t2,float fw){
    V d=rotate(X-S.x,Y-S.y,t1);
    V e=E0+rotate(E0.x-S.x,E0.y-S.y,t1);
    d+=rotate(X+d.x-e.x,Y+d.y-e.y,t2)*fw;
    return d;
   };
   // The free drape does not turn with the arm: it hangs from the wrist and follows its travel, later
   // and less the lower it falls.
   auto wristMove=[&](float t1,float t2){
    V d=rotate(Wr.x-S.x,Wr.y-S.y,t1);
    V e=E0+rotate(E0.x-S.x,E0.y-S.y,t1);
    return d+rotate(Wr.x+d.x-e.x,Wr.y+d.y-e.y,t2);
   };
   float hang=1-.72f*ramp(1350,2600,Y);
   V dr=arm(a1,a2,fore),dc=wristMove(c1,c2)*hang;
   dc.x*=.5f;            // the drape mostly lifts; it does not slide sideways over the hair behind it
   D+=(dr*rigid+dc*(1-rigid))*wl;
   // Only the free hem below the hair ends flares, outward into the white.
   float hem=ramp(1760,2480,Y)*ramp(1000,450,X);
   D+=V{-.55f,-.83f}*(at(SLEEVEL,.12f+.4f*ramp(1760,2600,Y))*hem*w[LEFTARM]*config.cloth);
   float trail=ramp(803,1538,y),sleeve=ramp(805,300,x);
   V wv={12.0f*sinf(u-1.96f*trail)+5.8f*sinf(2*u-2.3f*trail+.007f*x),5.f*cosf(u-2.f*trail)+5.4f*sinf(2*u-1.f)};
   D+=V{wv.x*SX,wv.y*SY}*(1.3f*config.cloth*trail*sleeve*wl*amp);
  }
  // Right arm: raise about the shoulder under the rose, reach along the foreshortened forearm; the
  // hanging sleeve follows later and lifts its free hem.
  if(w[RIGHTARM]+b.rarm>1e-4f){
   float wr=(w[RIGHTARM]+.5f*b.rarm*loose2)*config.arms;
   const V S={1300,650};
   float hang=1-.8f*ramp(820,1900,Y),lag=.06f+.45f*ramp(820,1900,Y);
   float rigid=ramp(1080,840,Y);
   float along=ramp(0,115,(X-1335)*.949f+(Y-712)*.314f);
   V arm=(rotate(X-S.x,Y-S.y,-c[RARM]*DEG)+V{.949f,.314f}*(c[RREACH]*along))*rigid;
   // The hanging sleeve follows the wrist it hangs from (1440,780), later and less toward the hem.
   const V A={1440,780};
   V hangMove=rotate(A.x-S.x,A.y-S.y,-at(RARM_S,lag)*DEG)+V{.949f,.314f}*(.5f*at(RREACH,lag));
   arm+=hangMove*((1-rigid)*hang);
   D+=arm*wr;
   float hem=ramp(1250,1850,Y);
   D+=V{.35f,-.94f}*(at(SLEEVER,.15f+.3f*hem)*hem*wr*config.cloth);
   float sleeve=ramp(465,985,y);
   V wv={5.0f*sinf(u-1.15f*sleeve)+3.6f*sinf(2*u-1.88f*sleeve),3.1f*cosf(u-1.5f*sleeve)};
   D+=V{wv.x*SX,wv.y*SY}*(1.3f*sleeve*wr*config.cloth*amp);
  }
  // Skirt: the flutter, the hem lifted by the big downbeats and swinging after the lean.
  float cloth=ramp(1124,2358,Y)*w[SKIRT]*config.cloth;
  if(cloth>1e-4f){
   float delay=(y-724)*.0022f+(x-680)*.002f;
   float free=1-.89f*bell(x,y,686,1352,64,263);
   V f={free*(9.9f*sinf(u-delay)+4.15f*sinf(2*u-1.4f*delay+1.f)),free*(4.2f*cosf(u-delay)+1.f*sinf(2*u-delay+.5f))};
   f.x+=7.7f*bell(x,y,422,1369,97,93)*sinf(2*u-1.9f)+7.1f*bell(x,y,862,1664,60,84)*sinf(2*u-2.9f);
   D+=V{f.x*SX,f.y*SY}*(1.25f*cloth*amp);
   float hemw=ramp(1800,2500,Y)*w[SKIRT]*config.cloth;
   D.y-=at(HEM,.3f*ramp(1800,2500,Y))*hemw;
   D.x+=at(LEAN_S,.35f)*DEG*300.f*hemw;
  }
  // Tassels and chains answer only the snares.
  float tas=c[TASSEL]*config.jewels*DEG;
  D+=rotate(X-1290,Y-1060,1.2f*tas)*bell(X,Y,1299,1106,61,38);
  D+=rotate(X-1261,Y-1150,at(TASSEL,.05f)*config.jewels*DEG)*(bell(X,Y,1261,1250,110,70)*w[ANCHOR]);
  D+=rotate(X-978,Y-1065,at(TASSEL,.08f)*config.jewels*DEG)*(bell(X,Y,978,1200,60,90)*w[ANCHOR]);
  D+=rotate(X-1302,Y-304,1.5f*at(TASSEL,.1f)*config.jewels*DEG)*bell(X,Y,1302,372,18,60);
  return V{D.x/SX,D.y/SY}*config.strength;
 }
 // Separate surfaces that follow the ground with their own articulated controls (local units).
 V overlay(int kind,float x,float y,V m)const{
  using namespace tl;
  float amp=c[AMP];
  if(kind==1){
    float h=ramp(1070,1280,y);
    float s=clamp((1216-x)/388,0.f,1.f);
    float ix=sinf(u-.87f-.91f*s),sub=sinf(2*u-1.05f-1.85f*s);
    V tail={10.4f*ix+3.8f*sub,6.7f*sinf(u-.3f-1.6f*s)-2.9f*cosf(2*u-1.47f*s)};
    tail+=rotate(x-1044,y-1360,.045f*sinf(u-1.59f))*s;
    tail+=rotate(x-845,y-1450,.104f*sinf(u-2.1f)+.038f*sinf(2*u-2.23f))*ramp(1400,1544,y);
    tail=tail*(1.2f*amp);
    // The two middle kicks travel from the root to the tip in about 0.6 s; the tip hooks in twice.
    tail+=rotate(x-1044,y-1360,.11f*at(TAIL,.6f*s))*s;
    tail+=rotate(x-845,y-1450,-.16f*at(CURL,.15f))*ramp(1400,1544,y);
    return m*(1-h)+tail*(h*config.tail*config.strength);
  }
  if(kind==2){
    float a=(1.1f*at(TASSEL,.12f)*DEG+.012f*amp*sinf(u-.42f))*config.jewels;
    return m+rotate(x-810,y-742,a)*(config.strength*ramp(738,773,y));
  }
  if(kind==7){
    float q=ramp(482,574,y);
    return m+V{4.6f*cosf(2*u-1.7f),4.3f*sinf(2*u-1.7f)}*(config.hair*q*config.strength*c[WIND]);
  }
  return m;   // front copies ride exactly on the ground
 }
 // Detached hands turn about their wrists on top of the ground's own turn there.
 // Right: + wrist = fingers up; the hand trails a rising arm and its fingertips land last.
 float handRoll(int kind)const{
  using namespace tl;
  float k=config.strength*config.arms*DEG;
  if(kind==8)return k*(-c[RWRIST]+.5f*(c[RARM]-c[RARM_S]));
  return k*(c[LWRIST]-.6f*(c[LFORE]+c[LARM]-c[LFORE_S]-c[LARM_S]));
 }
 float handScale(int kind)const{return kind==8?1+c[tl::RSCALE]*config.strength*config.arms:1.f;}
 // Petals 108-111 are carried off by the wind of the left sleeve, circle the left side of the head and
 // come back home before the end. Canvas pixels; ride is how much they still sit on the moving hair.
 struct Flight{V c,d;float a,fx,ride;};
 Flight petal(int i)const{
  static const V C[4]={{700.5f,454.5f},{768,500.5f},{806.5f,573},{813,666.5f}};
  const int turns[4]={1,-1,1,-2},flips[4]={2,3,2,3};
  float t0=14.385f+.2f*i,t1=26.285f-.2f*(3-i);
  float p=(t<=t0||t>=t1)?0:tl::smooth((t-t0)/(t1-t0)),e=sq(sinf(tau/2*p));   // exactly home outside the flight
  float rx=190-15.f*i,ry=160+10.f*i;
  V d={-rx*sinf(tau*p)+25*sinf(2*tau*p+i)*e,ry*(cosf(tau*p)-1)+18*sinf(3*tau*p+2*i)*e};
  float j=i;
  d+=V{(4-j*.55f)*cosf(u-1.2f*j)*SX,(6-j)*sinf(2*u-1.35f*j)*SY}*(c[tl::AMP]*config.hair);
  float fx=cosf(tau*flips[i]*p);
  if(fabsf(fx)<.14f)fx=fx<0?-.14f:.14f;
  float s=config.strength;
  return {C[i],d*s,tau*turns[i]*p*s,1+(fx-1)*s,1-e};
 }
};
