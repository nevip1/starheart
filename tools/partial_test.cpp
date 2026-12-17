// Prüft "nur Geändertes neu zeichnen": 900 Bilder mit Antippen, Schütteln, Neigen, Schlafen.
// Nach jedem Bild muss der Bildschirm exakt einem kompletten Neuzeichnen entsprechen.
//   g++ -O2 -Iinclude -Isrc tools/partial_test.cpp src/eye.cpp -o /tmp/pt && /tmp/pt
#include "eye.h"
#include <cstdio>
#include <cstring>
static uint16_t scr[466*466], ref[466*466];
static Rect uni(Rect a, Rect b){ if(a.empty())return b; if(b.empty())return a; Rect r; r.x0=a.x0<b.x0?a.x0:b.x0; r.y0=a.y0<b.y0?a.y0:b.y0; r.x1=a.x1>b.x1?a.x1:b.x1; r.y1=a.y1>b.y1?a.y1:b.y1; return r;}
static Rect even(Rect r){ r.x0&=~1; r.y0&=~1; r.x1|=1; r.y1|=1; if(r.x1>465)r.x1=465; if(r.y1>465)r.y1=465; return r;}
static int hist[10]; static long pxh[10]; static int drawn[10];
int main(){ EyeConfig cfg; Eye e(cfg); e.buildSprites();
 Rect prevFull={0,0,-1,-1}, prevOv[2]={{0,0,-1,-1},{0,0,-1,-1}}, prevZ={0,0,-1,-1}; uint32_t kS=0,kO=0,kZ=0; bool force=true;
 int bad=0; long px=0; int nd=0;
 for(int f=0; f<900; f++){
   if(f==100||f==400) e.tap(); if(f==200) e.shake(); if(f==500) e.forceSleepy(); if(f==850) e.poke();
   if(f>=300&&f<340) e.setTilt(true,.7f,.3f); if(f==340) e.setTilt(false,0,0);
   e.update(1/30.f);
   if(!force && e.shapeKey()==kS && e.overlayKey()==kO && e.zKey()!=kZ)e.prepareZ();
   else e.prepare();
   long before=px;
   auto draw=[&](Rect r){ if(r.empty())return; r=even(r); for(int y=r.y0;y<=r.y1;y++) e.renderRow(y,r.x0,r.x1,scr+y*466+r.x0,1); px+=(r.x1-r.x0+1)*(r.y1-r.y0+1);};
   uint32_t s=e.shapeKey(),o=e.overlayKey(),zk=e.zKey(); Rect ov[2]={e.overlayRect(0),e.overlayRect(1)}, z=e.zRect(); bool drew=false;
   if(force||s!=kS){ Rect now=uni(e.contentRect(),z); draw(uni(now,prevFull)); prevFull=now; hist[f/100]++; drew=true; }
   else { if(o!=kO){ for(int i=0;i<2;i++) draw(uni(ov[i],prevOv[i])); drew=true;} if(zk!=kZ){ draw(uni(z,prevZ)); prevFull=uni(prevFull,z); drew=true;} }
   prevOv[0]=ov[0]; prevOv[1]=ov[1]; prevZ=z; kS=s; kO=o; kZ=zk; force=false;
   if(drew){nd++; drawn[f/100]++; pxh[f/100]+=px-before;}
   Eye full=e;full.prepare();
   for(int y=0;y<466;y++) full.renderRow(y,0,465,ref+y*466,1);
   if(memcmp(scr,ref,sizeof scr)){ bad++; if(bad<5){int n=0; for(int i=0;i<466*466;i++) n+=scr[i]!=ref[i]; printf("Frame %d (%s): %d falsche Pixel\n",f,moodName(e.mood()),n);} }
 }
 for(int i=0;i<9;i++)printf("Bilder %d-%d: %3d gezeichnet, davon %3d ganz, im Schnitt %6ld Pixel\n",i*100,i*100+99,drawn[i],hist[i],drawn[i]?pxh[i]/drawn[i]:0);
 printf("Fehlerhafte Bilder: %d\n",bad);
 return bad ? 1 : 0;
}
