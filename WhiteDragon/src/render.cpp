#include "rig.hpp"
#include <cstdio>
#include <fstream>
#include <string>
#include <iostream>
#include <cstdint>
#include <chrono>
using namespace std;
using Byte=unsigned char;
using C=float __attribute__((vector_size(16)));
struct RGBA{Byte r,g,b,a;};
C color(RGBA c){return C{float(c.r),float(c.g),float(c.b),float(c.a)};}
C white={255,255,255,255},clear={0,0,0,0};
template<class T>vector<T> load(const string &s,int n){
 vector<T> v(n);ifstream fin("build/"+s,ios::binary);
 fin.read((char*)v.data(),n*sizeof(T)); if(!fin)throw runtime_error("Missing data: "+s);
 return v;
}
template<class T>bool optional(const string &s,int n,vector<T> &v){
 ifstream fin("build/"+s,ios::binary);if(!fin)return false;
 v.resize(n);fin.read((char*)v.data(),n*sizeof(T));if(!fin){v.clear();return false;}
 return true;
}
struct Surface{
 int x,y,w,h;vector<C> v;
 Surface(int X,int Y,int Wd,int Hd):x(X),y(Y),w(Wd),h(Hd),v(w*h,clear){}
 C& at(int u,int t){return v[(t-y)*w+u-x];}
 inline C sample(float u,float t)const{
  float xx=u-x, yy=t-y;
  int a=xx,b=yy;
  if(xx<0||yy<0||a+1>=w||b+1>=h)return clear;
  float f=xx-a,g=yy-b;
  const C *q=&v[b*w+a];
  C i=*q+(q[1]-*q)*f, j=q[w]+(q[w+1]-q[w])*f;
  return i+(j-i)*g;
 }
};
constexpr int G=12, NX=W/G+3, NY=H/G+3;
struct Rig{
 vector<Bone> nodes;
 vector<V> delta;
 Rig():nodes(NX*NY),delta(NX*NY){}
 void bind(const vector<Byte>& label){
  array<float,181> g;
  for(int i=0;i<181;i++)g[i]=expf(-.5f*sq((i-90.f)/32.f));
  for(int j=0;j<NY;j++)for(int i=0;i<NX;i++){
   int x=i*G,y=j*G; auto &w=nodes[j*NX+i].w; float count=0;
   for(int r=max(0,y-90);r<min(H,y+91);r+=4)for(int c=max(0,x-90);c<min(W,x+91);c+=4){
    int n=label[r*W+c];if(!n)continue;
    float val=g[c-x+90]*g[r-y+90];
    w[family(n)]+=val;count+=val;
   }
   if(count>0)for(auto &val:w)val/=count;
  }
  // Extend the skin weight smoothly through gaps so a free contour can move over a neighbouring opening.
  for(int k=0;k<2;k++){
   vector<Bone> out=nodes;
   for(int j=1;j<NY-1;j++)for(int i=1;i<NX-1;i++){
    float z=0;array<float,NUM> sum{};
    for(int y=-1;y<=1;y++)for(int x=-1;x<=1;x++){
      float f=(y==0?2:1)*(x==0?2:1);
      for(int n=0;n<NUM;n++){float s=nodes[(j+y)*NX+i+x].w[n]*f;sum[n]+=s;z+=s;}
    }
    if(z>0)for(int n=0;n<NUM;n++)out[j*NX+i].w[n]=sum[n]/z;
   }
   swap(nodes,out);
  }
  // Wide weights: separable Gaussian over the grid, sigma 8 nodes (96 px).
  vector<float> a(NX*NY),t(NX*NY);
  array<float,49> k;for(int i=0;i<49;i++)k[i]=expf(-.5f*sq((i-24)/8.f));
  auto wide=[&](auto get,auto put){
   for(int i=0;i<NX*NY;i++)a[i]=get(nodes[i]);
   for(int j=0;j<NY;j++)for(int i=0;i<NX;i++){float s=0,z=0;for(int d=-24;d<=24;d++){int x=i+d;if(x<0||x>=NX)continue;s+=k[d+24]*a[j*NX+x];z+=k[d+24];}t[j*NX+i]=s/z;}
   for(int j=0;j<NY;j++)for(int i=0;i<NX;i++){float s=0,z=0;for(int d=-24;d<=24;d++){int y=j+d;if(y<0||y>=NY)continue;s+=k[d+24]*t[y*NX+i];z+=k[d+24];}put(nodes[j*NX+i],s/z);}
  };
  wide([](const Bone&b){return b.w[LEFTWING]+b.w[RIGHTWING];},[](Bone&b,float v){b.wing=v;});
  wide([](const Bone&b){return b.w[LEFTARM];},[](Bone&b,float v){b.larm=v;});
  wide([](const Bone&b){return b.w[RIGHTARM];},[](Bone&b,float v){b.rarm=v;});
 }
 void update(const Pose &p){
  for(int j=0;j<NY;j++)for(int i=0;i<NX;i++){
   int k=j*NX+i;
   V d=p.motion(i*G/SX,j*G/SY,nodes[k]);
   delta[k]={d.x*SX,d.y*SY};
  }
  relax();
 }
 // Fold guard. Where two large moves meet, a cell can be squeezed until the drawing would tear. There the
 // displacement relaxes toward its neighbours, with a strength that grows continuously as the cell's
 // Jacobian determinant falls below 0.55, so frames do not pop. A field without squeezed cells, such as
 // the rest pose, is left exactly as it is.
 void relax(){
  vector<float> s(NX*NY);vector<V> next;
  for(int it=0;it<60;it++){
   bool any=false;
   auto at=[&](int i,int j){return delta[clamp(j,0,NY-1)*NX+clamp(i,0,NX-1)];};
   for(int j=0;j<NY;j++)for(int i=0;i<NX;i++){
    float hx=(i>0&&i<NX-1)?.5f:1.f,hy=(j>0&&j<NY-1)?.5f:1.f;
    V dx=(at(i+1,j)-at(i-1,j))*(hx/G),dy=(at(i,j+1)-at(i,j-1))*(hy/G);
    float det=(1+dx.x)*(1+dy.y)-dy.x*dx.y;
    s[j*NX+i]=clamp((.55f-det)/.35f,0.f,1.f);
    any|=s[j*NX+i]>0;
   }
   if(!any)break;
   next=delta;
   auto sv=[&](int i,int j){return s[clamp(j,0,NY-1)*NX+clamp(i,0,NX-1)];};
   for(int j=0;j<NY;j++)for(int i=0;i<NX;i++){
    int k=j*NX+i;
    float w=max({s[k],.7f*sv(i-1,j),.7f*sv(i+1,j),.7f*sv(i,j-1),.7f*sv(i,j+1)});
    if(w<=0)continue;
    V avg=(at(i-1,j)+at(i+1,j)+at(i,j-1)+at(i,j+1))*.25f;
    next[k]=delta[k]+(avg-delta[k])*(.6f*w);
   }
   swap(delta,next);
  }
 }
 V eval(V p)const{
  float x=clamp(p.x,0.f,float(W))/G,y=clamp(p.y,0.f,float(H))/G;
  int a=x,b=y; x-=a;y-=b;
  const V* d=delta.data()+b*NX+a;
  return (d[0]*(1-x)+d[1]*x)*(1-y)+(d[NX]*(1-x)+d[NX+1]*x)*y;
 }
 // Local turn of the ground at p (radians, + clockwise on screen).
 float angle(V p)const{
  const float h=6;
  V dx=(eval({p.x+h,p.y})-eval({p.x-h,p.y}))*(.5f/h),dy=(eval({p.x,p.y+h})-eval({p.x,p.y-h}))*(.5f/h);
  return atan2f(dx.y-dy.x,2+dx.x+dy.y);
 }
 V forward(V q,const Pose &t,int kind)const{
  V d=eval(q);
  if(kind>0){V d2=t.overlay(kind,q.x/SX,q.y/SY,{d.x/SX,d.y/SY});d={d2.x*SX,d2.y*SY};}
  return q+d;
 }
 // Find q with forward(q) = p. Newton steps on the ground and its front copies, where large arm and wing
 // turns make plain fixed-point iteration converge too slowly; damped fixed-point on the other surfaces.
 V inverse(V p,const Pose &t,int kind)const{
  if(kind==0||kind>=10){
   V q=p,r=eval(q);
   float best=fabsf(r.x)+fabsf(r.y);V bq=q;
   for(int i=0;i<8&&best>2e-3f;i++){
    const float h=.75f;
    V fx=(eval({q.x+h,q.y})-eval({q.x-h,q.y}))*(.5f/h),fy=(eval({q.x,q.y+h})-eval({q.x,q.y-h}))*(.5f/h);
    float a=1+fx.x,b=fy.x,c=fx.y,d=1+fy.y,det=a*d-b*c;
    V step=fabsf(det)>.05f?V{(d*r.x-b*r.y)/det,(-c*r.x+a*r.y)/det}:r;
    q=q-step;
    r=q+eval(q)-p;
    float e=fabsf(r.x)+fabsf(r.y);
    if(e<best){best=e;bq=q;}
   }
   return bq;
  }
  V q=p;
  for(int i=0;i<10;i++){
   V d=forward(q,t,kind)-q;
   V n=p-d;
   float e=fabsf(n.x-q.x)+fabsf(n.y-q.y);
   q=n;
   if(i>1&&e<.002f)break;
  }
  return q;
 }
};
// Rigid placement of a detached piece: p = c + t + R(a) diag(sx, sy) (q - c).
struct Place{
 V c,t;float ca=1,sa=0,sx=1,sy=1;
 Place(){}
 Place(V c_,V t_,float a,float sx_,float sy_):c(c_),t(t_),ca(cosf(a)),sa(sinf(a)),sx(sx_),sy(sy_){}
 V forward(V q)const{float x=(q.x-c.x)*sx,y=(q.y-c.y)*sy;return {c.x+t.x+ca*x-sa*y,c.y+t.y+sa*x+ca*y};}
 V back(V p)const{float x=p.x-c.x-t.x,y=p.y-c.y-t.y;return {c.x+(ca*x+sa*y)/sx,c.y+(-sa*x+ca*y)/sy};}
};
struct Model {
 static constexpr int RHAND=8,LHAND=9,RFRONT=10,LFRONT=11;
 const V wristR={1450,750},wristL={668,1418};
 vector<RGBA> src=load<RGBA>("paintedPixels",W*H),eyes=load<RGBA>("eyes",262*120*33),fill;
 vector<Byte> label=load<Byte>("id",W*H), owner=vector<Byte>(W*H);
 vector<Surface> parts;
 vector<int> order={0,1,2,7,RHAND,RFRONT,LHAND,LFRONT,3,4,5,6};
 Rig rig;
 Model(){
  // Reconstruction of what lies behind the hands and petals (src/fill.js); without it a fan blur stands in.
  vector<Byte> rebuiltMask;
  bool rebuilt=optional("fill",W*H,fill)&&optional("fill-mask",W*H,rebuiltMask);
  auto joins=load<Byte>("join",W*H);
  parts.reserve(12);
  parts.emplace_back(0,0,W,H); // character, cloth, head, layered wing and hair skeleton
  parts.emplace_back(1244,1674,872,856); // independent curling tail
  parts.emplace_back(1195,1060,200,435); // pendant
  parts.emplace_back(642,404,112,107);   // four petals that fly off in phrase B
  parts.emplace_back(688,426,157,156);
  parts.emplace_back(728,502,160,145);
  parts.emplace_back(749,604,124,145);
  parts.emplace_back(85,636,492,370); // loop of hair on the left wing
  parts.emplace_back(1405,632,208,211); // right hand, offered toward the viewer
  parts.emplace_back(598,1399,111,198); // left hand under the wrist guard
  parts.emplace_back(1180,540,460,520); // cuff, rose and locks that stay in front of the right hand
  parts.emplace_back(520,1240,370,500); // wrist guard, bracelet and outer sleeve over the left hand
  auto &ground=parts.front();
  for(int y=0;y<H;y++)for(int x=0;x<W;x++){
    int i=y*W+x,n=label[i],p=0;
    if(n>=63&&n<=65&&y>=1710)p=1;
    if(n==60)p=2;
    if(n>=108&&n<=111)p=n-105;
    if(n==31)p=7;
    if(y>2354&&y<2483&&x>=1305&&x<1471&&p==1)p=0;
    if(p==2&&y>1190)p=0;
    // The petal joins of the idle rig are not used: a flying petal carries only its own pixels, rim and halo.
    if(joins[i]){if(y>2354)p=1;else if(y>1100&&y<1600)p=2;else if(y>=700&&y<980)p=7;}
    if(y>=1352&&y<=1460&&x>=1282&&x<1326)p=2;
    if(n==82)p=RHAND;
    if(n==70)p=LHAND;

    if(y>2428&&p==1&&label[i]==0&&src[i].a<16)p=0;
    owner[i]=p;
  }
  // A detached piece takes its 2-pixel anti-aliased rim over anything behind it (lower label) or empty.
  // The same rule defines the regions reconstructed by fill.js.
  vector<char> rebuilt_here(W*H,0);
  auto rim=[&](int lab,int k,int x0,int y0,int x1,int y1){
   for(int y=y0;y<y1;y++)for(int x=x0;x<x1;x++){
    int i=y*W+x;if(label[i]!=lab)continue;
    rebuilt_here[i]=1;
    for(int dy=-2;dy<=2;dy++)for(int dx=-2;dx<=2;dx++){
     int j=i+dy*W+dx,n=label[j];
     if(n==lab||(n&&n>lab))continue;
     rebuilt_here[j]=1;
     if(!owner[j])owner[j]=k;
    }
   }
  };
  rim(82,RHAND,1413,640,1604,834);
  rim(70,LHAND,606,1407,700,1588);
  for(int n=108;n<=111;n++)rim(n,n-105,670,430,850,700);
  // fill.js also rebuilds the faint halo a part left on its surroundings; those pixels travel with the part.
  if(rebuilt){
   const int layer[7]={0,RHAND,LHAND,3,4,5,6};
   for(int i=0;i<W*H;i++){
    int r=rebuiltMask[i];
    rebuilt_here[i]=r>0&&r<7;
    if(r>0&&r<7&&!owner[i])owner[i]=layer[r];
   }
  }
  // Pick up the fractional silhouette coverage along the outer rim of a moving layer.
  for(int y=2;y<H-2;y++)for(int x=2;x<W-2;x++){
    int i=y*W+x;
    if(!label[i]&&src[i].a>0)for(int k:{1,-1,W,-W,1+W,1-W,-1-W,-1+W}){
     if(label[i+k]&&owner[i+k]){owner[i]=owner[i+k];break;}
    }
  }
  // Skin weights: under a detached hand the ground carries what lies behind it, so it moves with that.
  vector<Byte> weightLabel=label;
  {
   vector<int> todo;vector<char> open(W*H,0);
   for(int i=0;i<W*H;i++)if(owner[i]==RHAND||owner[i]==LHAND){todo.push_back(i);open[i]=1;}
   for(bool changed=true;changed;){
    changed=false;vector<pair<int,Byte>> set;
    for(int i:todo)if(open[i]){
     int limit=owner[i]==RHAND?82:70;
     for(int k:{1,-1,W,-W}){int j=i+k;if(!open[j]&&weightLabel[j]<limit){set.push_back({i,weightLabel[j]});break;}}
    }
    for(auto &s:set){weightLabel[s.first]=s.second;open[s.first]=0;changed=true;}
   }
  }
  rig.bind(weightLabel);
  for(int y=0;y<H;y++)for(int x=0;x<W;x++){
   int i=y*W+x,k=owner[i];C c=color(src[i]);
   if(!k)ground.at(x,y)=c;
   else {
    auto &part=parts[k];
    if(x<part.x||x>=part.x+part.w||y<part.y||y>=part.y+part.h)throw runtime_error("bounds "+to_string(k));
    part.at(x,y)=c;
    if(k==1&&y<1720)ground.at(x,y)=c;
   }
  }
  // Fill exposed skirt, jewellery, floral, hand and wing joins only where a front piece can reveal them.
  for(int y=0;y<H;y++)for(int x=0;x<W;x++){
   int i=y*W+x,k=owner[i];if(!k)continue;
   if(k==RHAND||k==LHAND){
    ground.at(x,y)=rebuilt&&rebuilt_here[i]?color(fill[i]):extend(x,y,k,C{236,214,228,255},40);
   }else if(k==1){
    if(y<1972)continue;
    float z=clamp((float(x)-1744.f)/151,0.f,1.f);
    float top=2019.f+z*(108.f+70.f*z)-max(0.f,1744.f-x)*.38f;
    float lower=2426.5f-.091f*(x-1344.f);
    if(y>=2360){
     float z=(lower-y);
     C silk={235,217,230,255};
     silk+=C{10,12,10,0}*expf(-.018f*sq(z-5.f));
     silk-=C{35,47,33,0}*expf(-.34f*sq(z-1.3f));
     silk-=C{15,23,15,0}*expf(-.14f*sq(z-28.f));
     C w0=extend(x,y,1,silk,39);float t=ramp(2360,2397,y);
     if(z<28)t=1;
     ground.at(x,y)=(w0*(1-t)+silk*t)*ramp(-.7f,1.f,z);continue;
    }
    if(y<top-2||y>lower+1)continue;
    float b=ramp(top-2,top+2,y)*ramp(lower+1,lower-2,y);
    if(b<.001f)continue;
    C wash={235,214,228,255};
    wash+=C{9,14,13,0}*sinf(.032f*(y-.17f*x)+.7f);
    if(y>lower-8)wash+=C{-16,-22,-16,0}*(1-ramp(1,7,lower-y));
    if(y<top+7)wash+=C{-32,-43,-30,0}*(1-ramp(1,7,y-top));
    C guess=extend(x,y,1,wash,50);
    ground.at(x,y)=guess*b;
   }else if(k==2){
    float q=ramp(1264,1324,x);
    C l=color(src[y*W+1263]),r=color(src[y*W+1324]);
    C cloth=l+(r-l)*q;
    ground.at(x,y)=cloth;
   }else if(k>=3&&k<=6){
    if(rebuilt&&rebuilt_here[i])ground.at(x,y)=color(fill[i]);
    else if(k>=5)ground.at(x,y)=extend(x,y,k,C{241,202,222,255},39);
   }else if(k==7){
    if(y<773)ground.at(x,y)=color(src[i]);
    else if(x>=205 && y>881){
      int xp=x+78,yp=int(y-54+.11f*(x-265));
      if(y<1087-.705*x)ground.at(x,y)=clear;
      else ground.at(x,y)=color(src[yp*W+xp]);
    }
    else if(y>(1002-.51f*x)){
      C m=extend(x,y,k,C{235,208,230,255},43);
      ground.at(x,y)=m*ramp(999-.51f*x,1003-.51f*x,y);
    }
   }
  }
  // Silky fall of the central tassel, including its soft shadow on the front dress.
  for(int y=1355;y<1479;y++)for(int x=1277;x<=1330;x++){
    float step=ramp(1355,1368,y);
    float d=min(min(x-1277,1330-x),1479-y);
    float s=ramp(0,5,d)*step;
    C l=color(src[y*W+1275]),r=color(src[y*W+1331]);
    C cloth=l+(r-l)*ramp(1275,1331,x);
    auto &m=ground.at(x,y);m=m*(1-s)+cloth*s;
    C v=color(src[y*W+x]);
    float left=1288-(y-1359)*.033f, right=1309+(y-1359)*.134f;
    float q=ramp(left-2,left+2,x)*ramp(right+1.5f,right-1.5f,x);
    float weight=ramp(1355,1364,y);
    auto &t=parts[2].at(x,y);
    t=t*(1-weight)+v*(weight*q*ramp(1456,1451,y));
    if(y>1453){
      float a=.15f*ramp(1452,1457,y)*ramp(1478,1468,y)*ramp(1285,1290,x)*ramp(1318,1310,x);
      t+=C{109,69,96,255}*a;
      if(x>1320)m=color(src[y*W+x]);
    }
  }
  // Close the silk border under the last curled scale, down to the actual cutout.
  for(int x=1334;x<1388;x++)for(int y=2360;y<2440;y++){
    float q=ramp(1336,1344,x)*ramp(1387,1374,x);
    float edge=2427.f-.087f*(x-1345.f)-.002f*sq(x-1345.f);
    float z=edge-y;
    C fabric={234,213,227,255};
    fabric+=C{11,17,12,0}*expf(-.06f*sq(z-4.f));
    fabric-=C{21,37,24,0}*expf(-.62f*sq(z-1.2f));
    fabric-=C{15,20,16,0}*expf(-.09f*sq(z-29));
    q*=ramp(2361,2388,y);
    C &g=ground.at(x,y);
    g=g*(1-q)+fabric*(ramp(-.12f,1.2f,z)*q);
    // Feather the contact to keep the rim stroke separate from the tail line.
    float left=1328.4f+.176f*(y-2370)+.00345f*sq(y-2370);
    float right=1362.5f+.07f*(y-2370)+.00387f*sq(y-2370);
    float a=ramp(2366,2385,y)*ramp(2440,2428,y);
    auto &tail=parts[1].at(x,y);
    tail=tail*(1-a)+color(src[y*W+x])*(a*ramp(left-1,left+2,x)*ramp(right+3,right,x));
  }
  // Complete the moving locks at the white seam of the wing. The vane and the pink lock
  // have opposite slopes here, so they need separate closure paths.
  for(int y=861;y<=955;y++)for(int x=187;x<=340;x++){
    float q=ramp(862,895,y)*ramp(950,929,y)*ramp(190,225,x)*ramp(322,290,x);
    float l=1091.f-.728f*x;
    float t=y-l;
    C wing={241,223,237,255};
    wing+=C{7,9,7,0}*expf(-.03f*sq(t-12));
    wing-=C{13,36,21,0}*expf(-.18f*sq(t-9));
    wing-=C{11,27,13,0}*expf(-.09f*sq(t-1.5));
    C &g=ground.at(x,y);
    g=g*(1-q)+wing*(ramp(-2,1,t)*q);
    if(x>=209&&y>=867){
      float under=932.f-0.011f*sq(x-272.f);
      float over=925.f-0.017f*sq(x-286.f);
      float s=ramp(210,231,x)*ramp(870,889,y)*ramp(300,293,x);
      auto &loop=parts[7].at(x,y);
      float edge=ramp(over-5,over+2,y)*ramp(under+4,under,y);
      loop=loop*(1-s)+color(src[y*W+x])*(edge*s);
    }
  }
  for(int y=2360;y<=2479;y++)for(int x=1306;x<1460;x++){
    float l=1328+0.121f*(y-2370)+.00378f*sq(y-2370.f);
    float r=1362.9f+.067f*(y-2370)+.0044f*sq(y-2370.f);
    float a=ramp(2360,2378,y)*ramp(2433,2422,y);
    if(x<r+7&&x>l-10){
      auto &surface=parts[1].at(x,y);
      surface=surface*(1-a)+color(src[y*W+x])*(a*ramp(l-3,l+1,x)*ramp(r+2,r-1,x));
    }
    if(y>2439 && x>1342 && x<1450 && label[y*W+x]==0)ground.at(x,y)=clear;
  }
  // Final fairing of the two satin lines where the tail lifts.
  for(int y=2314;y<2447;y++)for(int x=1300;x<1390;x++){
    float weight=ramp(2314,2353,y)*ramp(1303,1325,x)*ramp(1390,1364,x);
    float edge=2426.1f-.079f*(x-1345.f)-.0017f*sq(x-1345.f);
    float z=edge-y, crease=2394.f+.19f*(x-1327)-.005f*sq(x-1327.f);
    C rear={234,213,227,255};
    rear+=C{10,15,12,0}*expf(-.054f*sq(z-4.7f));
    rear-=C{23,32,23,0}*expf(-.54f*sq(z-1.3f));
    rear-=C{16,22,13,0}*expf(-.105f*sq(y-crease));
    rear+=C{11,13,12,0}*expf(-.16f*sq(y-crease+4.5f));
    rear-=C{10,15,8,0}*expf(-.09f*sq(y-crease+12.f));
    auto &g=ground.at(x,y);g=g*(1-weight)+rear*(weight*ramp(-1,1,z));
  }
  for(int y=889;y<943;y++)for(int x=160;x<215;x++){
    if(label[y*W+x]==0)ground.at(x,y)=clear;
  }
  for(int y=2439;y<2475;y++)for(int x=1375;x<1455;x++)ground.at(x,y)=clear;
  // Reconcile anti-aliased paint with the underlap at bind time.
  // Solve F + (1-alpha) B = original, with the smallest added edge opacity that
  // keeps all three premultiplied channels in gamut. The corrected rim travels on F.
  for(int y=0;y<H;y++)for(int x=0;x<W;x++){
    int i=y*W+x,k=owner[i];
    auto &g=ground.at(x,y);
    C target=color(src[i]);target+=white*(1-target[3]/255);
    auto touch=[&](int j){
      Surface &s=parts[j];
      return x>=s.x&&x<s.x+s.w&&y>=s.y&&y<s.y+s.h;
    };
    if(!k){
      for(int j : {1,2,7})if(touch(j)&&parts[j].at(x,y)[3]>.1f){k=j;break;}
    }
    if(k==7&&x<211&&y>780)g=clear;
    if(x>=211 && x<325 && y>=870 && y<950){
      float over=923.2f-.0095f*sq(x-298.f);
      float under=932.2f-.00985f*sq(x-274.f);
      if(x<228){over=873-(228-x)*1.8f;under=912-(228-x)*1.69f;}
      auto &q=parts[7].at(x,y);
      if((y>over-.9f && y<under+.3f && x<296)||(x<240&&label[i]==31)){
         float d=y-(1095-.706f*x);
         C skin={242,226,240,255};
         skin-=C{15,27,16,0}*expf(-.106f*sq(d-13));
         skin-=C{20,35,18,0}*expf(-.22f*sq(d-2));
         g=skin*ramp(-2,2,d);q=color(src[i]);k=7;
      }else{q=clear;k=0;}
    }
    if(!k){g=color(src[i]);continue;}
    C &f=parts[k].at(x,y);
    C b0=g+white*(1-g[3]/255);float alpha=f[3]/255;
    for(int z=0;z<3;z++){
      float m=target[z],b=b0[z];
      float amin=b>m?(b-m)/max(.0001f,b):(m-b)/max(.0001f,255-b);
      alpha=max(alpha,amin);
    }
    alpha=clamp(alpha,0.f,1.f);
    f=target-b0*(1-alpha);f[3]=alpha*255;
  }
  // Front copies: the parts that must stay in front of a turning hand, opaque over white. At rest they
  // cover exactly what lies below them, and they move with the ground, so nothing changes until a hand
  // slides underneath.
  auto front=[&](int k,initializer_list<int> labs){
   Surface &s=parts[k];
   for(int y=s.y;y<s.y+s.h;y++)for(int x=s.x;x<s.x+s.w;x++){
    int n=label[y*W+x];bool hit=false;for(int l:labs)hit|=n==l;
    if(!hit)continue;
    C c=color(src[y*W+x]);c+=white*(1-c[3]/255);s.at(x,y)=c;
   }
  };
  front(RFRONT,{83,84,85,87});
  front(LFRONT,{71,72,73});
  src.clear();
 }
 C extend(int x,int y,int k,C wash,int radius){
   // Extrapolate colours in a normal fan, rejecting the front edge and fully transparent samples.
   float sum=.025f;
   C total=wash*sum;
   for(int r=0;r<16;r++){
     float u=cosf(tau*r/16),v=sinf(tau*r/16);
     for(int l=1;l<=radius;l++){
       int f=(y+int(round(v*l)))*W+x+int(round(u*l));
       if(owner[f]==k||!label[f])continue;
       if(k==1&&label[f]!=50&&label[f]!=44)continue;
       int f2=f+int(round(3*v))*W+int(round(3*u));
       if(label[f2]==label[f])f=f2;
       float w=1.f/sq(l+.8f);
       total+=color(src[f])*w;sum+=w;
       break;
     }
   }
   return total*(1/sum);
 }
 void blink(float k){
  float t=clamp(k,0.f,1.f)*32.f;int m=min(31,int(t));t-=m;
  for(int j=0;j<120;j++)for(int i=0;i<262;i++){
   int q=m*120*262+j*262+i;
   parts[0].at(1032+i,320+j)=color(eyes[q])*(1.f-t)+color(eyes[q+120*262])*t;
  }
 }
 // Placement of the hands and petals this frame; false for surfaces that follow the mesh.
 bool placed(int k,const Pose &pose,Place &pl)const{
  if(k==RHAND||k==LHAND){
   V w=k==RHAND?wristR:wristL;float s=pose.handScale(k);
   pl=Place(w,rig.eval(w),rig.angle(w)+pose.handRoll(k),s,s);
   return true;
  }
  if(k>=3&&k<=6){
   auto f=pose.petal(k-3);
   pl=Place(f.c,rig.eval(f.c)*f.ride+f.d,f.a,f.fx,1);
   return true;
  }
  return false;
 }
 void draw(float seconds,int w,int h,vector<RGBA>& out){
  Pose pose(seconds);rig.update(pose);blink(pose.eye);
  // The camera pulls back about the canvas centre; zoom = 1 is the drawing itself.
  const float zoom=1-pose.c[tl::ZOOM]*config.strength;
  const V mid={W*.5f,H*.5f};
  vector<C> image(w*h,clear);
  const float sx=float(W)/w,sy=float(H)/h;
  for(int k:order){
   const Surface &s=parts[k];
   Place pl;bool rigid=placed(k,pose,pl);
   float bx0,by0,bx1,by1;
   if(rigid){
    bx0=by0=1e9f;bx1=by1=-1e9f;
    for(V q:{V{float(s.x),float(s.y)},V{float(s.x+s.w),float(s.y)},V{float(s.x),float(s.y+s.h)},V{float(s.x+s.w),float(s.y+s.h)}}){
     V p=pl.forward(q);bx0=min(bx0,p.x);by0=min(by0,p.y);bx1=max(bx1,p.x);by1=max(by1,p.y);
    }
    bx0-=6;by0-=6;bx1+=6;by1+=6;
   }else{
    float m=k==1?220.f:k==0?0.f:150.f;
    bx0=s.x-m;by0=s.y-m;bx1=s.x+s.w+m;by1=s.y+s.h+m;
   }
   auto view=[&](float a,float c){return c+(a-c)*zoom;};
   int x0=max(0,int(view(bx0,mid.x)/sx)-1),x1=min(w,int(view(bx1,mid.x)/sx)+2);
   int y0=max(0,int(view(by0,mid.y)/sy)-1),y1=min(h,int(view(by1,mid.y)/sy)+2);
   if(k==0){x0=0;y0=0;x1=w;y1=h;}
   if(x0>=x1||y0>=y1)continue;
   // Inverse control lattice. Sampling transformed surface coordinates keeps the painted rim attached.
   constexpr int step=5;
   int nx=(x1-x0)/step+2,ny=(y1-y0)/step+2;
   vector<V> inverse(nx*ny);
   for(int j=0;j<ny;j++)for(int i=0;i<nx;i++){
    V o={(x0+i*step+.5f)*sx-.5f,(y0+j*step+.5f)*sy-.5f};
    V p={mid.x+(o.x-mid.x)/zoom,mid.y+(o.y-mid.y)/zoom};
    inverse[j*nx+i]=rigid?pl.back(p):rig.inverse(p,pose,k);
   }
   for(int y=y0;y<y1;y++){
    int row=(y-y0)/step;
    float f=float((y-y0)%step)/step;
    V *av=inverse.data()+row*nx;
    for(int x=x0,col=0;x<x1;x+=step,col++){
     V a=av[col]*(1-f)+av[col+nx]*f,b=av[col+1]*(1-f)+av[col+1+nx]*f;
     V inc=(b-a)*(1.f/step);
     for(int j=0;j<step&&x+j<x1;j++){
      C c=s.sample(a.x,a.y);
      C &dest=image[y*w+x+j];
      dest=k?c+dest*(1-c[3]*(1.f/255)):c;
      a+=inc;
     }
    }
   }
  }
  out.resize(w*h);
  for(int i=0;i<w*h;i++){
   C c=image[i];float e=255-c[3];
   auto byte=[](float v){return (Byte)clamp(v+.5f,0.f,255.f);};
   out[i]={byte(c[0]+e),byte(c[1]+e),byte(c[2]+e),255};
  }
 }
};
int main(int argc,char**argv){
 if(argc<6)return 1;
 int w=atoi(argv[1]),h=atoi(argv[2]),fps=atoi(argv[3]),start=atoi(argv[4]),end=atoi(argv[5]);
 if(argc>6){ifstream f(argv[6]);if(!f)return 1;f>>config.strength>>config.head>>config.hair>>config.wings>>config.cloth>>config.tail>>config.blink>>config.arms>>config.jewels;}
 Model m;vector<RGBA> out;
 const int period=int(lround(tl::DUR*fps));
 // build/dance W H fps start end strength.txt track : screen positions (camera applied) of tracked points.
 if(argc>7&&string(argv[7])=="track"){
  struct P{const char*name;V q;int kind;};
  const P pts[]={{"Rwrist",{1450,750},0},{"Rfinger",{1598,790},Model::RHAND},{"Rthumb",{1585,650},Model::RHAND},
   {"Lwrist",{668,1418},0},{"Lfinger",{640,1585},Model::LHAND},{"hornL",{955,28},0},{"hornR",{1283,12},0},
   {"wingL",{16,1352},0},{"wingR",{2226,1348},0},{"tail",{1438,2456},1},{"sleeveL",{400,2585},0},
   {"sleeveR",{1650,1890},0},{"skirt",{1600,2560},0},{"hairL",{120,1400},0},{"hairR",{2100,1650},0},
   {"petal3",{806.5f,573},5},{"chin",{1171,505},0}};
  printf("f");for(auto &p:pts)printf(" %s.x %s.y",p.name,p.name);printf("\n");
  for(int f=start;f<end;f++){
   Pose pose(float(f%period)/fps);m.rig.update(pose);
   float zoom=1-pose.c[tl::ZOOM]*config.strength;V mid={W*.5f,H*.5f};
   printf("%d",f);
   for(auto &p:pts){
    V o;Place pl;
    if(m.placed(p.kind,pose,pl))o=pl.forward(p.q);
    else o=m.rig.forward(p.q,pose,p.kind);
    o=mid+(o-mid)*zoom;
    printf(" %.2f %.2f",o.x,o.y);
   }
   printf("\n");
  }
  return 0;
 }
 // build/dance W H fps start end strength.txt folds : per-frame mesh check instead of pixels.
 // Prints the smallest Jacobian determinant over painted cells (below ~0.3 the drawing visibly tears).
 if(argc>7&&string(argv[7])=="folds"){
  vector<char> painted(NX*NY,0);
  for(int j=1;j<NY-1;j++)for(int i=1;i<NX-1;i++){
   for(int y=max(0,j*G-G);y<min(H,j*G+G)&&!painted[j*NX+i];y+=3)for(int x=max(0,i*G-G);x<min(W,i*G+G);x+=3)
    if(m.label[y*W+x]){painted[j*NX+i]=1;break;}
  }
  for(int f=start;f<end;f++){
   Pose pose(float(f%period)/fps);m.rig.update(pose);
   float worst=9;int wi=0,wj=0,bad=0;float far=0;
   for(int j=1;j<NY-1;j++)for(int i=1;i<NX-1;i++){
    if(!painted[j*NX+i])continue;
    const V *d=m.rig.delta.data()+j*NX+i;
    V dx=(d[1]-d[-1])*(.5f/G),dy=(d[NX]-d[-NX])*(.5f/G);
    float det=(1+dx.x)*(1+dy.y)-dy.x*dx.y;
    if(det<worst){worst=det;wi=i;wj=j;}
    if(det<.35f)bad++;
    far=max(far,hypotf(d->x,d->y));
   }
   V r=m.rig.eval(m.wristR),l=m.rig.eval(m.wristL);
   printf("%d %.3f %d %d %d %.1f %.1f %.1f %.1f %.1f %.1f\n",f,worst,wi*G,wj*G,bad,far,r.x,r.y,l.x,l.y,
     pose.handRoll(Model::LHAND)/DEG);
  }
  return 0;
 }
 for(int i=start;i<end;i++){
  m.draw(float(i%period)/fps,w,h,out);
  if(i%30==0)cerr<<"frame "<<i<<"\n";
  if(fwrite(out.data(),4,w*h,stdout)!=size_t(w*h))return 2;
 }
}
