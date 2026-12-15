#pragma once
#include <cmath>
#include <algorithm>
#include <array>
#include <vector>
using namespace std;
constexpr int W=2244,H=2804;
constexpr float SX=W/1408.f, SY=H/1759.f, tau=6.28318530718f;
struct V{float x=0,y=0;
 V operator+(V p)const{return {x+p.x,y+p.y};}
 V operator-(V p)const{return {x-p.x,y-p.y};}
 V operator*(float q)const{return {x*q,y*q};}
 V& operator+=(V t){x+=t.x;y+=t.y;return *this;}
};
float ramp(float a,float b,float x){float t=clamp((x-a)/(b-a),0.f,1.f);return t*t*(3-2*t);}
float sq(float x){return x*x;}
float bell(float x,float y,float u,float v,float a,float b){return expf(-.5f*(sq((x-u)/a)+sq((y-v)/b)));}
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
struct Bone {array<float,NUM> w{};};
struct Params {float strength=1,head=1,hair=1,wings=1,cloth=1,tail=1,blink=1,arms=1,jewels=1;};
Params config;
struct Pose{
 float t,u,lift,sway,nod,fly,air,eye;
 Pose(float seconds):t(seconds){
  u=tau*t/6.f;
  lift=sin(2*u-.37f)+.18f*sin(u+.35f);
  sway=sin(u-.35f);
  nod=.019f*sin(u-.87f)+.005f*sin(2*u+.8f);
  fly=sin(2*u-1.04f)+.13f*sin(4*u-1.6f);
  air=sin(u-1);
  auto shut=[&](float center,float close,float open,float hold){return ramp(center-close,center,t)*(1.f-ramp(center+hold,center+hold+open,t));};
  eye=max(shut(1.72f,.138f,.232f,.05f),shut(4.81f,.10f,.178f,.025f))*config.blink;
 }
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
 V motion(float x,float y,const Bone &b)const{
  auto &w=b.w;
  float core=ramp(1015,406,y),body=ramp(1150,615,y);
  float torso=bell(x,y,720,469,122,111);
  float foot=1-w[LEGS];
  V m={foot*body*(3.9f*sway+.9f*lift),-foot*core*(3.10f*lift+.44f*sway)};
  m.x+=(x-715)*.013f*torso*lift;
  m.y-=torso*1.8f*lift;
  float headArea=ramp(438,263,y)*ramp(331,101,abs(x-718));
  float head=max(w[HEAD],headArea);
  // Keep an anatomical neck pivot, with a soft transition just above the high collar.
  V tilt=rotate(x-730,y-349,nod*config.head);
  m+=tilt*head;
  m.x+=config.head*head*(1.3f*sin(u-.6f));
  m.y+=config.head*head*(.9f*sin(u-.5f));
  m.x+=config.hair*bell(x,y,728,54,45,31)*3.2f*sin(2*u-1.52f);
  m.x+=config.hair*bell(x,y,726,211,41,33)*1.38f*sin(2*u-1.9f);
  m.x+=config.hair*bell(x,y,811,255,12,21)*1.52f*sin(2*u+1.21f);
  m.x+=config.hair*w[NEAR]*ramp(314,490,y)*1.75f*sin(2*u+.3f);
  m+=wind(x,y)*w[LONG];
  float wing=w[LEFTWING]+w[RIGHTWING];
  if(wing>.0002f){
    float side=x<710?-1.f:1.f;
    float span=clamp((x-(side<0?576:845))*side/558,0.f,1.12f);
    float f=sin(2*u-.17f*side-1.01f-.50f*span)+.15f*sin(4*u-2.63f-.33f*side);
    // The tip follows the root in roll and lags it in depth. The leading edge remains inside the canvas.
    float chord=ramp(410,792,y);
    float bend=sin(u+.3f*side-.8f*span);
    V flap=rotate(x-(side<0?576:845),y-545,-.030f*f*side);
    flap.x+=side*span*(-4.6f*f+3.5f*bend-3.2f*chord);
    flap.y+=span*(2.9f*bend-3.0f*f*chord);
    flap.x=clamp(flap.x,-5.1f,5.1f);
    m+=flap*(wing*config.wings);
  }
  if(w[LEFTARM]>.0001f){
    V arm=rotate(x-616,y-393,.012f*sin(u-.45f)+.006f*sin(2*u-.9f));
    float trail=ramp(803,1538,y),sleeve=ramp(805,300,x);
    arm+=rotate(x-426,y-863,.042f*sin(2*u-1.1f))*bell(x,y,400,962,42,76);
    m+=arm*(w[LEFTARM]*ramp(1330,807,y)*config.arms);
    m+=V{12.0f*sin(u-1.96f*trail)+5.8f*sin(2*u-2.3f*trail+.007f*x),5.f*cos(u-2.f*trail)+5.4f*sin(2*u-1.f)}*(config.cloth*trail*sleeve*w[LEFTARM]);
  }
  if(w[RIGHTARM]>.0001f){
    float hand=bell(x,y,964,468,140,94);
    V reach={3.3f*sin(u-.06f)+.84f*lift,-3.5f*sin(2*u-.7f)+1.6f*sin(u-.22f)};
    m+=(reach+rotate(x-894,y-454,.024f*sin(u-.98f)))*(w[RIGHTARM]*hand*config.arms);
    float sleeve=ramp(465,985,y);
    m+=V{5.0f*sin(u-1.15f*sleeve)+3.6f*sin(2*u-1.88f*sleeve),3.1f*cos(u-1.5f*sleeve)}*(sleeve*w[RIGHTARM]*config.cloth);
  }
  float cloth=ramp(705,1479,y)*w[SKIRT]*config.cloth;
  if(cloth>.0001f){
    float delay=(y-724)*.0022f+(x-680)*.002f;
    float free=1-.89f*bell(x,y,686,1352,64,263);
    m+=V{free*(9.9f*sin(u-delay)+4.15f*sin(2*u-1.4f*delay+1.f)),free*(4.2f*cos(u-delay)+1.f*sin(2*u-delay+.5f))}*cloth;
    m.x+=cloth*7.7f*bell(x,y,422,1369,97,93)*sin(2*u-1.9f);
    m.x+=cloth*7.1f*bell(x,y,862,1664,60,84)*sin(2*u-2.9f);
  }
  float j=bell(x,y,815,694,38,24);
  m+=V{2.2f*sin(2*u-.96f),.91f*cos(2*u-.55f)}*(j*config.jewels);
  return m*config.strength;
 }
 // Separate foreground surfaces follow their own articulated controls.
 V overlay(int kind,float x,float y,V m)const{
  if(kind==1){
    float h=ramp(1070,1280,y);
    float s=clamp((1216-x)/388,0.f,1.f);
    float ix=sin(u-.87f-.91f*s),sub=sin(2*u-1.05f-1.85f*s);
    V tail={10.4f*ix+3.8f*sub,6.7f*sin(u-.3f-1.6f*s)-2.9f*cos(2*u-1.47f*s)};
    tail+=rotate(x-1044,y-1360,.045f*sin(u-1.59f))*s;
    tail+=rotate(x-845,y-1450,.104f*sin(u-2.1f)+.038f*sin(2*u-2.23f))*ramp(1400,1544,y);
    return m*(1-h)+tail*(h*config.tail*config.strength);
  }
  if(kind==2){
    float a=(.066f*sin(2*u-1.43f)+.018f*sin(u-.42f))*config.jewels;
    return m+rotate(x-810,y-742,a)*(config.strength*ramp(738,773,y));
  }
  if(kind>=3&&kind<=6){
    float j=kind-3;
    return m+V{(4-j*.55f)*cos(u-1.2f*j), (6-j)*sin(2*u-1.35f*j)}*(config.strength*config.hair);
  }
  if(kind==7){
    float q=ramp(482,574,y);
    return m+V{4.6f*cos(2*u-1.7f),4.3f*sin(2*u-1.7f)}*(config.hair*q*config.strength);
  }
  return m;
 }
};
