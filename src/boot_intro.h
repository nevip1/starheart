#pragma once
#include "eye.h"
#include <math.h>

// Original Starheart intro: a pearl-light disc, a pair of small sapphire
// droplets following a tightening orbit, then a soft iris-to-black reveal.
// Render scanlines directly; no framebuffer, textures, or SD reads.
class BootIntro {
  struct Shape {
    float x=0,y=0,rx=0,ry=0,cs=1,sn=0;
    uint16_t color=0;
    bool on=false;
  };
  Shape field, comet, core, trail, iris, shadow;
  Rect previous={0,0,-1,-1};
  int last=-1;
  static constexpr float C=232.5f;
  static constexpr uint16_t Pearl=0xE73F, Sapphire=0x1956, LightBlue=0x7CFF;
  static float clamp(float x) { return fminf(1,fmaxf(0,x)); }
  static float smooth(float x) { x=clamp(x); return x*x*(3-2*x); }
  static uint16_t blend(uint16_t a,uint16_t b,float f) {
    unsigned k=(unsigned)(clamp(f)*256+.5f), inv=256-k;
    unsigned r=(((a>>11)*inv+(b>>11)*k+128)>>8);
    unsigned g=((((a>>5)&63)*inv+((b>>5)&63)*k+128)>>8);
    unsigned bl=(((a&31)*inv+(b&31)*k+128)>>8);
    return (r<<11)|(g<<5)|bl;
  }
  static Shape ellipse(float x,float y,float rx,float ry,float theta,uint16_t color) {
    Shape s;
    s.x=x; s.y=y; s.rx=rx; s.ry=ry; s.cs=cosf(theta); s.sn=sinf(theta); s.color=color;
    s.on=rx>.1f&&ry>.1f;
    return s;
  }
  static Rect bounds(const Shape &s) {
    if(!s.on) return {0,0,-1,-1};
    float r=fmaxf(s.rx,s.ry)+2;
    return {(int16_t)fmaxf(0,floorf(s.x-r)),(int16_t)fmaxf(0,floorf(s.y-r)),
            (int16_t)fminf(465,ceilf(s.x+r)),(int16_t)fminf(465,ceilf(s.y+r))};
  }
  static Rect join(Rect a,Rect b) {
    if(a.empty())return b;
    if(b.empty())return a;
    return {a.x0<b.x0?a.x0:b.x0,a.y0<b.y0?a.y0:b.y0,
            a.x1>b.x1?a.x1:b.x1,a.y1>b.y1?a.y1:b.y1};
  }
  // Solve the rotated ellipse cross-section for this scanline, then paint
  // solid spans with fractional edge coverage. No per-pixel trig or sqrt.
  static bool span(const Shape &s,int y,float &lo,float &hi) {
    if(!s.on) return false;
    float dy=y-s.y, u=1/(s.rx*s.rx),v=1/(s.ry*s.ry);
    float a=s.cs*s.cs*u+s.sn*s.sn*v;
    float b=s.cs*s.sn*(u-v)*dy;
    float d=a-(u*v)*dy*dy;
    if(d<=0)return false;
    float r=sqrtf(d)/a, center=s.x-b/a;
    lo=center-r; hi=center+r; return true;
  }
  static void paint(const Shape &s,int y,int x0,int x1,uint16_t *out,int step,float clipL,float clipR) {
    float lo,hi;
    if(!span(s,y,lo,hi))return;
    lo=fmaxf(lo,clipL); hi=fminf(hi,clipR);
    int l=(int)fmaxf(x0,ceilf(lo-.5f)),r=(int)fminf(x1,floorf(hi+.5f));
    if(l>r)return;
    auto edge=[&](int x) {
      float a=fminf(x+.5f,hi)-fmaxf(x-.5f,lo);
      uint16_t &p=out[(x-x0)*step];
      if(a>0)p=a>=.999f?s.color:blend(p,s.color,a);
    };
    edge(l);
    if(r>l) {
      uint16_t *p=out+(l+1-x0)*step;
      for(int x=l+1;x<r;++x,p+=step)*p=s.color;
      edge(r);
    }
  }
  static void position(float t,float &x,float &y,float &theta) {
    t=clamp(t);
    float radius=142*(1-smooth(t));
    float angle=-.7f+6.2831853f*1.35f*t;
    x=C+radius*cosf(angle);
    y=C+.80f*radius*sinf(angle);
    theta=angle+1.5707963f;
  }
public:
  static constexpr unsigned Duration=1700;
  void reset() {
    previous={0,0,-1,-1}; last=-1;
    field=ellipse(C,C,230,230,0,Pearl);
    comet=core=trail=iris=shadow=Shape{};
  }
  bool frame(uint32_t elapsed,Rect &dirty) {
    dirty={0,0,-1,-1};
    if(elapsed>=Duration)return false;
    int tick=elapsed/16;
    if(tick==last)return true;
    bool first=last<0; last=tick;
    if(elapsed>=1660) {
      if(!field.on)return true;
      field.on=false; comet=core=trail=iris=shadow=Shape{};
      dirty={0,0,465,465}; previous={0,0,-1,-1}; return true;
    }
    float t=clamp(elapsed/1090.f);
    float x,y,theta; position(t,x,y,theta);
    float q=smooth((elapsed-820.f)/270.f);
    float wave=sinf(t*16);
    float rx=(12+4*wave)*(1-q)+9*q, ry=(6-1.6f*wave)*(1-q)+9*q;
    comet=ellipse(x,y,rx+2.5f,ry+2.5f,theta,LightBlue);
    core=ellipse(x,y,rx,ry,theta,Sapphire);
    float tx,ty,ta; position(t-.052f,tx,ty,ta);
    float trailR=4.8f*(1-q);
    trail=ellipse(tx,ty,trailR*1.5f,trailR,ta,0x939F);
    iris=shadow=Shape{};
    if(elapsed>=1090) {
      float p=smooth((elapsed-1090.f)/570.f);
      float r=9+226*p;
      float ring=10.f*(1-p)+2;
      iris=ellipse(C,C,r,r,0,blend(Sapphire,0,smooth((p-.75f)/.25f)));
      shadow=ellipse(C,C,fmaxf(0,r-ring),fmaxf(0,r-ring),0,0);
      comet=core=trail=Shape{};
    }
    Rect now=join(join(bounds(comet),bounds(core)),join(bounds(trail),bounds(iris)));
    dirty=first?Rect{0,0,465,465}:join(previous,now);
    previous=now;
    return true;
  }
  void renderRow(int y,int x0,int x1,uint16_t *out,int step) const {
    // All background pixels are stable after the first frame; the caller
    // refreshes only the union of the previous and current moving shapes.
    for(int x=x0;x<=x1;++x)out[(x-x0)*step]=0;
    float lo,hi;
    if(!span(field,y,lo,hi))return;
    paint(field,y,x0,x1,out,step,lo,hi);
    paint(trail,y,x0,x1,out,step,lo,hi);
    paint(comet,y,x0,x1,out,step,lo,hi);
    paint(core,y,x0,x1,out,step,lo,hi);
    paint(iris,y,x0,x1,out,step,lo,hi);
    paint(shadow,y,x0,x1,out,step,lo,hi);
  }
};
