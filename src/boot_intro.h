#pragma once
#include "eye.h"
#include <math.h>

// Starheart intro: a rounded vector wordmark, a sapphire ball bouncing
// around the circular screen, then the ball splits into the resting eyes.
// Render scanlines directly; no framebuffer, textures, or SD reads.
class BootIntro {
  struct Shape {
    float x=0,y=0,rx=0,ry=0,cs=1,sn=0;
    uint16_t color=0;
    bool on=false;
  };
  Shape parts[5];
  int whiteRows=0;
  float bloom=0;
  static constexpr float Origin=313.5f, Full=395.f;
  static float reach(float radius,float dy){
    return sqrtf(fmaxf(0,radius*radius-dy*dy));
  }

  uint32_t clockMs=0;
  Shape stars[32];
  bool first=false,sky=false;
  EyeConfig cfg;
  unsigned variant=0;
  float pop=0, wink=0, merge=0, expression=0, wiggle=0;
  float titleScale=1, titleAlpha=0;
  static constexpr float LogoX=118.5f, LogoY=232.5f, MarkX=181, MarkY=-14;
  Rect previous={0,0,-1,-1};
  int last=-1;
  static constexpr float C=232.5f;
  static constexpr uint16_t LightBlue=0x54BF;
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
  static float tx(float x,float scale) { return LogoX+MarkX+(x-MarkX)*scale; }
  static float ty(float y,float scale) { return LogoY+MarkY+(y-MarkY)*scale; }
  Rect titleBounds() const {
    if(titleAlpha<=0)return {0,0,-1,-1};
    return {(int16_t)floorf(tx(-7,titleScale)),(int16_t)floorf(ty(-44,titleScale)),
            (int16_t)ceilf(tx(264,titleScale)),(int16_t)ceilf(ty(44,titleScale))};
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
    const unsigned white=blend(0,0xF7DF,titleAlpha), blue=loading?white:blend(0,0x7CFF,titleAlpha);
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
    // The colon winks, then its two dots meet at the launch point.
    float gap=11*(1-merge),cx=181+14*merge;
    float w=4.8f*pop;
    if(w>.1f) {
      line(cx-5*wink,-gap,cx+5*wink,-gap,w*(1-.5f*wink),blue);
      line(cx,gap,cx,gap,w,blue);
      float k=pop*(1-merge);
      if(k>.02f) {
        float a=expression;
        if(a>.02f) {
          const uint16_t pink=blend(0,0xFAD4,a);
          if(variant==0) {
            // The cat is sideways. Grow a rounded tongue behind the two lobes.
            float tip=213+17*a, tilt=3*wiggle;
            line(213,0,tip,tilt,7*a,pink);
            line(214,0,tip-3*a,tilt,1.1f*a,blend(0,0xC08C,a));
          } else if(variant==1) {
            for(int side=-1;side<=1;side+=2){
              for(int i=-1;i<=1;i++){
                float x=201+8*i;
                line(x,25*side,x+5*i*a,side*(25+12*a+2*wiggle),1.45f*a,blue);
              }
              line(184,21*side,190,23*side,2.4f*a,pink);
            }
          } else if(variant==2) {
            float x=224+22*a,cy=-9-10*a+3*wiggle;
            for(int side=-1;side<=1;side+=2)
              line(x+5*side*a,cy-4*a,x,cy+3*a,5.6f*a,pink);
          } else {
            for(int i=0;i<2;i++){
              float x=i?229:242,cy=i?22:-15;
              float r=a*(i?6.f:10.f)+wiggle*(i?-2.f:2.f);
              line(x-r,cy,x+r,cy,1.5f*a,white);
              line(x,cy-r,x,cy+r,1.5f*a,white);
              line(x,cy,x,cy,3.2f*a,blue);
            }
          }
        }
        for(int i=0;i<2;++i) {
          float sign=i?1.f:-1.f;
          float ax=0,ay=0;
          for(int j=1;j<=16;++j) {
            float t=j/16.f,u=1-t;
            float bx=3*u*u*t*24+3*u*t*t*26+t*t*t*1;
            float by=sign*(3*u*t*t*26+t*t*t*17);
            line(201+ax*k,ay*k,201+bx*k,by*k,3.3f*k,blue);
            ax=bx;ay=by;
          }
        }
      }
    }
  }
  // The first visitor traces a loop and lands between the eyes.
  static void firefly(float t,float &x,float &y){
    float angle=3.141593f*(1.17f+2.18f*smooth((t-2600)/4220));
    float orbit=1-smooth((t-5800)/1080);
    x=166*cosf(angle)*orbit;
    y=153*sinf(angle)*orbit+14*sinf(t*.007f)*orbit;
  }
  void meeting(float t){
    auto bump=[&](float start,float duration){
      float a=sinf(3.141593f*clamp((t-start)/duration));return a*a;
    };
    float split=smooth(t/980), stretch=smooth((t-160)/740);
    float startle=bump(6300,870),lean=smooth((t-7980)/860)*(1-smooth((t-9340)/1110));
    float x,y;firefly(t-160,x,y);
    float track=smooth((t-2770)/520)*(1-smooth((t-6570)/610));
    float glint=smooth((t-6830)/330)*(1-smooth((t-8260)/550));
    for(auto &s:stars)s=Shape{};
    for(int i=0;i<2;++i){
      float side=i?1:-1;
      float open=i?smooth((t-1740)/800):smooth((t-900)/680)*(1-.8f*bump(1440,530));
      open*=1-.94f*bump(2450,345);
      if(!i)open*=1-.96f*bump(9150,570);
      float rx=14+(cfg.eyeRadiusX-14)*stretch-10*stretch*(1-open)-6*startle;
      float ry=14-6*stretch+open*(cfg.eyeRadiusY-8+8*startle-14*lean);
      float cx=C+side*(cfg.eyeRadiusX+6)*split+10*track*x/166;
      float cy=C-7*split+13*(1-open)*stretch+8*track*y/166+12*lean-6*startle;
      float px=cx-side*(.29f*rx+8*lean)+track*x*.112f;
      float py=cy+open*(.09f*ry+track*y*.14f-8*lean);
      float pupil=cfg.pupilRadius*(1-.39f*startle+.17f*lean-.12f*track);
      parts[i]=ellipse(cx,cy,rx,ry,side*open*open*(.3f+.08f*lean),blend(LightBlue,cfg.colIris,stretch));
      parts[2+i]=ellipse(px,py,pupil*smooth(open/.96f),pupil*open,0,cfg.colWhite);
      // Tiny twin hearts in the pupils catch the light of the burst.
      for(int j=0;j<2;++j){
        float dir=j?1:-1;
        stars[26+2*i+j]=ellipse(px+dir*6*glint,py-5,8*glint,14*glint,dir*.68f,0x9EFF);
      }
    }
    for(int k=0;k<12;++k){
      float u=t-k*23, fx,fy;firefly(u,fx,fy);
      float r=(1-k/12.f)*smooth((u-2500)/480)*(1-smooth((u-6520)/350));
      stars[11-k]=ellipse(C+fx,C+fy,9*r,9*r,0,blend(0x115E,0xFFFF,r));
    }
    float blast=smooth((t-6740)/1080),spark=bump(6650,1130);
    for(int k=0;k<14;++k){
      float a=k*6.2831853f/14+.3f*blast;
      float d=(k%2?174:135)*blast;
      stars[12+k]=ellipse(C+cosf(a)*d,C+sinf(a)*d,12*spark,2.4f*spark,a,k%2?0x8EFF:0xFFFF);
    }
  }
  // An icy comet enters over the rim and spins into the constellation.
  void comet(float t){
    for(int i=0;i<32;++i){
      float u=clamp((t-12*i)/1320);
      float a=-2.5f+6.2831853f*u;
      float d=244*(1-smooth(u));
      float size=(1-i/32.f)*(1-.72f*smooth((t-1170)/470));
      stars[31-i]=ellipse(C+d*cosf(a),C+d*sinf(a),11*size,9*size,a,blend(0x103B,0xEFFF,size));
    }
  }
  // A spiral settles into a beating heart, then feeds the two dots of :3.
  void constellation(float ms) {
    auto beat=[&](float start){
      float t=clamp((ms-start)/420.f);
      return sinf(t*3.141593f)*(1-t);
    };
    float pulse=beat(1370)+beat(1920);
    float gather=smooth((ms-2360)/900);
    float fade=smooth((ms-2950)/310);
    titleAlpha=fade;pop=fade;wink=expression=wiggle=merge=0;
    for(int i=0;i<32;++i){
      float a=6.2831853f*i/32,sa=sinf(a);
      float scale=5.1f+1.6f*pulse;
      float hx=16*sa*sa*sa*scale;
      float hy=-(13*cosf(a)-5*cosf(2*a)-2*cosf(3*a)-cosf(4*a)+2)*scale;
      float u=smooth((ms-i*10)/1020);
      float radius=smooth(ms/620)*(1-u)*(138+35*sinf(3*a));
      float phase=a+3*(1-u);
      float x=C+(radius*sinf(phase)+u*hx)*(1-gather)+67*gather;
      float y=C+(radius*cosf(phase)+u*hy)*(1-gather)+(i<16?-11:11)*gather;
      float r=(2.6f+1.4f*u+2*pulse+.65f*cosf(a*5+ms*.005f))*(1-fade);
      float light=smooth((ms+230-i*7)/330);
      stars[i]=ellipse(x,y,r,r,0,blend(0,blend(0x129F,0xCFFF,.48f+.35f*cosf(a*2-ms*.004f)+pulse),light));
    }
  }
public:
  // Extend only the wordmark. Keep all bounce and eye-morph timings intact.
  static constexpr unsigned LogoExtra=1400;
  static constexpr unsigned Launch=980+LogoExtra, Catch=Launch+2780,
                            Split=Catch+420, Duration=Split+780;
  static constexpr unsigned Comet=1640, Welcome=Comet+3260, Extra=Welcome-320;
  static constexpr unsigned Meeting=10600, FirstDuration=Extra+Split+Meeting;
  static constexpr float Wall=216;
  struct Ball {
    float x=81,y=0,vx=-950,vy=-710,nx=0,ny=0;
    int age=1000,hits=0;
    void advance(int hold=46) {
      age+=2;
      if(age<hold)return; // Hold contact while the ball deforms.
      vy+=2.9f;
      x+=vx*.002f; y+=vy*.002f;
      float r2=x*x+y*y;
      if(r2<Wall*Wall)return;
      float r=sqrtf(r2);
      nx=x/r; ny=y/r; x=nx*Wall; y=ny*Wall;
      float v=vx*nx+vy*ny;
      if(v<=0)return;
      vx-=2*v*nx; vy-=2*v*ny;
      // Small alternating tangential kicks keep successive throws distinct.
      float kick=hits%2?175.f:-145.f;
      vx-=ny*kick; vy+=nx*kick;
      float k=(hits%2?1170.f:990.f)/sqrtf(vx*vx+vy*vy);
      vx*=k; vy*=k; ++hits; age=0;
    }
  };
  static Ball bounce(unsigned ms,unsigned path=0) {
    Ball b;
    if(path==1){b.vx=830;b.vy=-870;}
    if(path==2){b.vx=-1090;b.vy=430;}
    if(path==3){b.vx=540;b.vy=1060;}
    for(unsigned i=2;i<=ms;i+=2)b.advance();
    return b;
  }
private:
  // Keep the physics clock independent of the logo-to-face timeline.
  // Advancing the ball incrementally costs the same after a minute of waiting.
  static constexpr unsigned PauseMs=480, TailMs=(Duration-Catch)*3/2;
  static constexpr unsigned ReverseFlight=Duration-TailMs-Launch-PauseMs;
  static constexpr unsigned StepMs=100;
  Ball moving, checkpoints[ReverseFlight/StepMs+1];
  uint32_t simulated=0,flightMs=0,delayMs=0;
  bool reverse=false,loading=false,released=false,waiting=false;
public:
  bool shutdownFrame(unsigned progress,Rect &dirty,void (*send)(const Rect&)=nullptr){
    if(progress>=Duration)return false;
    if(!reverse){
      reverse=true;bloom=Full;
      // Cache physics states only. Each reverse seek needs at most 49 steps.
      Ball state=bounce(0,variant);
      for(unsigned ms=0;ms<=ReverseFlight;ms+=2){
        if(ms%StepMs==0)checkpoints[ms/StepMs]=state;
        state.advance(18);
      }
    }
    return loadingFrame(Duration-1-progress,true,dirty,send);
  }
  bool loadingFrame(uint32_t elapsed,bool ready,Rect &dirty,void (*send)(const Rect&)=nullptr) {
    loading=true;
    clockMs=elapsed;
    // Stretch capture and opening by 50%, keeping the original farewell.
    constexpr unsigned tail=TailMs;
    const unsigned gate=first?Catch+Extra:(reverse?Duration:10000)-tail;
    if(reverse)released=elapsed>=gate;
    if(!released&&elapsed>=gate){
      if(!ready)waiting=true;
      if(waiting)delayMs=elapsed-gate;
      released=ready;
    }
    // Give the colon time to open before the dark seed springs free.
    constexpr unsigned pause=PauseMs;
    unsigned start=Launch+(first?Extra:0),flightStart=start+pause;
    unsigned timeline=elapsed-delayMs;
    if(timeline>=gate)timeline=start+(Catch-Launch)+(timeline-gate)*(first?3:2)/3;
    else if(timeline>=flightStart)timeline=start+(timeline-flightStart)*(Catch-Launch)/(gate-flightStart);
    else if(timeline>=start-150)timeline=timeline<flightStart-150?start-150:timeline-pause;
    flightMs=elapsed<flightStart?0:(released?gate+delayMs:elapsed)-flightStart;
    // Reverse playback seeks from the launch state, with no sensor wait.
    if(reverse){
      unsigned index=flightMs/StepMs;
      moving=checkpoints[index];
      simulated=index*StepMs;
    }
    int prior=last;
    if(!frame(timeline,dirty))return false;
    if(last==prior)return true;
    float old=bloom;
    float t=clamp((float(elapsed)-start+150)/720);
    bloom=Full*smooth(t);
    int rows=466;
    // Use real elapsed time here. The animation clock has already been remapped.
    if(released)rows=int(466*(1-smooth((elapsed-delayMs-gate)/(first?420.f:630.f)))+.5f);
    if(elapsed>=start-150&&elapsed<flightStart){
      float wind=clamp((float(elapsed)-flightStart+150)/150);
      float pull=.15f*wind*wind*(1-wind);
      float r=4.8f+9.2f*smooth(t*3);
      titleAlpha=1-smooth(t*4+.63f);
      parts[0]=ellipse(Origin-moving.vx*pull,C-moving.vy*pull,r,r,0,blend(0xffff,0x0845,smooth(t*6)));
      dirty=join(dirty,bounds(parts[0]));
      previous=join(previous,bounds(parts[0]));
    }
    int oldRows=whiteRows;
    whiteRows=rows;
    auto emit=[&](Rect band){
      if(!band.empty()){if(send)send(band);else dirty=join(dirty,band);}
    };
    // Update only the two arcs crossing each band. Skip the filled interior.
    if(old!=bloom){
      float outerRadius=fmaxf(old,bloom),innerRadius=fminf(old,bloom);
      for(int y=0;y<466;y+=32){
        int end=y+31<466?y+31:465;
        float nearY=fmaxf(0,fmaxf(y-C,C-end)),farY=fmaxf(C-y,end-C);
        if(nearY>=outerRadius||reach(innerRadius,farY)>Origin+1)continue;
        float outer=reach(outerRadius,nearY)+1,inner=reach(innerRadius,farY)-1;
        auto band=[&](float l,float r){
          if(l<=465&&r>=0)emit({int16_t(fmaxf(0,l)),int16_t(y),int16_t(fminf(465,ceilf(r))),int16_t(end)});
        };
        if(inner<12)band(Origin-outer,Origin+outer);
        else {band(Origin-outer,Origin-inner);band(Origin+inner,Origin+outer);}
      }
    }
    if(reverse&&rows>oldRows)emit({0,int16_t(oldRows),465,int16_t(rows-1)});
    if(rows<oldRows)emit({0,int16_t(rows),465,int16_t(oldRows-1)});
    return true;
  }
  void reset(const EyeConfig &config=EyeConfig{},unsigned path=0,bool welcome=false) {
    first=welcome;sky=false;
    variant=path%4;
    reverse=loading=released=waiting=false;simulated=flightMs=delayMs=0;
    whiteRows=0;bloom=0;
    moving=bounce(0,variant);
    cfg=config; previous={0,0,-1,-1}; last=-1;
    titleAlpha=0; titleScale=1;
    for(auto &s:parts)s=Shape{};
  }
  bool frame(uint32_t elapsed,Rect &dirty) {
    dirty={0,0,-1,-1};
    if(elapsed>=(first?FirstDuration:Duration))return false;
    int tick=int((uint64_t(loading?clockMs:elapsed)*60+500)/1000);
    if(tick==last)return true;
    last=tick;
    sky=first&&elapsed<Welcome;
    if(sky){
      if(elapsed<Comet)comet(elapsed);else constellation(elapsed-Comet);
      Rect now=titleBounds();
      for(auto &s:stars)now=join(now,bounds(s));
      dirty=join(previous,now);previous=now;
      return true;
    }
    if(first){elapsed-=Extra;if(elapsed<Split)for(auto &s:stars)s=Shape{};}
    float ms=elapsed;
    titleScale=1; titleAlpha=smooth(ms/185)*(1-smooth((ms-800-LogoExtra)/180));
    pop=smooth((ms-130)/190)+.15f*sinf(3.141593f*clamp((ms-280)/210));
    // One wink, followed by a separate expression before the dots merge.
    wink=smooth((ms-490)/105)*(1-smooth((ms-690)/135));
    expression=smooth((ms-875)/225)*(1-smooth((ms-1740)/270));
    wiggle=expression*sinf(6.283185f*(ms-1100)/680);
    pop*=1+.045f*wiggle;
    merge=smooth((ms-710-LogoExtra)/240);
    if(loading){
      merge=smooth((ms-LogoExtra-590)/240);
      titleAlpha=smooth(ms/240)*(1-smooth((ms-LogoExtra-640)/300));
    }
    for(auto &s:parts)s=Shape{};
    if(elapsed>=(loading?790:850)+LogoExtra && elapsed<Split) {
      float appear=smooth((ms-850-LogoExtra)/130);
      float x=81,y=0,angle=0,rx=14,ry=14;
      if(loading && elapsed<Launch){
        // Wind up from the merged colon and match launch velocity at lift-off.
        float t=(ms-LogoExtra-790)/190;
        float pull=.190f*t*t*(1-t);
        x-=moving.vx*pull;
        y-=moving.vy*pull;
        appear=smooth(t/.65f);
      }
      if(elapsed>=Launch) {
        unsigned time=(elapsed<Catch?elapsed:Catch)-Launch;
        Ball b;
        if(loading){
          // Bound catch-up after a stalled device driver.
          if(!reverse&&flightMs-simulated>500)simulated=flightMs-500;
          while(flightMs-simulated>=2){moving.advance(18);simulated+=2;}
          b=moving;
        }else b=bounce(time,variant);
        x=b.x; y=b.y;
        float contact=1-smooth((b.age-24)/65.f);
        float flight=smooth((loading?flightMs:time)/75.f);
        angle=atan2f(b.vy,b.vx);
        rx+=4*flight; ry-=3*flight;
        if(contact>0) {
          float ripple=smooth(b.age/22.f)*(1-smooth((b.age-24)/65.f));
          parts[4]=ellipse(C+b.nx*230,C+b.ny*230,2*ripple,31*ripple,atan2f(b.ny,b.nx),0x7CFF);
          angle=atan2f(b.ny,b.nx);
          rx-=10*contact;ry+=11*contact;
          x+=b.nx*(14-rx)*contact; y+=b.ny*(14-rx)*contact;
        }
        if(elapsed>=Catch) {
          float t=(ms-Catch)/(Split-Catch),u=1-t;
          float tangent=loading&&!first?.21f:.12f;
          float ax=x+b.vx*tangent,ay=y+b.vy*tangent;
          float k=fminf(1,210/fmaxf(1,sqrtf(ax*ax+ay*ay)));
          x=u*u*(u*x+3*t*ax*k);y=u*u*(u*y+3*t*ay*k);
          rx+=(14-rx)*smooth(t);ry+=(14-ry)*smooth(t);
        }
      }
      uint16_t color=blend(0x7CFF,LightBlue,appear);
      if(loading){
        // Keep the flight dark on white. Recover the iris seed during capture.
        color=blend(LightBlue,0x0845,smooth((Split-ms)/420));
        parts[4].color=0x0845;
      }
      parts[0]=ellipse(C+x,C+y,rx*appear,ry*appear,angle,color);
    } else if(first&&elapsed>=Split){
      meeting(ms-Split);
    } else if(elapsed>=Split) {
      float t=(ms-Split)/(Duration-Split);
      float spread=smooth(t/.79f),grow=smooth((t-.05f)/.92f);
      float spring=sinf(6.283185f*grow)*grow*(1-grow);
      float rx=14+(cfg.eyeRadiusX-14)*grow-20*spring;
      float ry=14+(cfg.eyeRadiusY-14)*grow+19*spring;
      float sep=(cfg.eyeRadiusX+6)*spread;
      float pupil=cfg.pupilRadius*smooth((t-.37f)/.58f);
      for(int i=0;i<2;++i) {
        float side=i?1.f:-1.f;
        parts[i]=ellipse(C+side*sep,C-7*grow,rx,ry,side*.3f*grow,
                         blend(LightBlue,cfg.colIris,grow));
        parts[i+2]=ellipse(C+side*(sep-.29f*rx*grow),C-7*grow+.09f*ry,pupil,pupil,0,cfg.colWhite);
      }
    }
    Rect now=titleBounds();
    if(first&&elapsed>=Split)for(auto &s:stars)now=join(now,bounds(s));
    for(auto &s:parts)now=join(now,bounds(s));
    dirty=join(previous,now);previous=now;
    return true;
  }
  void renderRow(int y,int x0,int x1,uint16_t *out,int step) const {
    bool light=y<whiteRows&&bloom>=Full;
    for(int x=x0;x<=x1;++x)out[(x-x0)*step]=light?0xffff:0;
    if(y<whiteRows&&bloom>0&&bloom<Full){
      float half=reach(bloom,y-C);
      if(half>0)paintSpan(Origin-half,Origin+half,0xffff,x0,x1,out,step,-1,466);
    }
    paintTitle(y,x0,x1,out,step);
    if(!sky)for(auto &s:parts){
      if(!s.on)continue;
      if(loading&&bloom==0&&s.color==0x0845){
        Shape bright=s;bright.color=0xffff;
        paint(bright,y,x0,x1,out,step,0,465);
      }else paint(s,y,x0,x1,out,step,0,465);
    }
    if(first)for(auto &s:stars)if(s.on&&fabsf(y-s.y)<=s.rx+s.ry+1)paint(s,y,x0,x1,out,step,0,465);
  }
};
