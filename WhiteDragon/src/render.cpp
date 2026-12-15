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
 }
 void update(const Pose &p){
  for(int j=0;j<NY;j++)for(int i=0;i<NX;i++){
   int k=j*NX+i;
   V d=p.motion(i*G/SX,j*G/SY,nodes[k]);
   delta[k]={d.x*SX,d.y*SY};
  }
 }
 V eval(V p)const{
  float x=clamp(p.x,0.f,float(W))/G,y=clamp(p.y,0.f,float(H))/G;
  int a=x,b=y; x-=a;y-=b;
  const V* d=delta.data()+b*NX+a;
  return (d[0]*(1-x)+d[1]*x)*(1-y)+(d[NX]*(1-x)+d[NX+1]*x)*y;
 }
 V inverse(V p,const Pose &t,int kind)const{
  V q=p;
  for(int i=0;i<5;i++){
   V d=eval(q);
   if(kind>0){
    V d2=t.overlay(kind,q.x/SX,q.y/SY,{d.x/SX,d.y/SY});
    d={d2.x*SX,d2.y*SY};
   }
   q=p-d;
   if(i>1&&abs(d.x)+abs(d.y)<.0001f)break;
  }
  return q;
 }
};
struct Model {
 vector<RGBA> src=load<RGBA>("paintedPixels",W*H),eyes=load<RGBA>("eyes",262*120*33);
 vector<Byte> label=load<Byte>("id",W*H), owner=vector<Byte>(W*H);
 vector<Surface> parts;
 Rig rig;
 Model(){
  rig.bind(label);auto joins=load<Byte>("join",W*H);
  parts.reserve(8);
  parts.emplace_back(0,0,W,H); // character, cloth, head, layered wing and hair skeleton
  parts.emplace_back(1244,1674,872,856); // independent curling tail
  parts.emplace_back(1195,1060,200,435); // pendant
  parts.emplace_back(642,404,112,107);
  parts.emplace_back(688,426,157,156);
  parts.emplace_back(728,502,160,145);
  parts.emplace_back(749,604,124,145);
  parts.emplace_back(85,636,492,370); // loop of hair on the left wing
  auto &ground=parts.front();
  for(int y=0;y<H;y++)for(int x=0;x<W;x++){
    int i=y*W+x,n=label[i],p=0;
    if(n>=63&&n<=65&&y>=1710)p=1;
    if(n==60)p=2;
    if(n>=108&&n<=111)p=n-105;
    if(n==31)p=7;
    if(y>2354&&y<2483&&x>=1305&&x<1471&&p==1)p=0;
    if(p==2&&y>1190)p=0;
    if(joins[i]){if(y>2354)p=1;else if(y>1100&&y<1600)p=2;else if(y<700)p=y<469&&x<724?3:y<535?4:y<620?5:6;else if(y<980)p=7;}
    if(y>=1352&&y<=1460&&x>=1282&&x<1326)p=2;

    if(y>2428&&p==1&&label[i]==0&&src[i].a<16)p=0;
    owner[i]=p;
  }
  // Pick up the fractional silhouette coverage along the outer rim of a moving layer.
  for(int y=2;y<H-2;y++)for(int x=2;x<W-2;x++){
    int i=y*W+x;
    if(!label[i]&&src[i].a>0)for(int k:{1,-1,W,-W,1+W,1-W,-1-W,-1+W}){
     if(label[i+k]&&owner[i+k]){owner[i]=owner[i+k];break;}
    }
  }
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
  // Fill exposed skirt, jewellery, floral and wing joins only where a front piece can reveal them.
  for(int y=0;y<H;y++)for(int x=0;x<W;x++){
   int i=y*W+x,k=owner[i];if(!k)continue;
   if(k==1){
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
    if(k>=5)ground.at(x,y)=extend(x,y,k,C{241,202,222,255},39);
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
 void draw(float seconds,int w,int h,vector<RGBA>& out){
  Pose pose(seconds);rig.update(pose);blink(pose.eye);
  vector<C> image(w*h,clear);
  for(int k=0;k<(int)parts.size();k++){
   const Surface &s=parts[k];
   float sx=float(W)/w,sy=float(H)/h;
   int x0=max(0,int((s.x-80)/sx)),x1=min(w,int((s.x+s.w+80)/sx)+1);
   int y0=max(0,int((s.y-85)/sy)),y1=min(h,int((s.y+s.h+85)/sy)+1);
   // Inverse control lattice. Sampling transformed surface coordinates keeps the painted rim attached.
   constexpr int step=5;
   int nx=(x1-x0)/step+2,ny=(y1-y0)/step+2;
   vector<V> inverse(nx*ny);
   for(int j=0;j<ny;j++)for(int i=0;i<nx;i++){
    V p={(x0+i*step+.5f)*sx-.5f,(y0+j*step+.5f)*sy-.5f};
    inverse[j*nx+i]=rig.inverse(p,pose,k);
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
 for(int i=start;i<end;i++){
  m.draw(float(i%(6*fps))/fps,w,h,out);
  if(i%30==0)cerr<<"frame "<<i<<"\n";
  if(fwrite(out.data(),4,w*h,stdout)!=size_t(w*h))return 2;
 }
}
