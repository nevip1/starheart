#pragma once
#include "eye.h"
#include <math.h>

// Starheart intro: a rounded vector wordmark, a sapphire ball bouncing
// around the circular screen, then a soft iris-to-black reveal.
// Render scanlines directly; no framebuffer, textures, or SD reads.
class BootIntro {
  struct Shape {
    float x=0,y=0,rx=0,ry=0,cs=1,sn=0;
    uint16_t color=0;
    bool on=false;
  };
  Shape field, prevField, comet, core, iris, shadow;
  float titleScale=1, titleAlpha=0;
  static constexpr float LogoX=132.5f, LogoY=232.5f, MarkX=181, MarkY=-14;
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
  static void paintSpan(float lo,float hi,uint16_t color,int x0,int x1,uint16_t *out,int step,float clipL,float clipR) {
    lo=fmaxf(lo,clipL); hi=fminf(hi,clipR);
    int l=(int)fmaxf(x0,ceilf(lo-.5f)),r=(int)fminf(x1,floorf(hi+.5f));
    if(l>r)return;
    auto edge=[&](int x) {
      float a=fminf(x+.5f,hi)-fmaxf(x-.5f,lo);
      uint16_t &p=out[(x-x0)*step];
      if(a>0)p=a>=.999f?color:blend(p,color,a);
    };
    edge(l);
    if(r>l) {
      uint16_t *p=out+(l+1-x0)*step;
      for(int x=l+1;x<r;++x,p+=step)*p=color;
      edge(r);
    }
  }
  static void paint(const Shape &s,int y,int x0,int x1,uint16_t *out,int step,float clipL,float clipR) {
    float lo,hi;
    if(span(s,y,lo,hi))paintSpan(lo,hi,s.color,x0,x1,out,step,clipL,clipR);
  }
  static bool same(const Shape &a,const Shape &b) {
    return a.on==b.on && (!a.on || (a.x==b.x && a.y==b.y && a.rx==b.rx && a.ry==b.ry && a.color==b.color));
  }
  static float tx(float x,float scale) { return LogoX+MarkX+(x-MarkX)*scale; }
  static float ty(float y,float scale) { return LogoY+MarkY+(y-MarkY)*scale; }
  Rect titleBounds() const {
    if(titleAlpha<=0)return {0,0,-1,-1};
    return {(int16_t)floorf(tx(-7,titleScale)),(int16_t)floorf(ty(-34,titleScale)),
            (int16_t)ceilf(tx(201,titleScale)),(int16_t)ceilf(ty(29,titleScale))};
  }
  // Rasterize a round-ended vector stroke as a rectangle plus two circles.
  // The intersection is contiguous, so one antialiased span is sufficient.
  static void stroke(float ax,float ay,float bx,float by,float r,uint16_t color,int y,int x0,int x1,uint16_t *out,int step) {
    if(y<fminf(ay,by)-r || y>fmaxf(ay,by)+r)return;
    float lo=1e6f,hi=-1e6f;
    auto include=[&](float x) { lo=fminf(lo,x); hi=fmaxf(hi,x); };
    auto cap=[&](float x,float cy) {
      float d=r*r-(y-cy)*(y-cy);
      if(d>0) { float w=sqrtf(d);include(x-w);include(x+w); }
    };
    cap(ax,ay);cap(bx,by);
    float dx=bx-ax,dy=by-ay,len=sqrtf(dx*dx+dy*dy);
    if(len>.01f) {
      float nx=-dy*r/len,ny=dx*r/len;
      float px[]={ax+nx,bx+nx,bx-nx,ax-nx};
      float py[]={ay+ny,by+ny,by-ny,ay-ny};
      for(int i=0;i<4;++i) {
        int j=(i+1)&3;
        if(y>=fminf(py[i],py[j])&&y<=fmaxf(py[i],py[j])) {
          if(fabsf(py[i]-py[j])<.0001f) { include(px[i]);include(px[j]); }
          else include(px[i]+(px[j]-px[i])*(y-py[i])/(py[j]-py[i]));
        }
      }
    }
    if(lo<hi)paintSpan(lo,hi,color,x0,x1,out,step,0,465);
  }
  void paintTitle(int y,int x0,int x1,uint16_t *out,int step) const {
    if(titleAlpha<=0)return;
    Rect box=titleBounds();
    if(y<box.y0||y>box.y1||x1<box.x0||x0>box.x1)return;
    const unsigned white=blend(0,0xF7DF,titleAlpha), blue=blend(0,0x7CFF,titleAlpha);
    auto line=[&](float ax,float ay,float bx,float by,float width,uint16_t col) {
      stroke(tx(ax,titleScale),ty(ay,titleScale),tx(bx,titleScale),ty(by,titleScale),
             width*titleScale,col,y,x0,x1,out,step);
    };
    // Hand-drawn rounded lowercase n, e, v; no bitmap typography.
    static const float n[][2]={{0,19},{0,-16},{0,-5},{6,-13},{14,-17},{24,-17},{33,-12},{37,-4},{37,19}};
    static const float e[][2]={{96,0},{56,0},{56,-5},{61,-13},{69,-17},{82,-17},{91,-12},{96,-5},{96,0},{56,0},{57,9},{64,16},{75,20},{87,18},{94,13}};
    static const float v[][2]={{110,-16},{130,20},{150,-16}};
    auto path=[&](const float (*p)[2],int count,float w,uint16_t col) {
      for(int i=1;i<count;++i)line(p[i-1][0],p[i-1][1],p[i][0],p[i][1],w,col);
    };
    path(n,sizeof(n)/sizeof(n[0]),3.4f,white);
    path(e,sizeof(e)/sizeof(e[0]),3.4f,white);
    path(v,sizeof(v)/sizeof(v[0]),3.4f,white);
    // Actual copyright mark: rounded ring and a C, aligned above the baseline.
    for(int i=0;i<20;++i) {
      float a=i*6.2831853f/20,b=(i+1)*6.2831853f/20;
      line(MarkX+13*cosf(a),MarkY+13*sinf(a),MarkX+13*cosf(b),MarkY+13*sinf(b),1.6f,blue);
    }
    static const float c[][2]={{186,-18},{183,-21},{179,-21},{175,-18},{174,-14},{175,-10},{179,-7},{183,-7},{186,-10}};
    path(c,sizeof(c)/sizeof(c[0]),1.4f,blue);
  }
public:
  struct Ball { float x,y,dx,dy; unsigned hits; };
  static constexpr float Wall=216.f, Speed=600.f;
  static constexpr unsigned Launch=1500, Coast=3500, Center=3900, EndWipe=4460, Duration=4500;
  // Analytic ray/circle collision. Consume the full elapsed distance, even
  // when a display frame is skipped; reflect velocity at the actual wall normal.
  static Ball bounce(float seconds) {
    Ball b={LogoX+MarkX-C,LogoY+MarkY-C,.76f,.6499231f,0};
    float remaining=fmaxf(0,seconds)*Speed;
    for(int i=0;i<24 && remaining>0;++i) {
      float dot=b.x*b.dx+b.y*b.dy;
      float d=fmaxf(0,dot*dot+Wall*Wall-b.x*b.x-b.y*b.y);
      float hit=fmaxf(0,-dot+sqrtf(d));
      if(remaining<hit) { b.x+=b.dx*remaining;b.y+=b.dy*remaining;break; }
      b.x+=b.dx*hit;b.y+=b.dy*hit;remaining-=hit;
      float len=sqrtf(b.x*b.x+b.y*b.y);
      float nx=b.x/len,ny=b.y/len;
      float n=b.dx*nx+b.dy*ny;
      b.dx-=2*n*nx;b.dy-=2*n*ny;
      b.x=nx*(Wall-.001f);b.y=ny*(Wall-.001f);++b.hits;
    }
    return b;
  }
  void reset() {
    previous={0,0,-1,-1}; last=-1;
    titleScale=1;titleAlpha=0;
    field=prevField=comet=core=iris=shadow=Shape{};
  }
  bool frame(uint32_t elapsed,Rect &dirty) {
    dirty={0,0,-1,-1};
    if(elapsed>=Duration)return false;
    int tick=elapsed/16;
    if(tick==last)return true;
    bool first=last<0;last=tick;
    if(elapsed>=EndWipe) {
      if(!field.on&&!core.on&&titleAlpha<=0)return true;
      field=comet=core=iris=shadow=Shape{};titleAlpha=0;
      dirty={0,0,465,465};previous={0,0,-1,-1};return true;
    }
    float ms=elapsed;
    titleAlpha=smooth(ms/240.f)*(1-smooth((ms-650)/420));
    titleScale=1-.86f*smooth((ms-650)/420);
    float bloom=smooth((ms-980)/520);
    float mx=LogoX+MarkX,my=LogoY+MarkY;
    field=ellipse(mx+(C-mx)*bloom,my+(C-my)*bloom,230*bloom,230*bloom,0,
                  blend(0x24BF,Pearl,smooth((ms-1030)/310)));
    comet=core=iris=shadow=Shape{};
    if(ms>=800 && ms<Center) {
      float appear=smooth((ms-800)/260);
      float x=mx,y=my,angle=0;
      float rx=9.5f,ry=9.5f;
      if(ms>=Launch) {
        float travel=(fminf(ms,Coast)-Launch)/1000.f;
        // Accelerate gently from the stationary copyright dot, then
        // travel at constant speed between reflections.
        travel=travel<.12f?travel*travel/.24f:travel-.06f;
        Ball b=bounce(travel);
        if(ms<Coast) {
          x=C+b.x;y=C+b.y;angle=atan2f(b.dy,b.dx);
          // Briefly compress at the wall and relax as the ball moves away.
          float wall=fmaxf(0,1-(Wall-sqrtf(b.x*b.x+b.y*b.y))/20);
          rx=9.5f-2.f*wall;ry=9.5f+2.f*wall;
          if(wall>0) angle=atan2f(b.y,b.x);
        } else {
          // A cubic ease-out retains the last bounce tangent, then settles centrally.
          float t=clamp((ms-Coast)/(Center-Coast)),u=1-t;
          float bx=b.x+b.dx*Speed*.1333f,by=b.y+b.dy*Speed*.1333f;
          float r=sqrtf(bx*bx+by*by);
          if(r>Wall) { bx*=Wall/r; by*=Wall/r; }
          x=C+u*u*u*b.x+3*u*u*t*bx;
          y=C+u*u*u*b.y+3*u*u*t*by;
        }
      }
      uint16_t inner=blend(0xA63F,Sapphire,smooth((ms-1000)/280));
      comet=ellipse(x,y,(rx+2.0f)*appear,(ry+2.0f)*appear,angle,blend(blend(0x7CFF,LightBlue,bloom),Sapphire,smooth((ms-Coast)/(Center-Coast))));
      core=ellipse(x,y,rx*appear,ry*appear,angle,inner);
    }
    if(ms>=Center) {
      float p=smooth((ms-Center)/(EndWipe-Center-35.f));
      float r=11.5f+224*p;
      float ring=2+8*p*(1-p);
      iris=ellipse(C,C,r,r,0,blend(Sapphire,0,smooth((p-.75f)/.25f)));
      shadow=ellipse(C,C,fmaxf(0,r-ring),fmaxf(0,r-ring),0,blend(Sapphire,0,smooth((ms-Center)/100.f)));
    }
    Rect now=join(titleBounds(),join(join(bounds(comet),bounds(core)),bounds(iris)));
    dirty=first?Rect{0,0,465,465}:join(previous,now);
    if(!same(field,prevField))dirty=join(dirty,join(bounds(field),bounds(prevField)));
    previous=now;prevField=field;
    return true;
  }
  void renderRow(int y,int x0,int x1,uint16_t *out,int step) const {
    for(int x=x0;x<=x1;++x)out[(x-x0)*step]=0;
    float d=230.f*230.f-(y-C)*(y-C);
    if(d<=0)return;
    float width=sqrtf(d),lo=C-width,hi=C+width;
    paint(field,y,x0,x1,out,step,lo,hi);
    paint(comet,y,x0,x1,out,step,lo,hi);
    paint(core,y,x0,x1,out,step,lo,hi);
    paint(iris,y,x0,x1,out,step,lo,hi);
    paint(shadow,y,x0,x1,out,step,lo,hi);
    paintTitle(y,x0,x1,out,step);
  }
};
