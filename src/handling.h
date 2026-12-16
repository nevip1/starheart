#pragma once
#include "personality.h"
// Acceleration in g. Require rest before a lift and a quiet, changed pose
// afterwards. Reject continuous motion until the device settles again.
struct Handling {
  float rest=0,window=0,quiet=0,baseZ=0;
  float elapsed=1,previousX=0,previousY=0,cool=0,wear=0,moving=0;
  bool pending=false;
  bool armed=false,held=false;
  int reversals=0;
  Cue update(float dt,float vertical,float z,float jerk,float jx,float jy) {
    cool=fmaxf(0,cool-dt); wear=fmaxf(0,wear-dt);
    bool still=jerk<.095f;
    rest=still?rest+dt:0;
    if(rest>.45f)moving=0;
    else if(!still)moving+=dt;
    if(moving>.85f)wear=1.6f;
    if(rest>1.3f && window<=0 && !wear){armed=true;baseZ=z;}
    if(armed && jerk>.17f) {armed=false;window=1.35f;}
    if(window>0)window-=dt;
    elapsed+=dt;
    if(elapsed>.34f)reversals=0;
    if(jerk>=.9f){pending=false;reversals=0;cool=1.1f;window=0;}
    if(wear>0){pending=false;window=0;reversals=0;armed=false;return Cue::Count;}
    if(cool>0)return Cue::Count;
    if(pending) {
      quiet=still?quiet+dt:0;
      if(quiet>.14f) { pending=false; cool=2.2f;return Cue::Gentle; }
      if(elapsed>.48f)pending=false;
      return Cue::Count;
    }
    if(window>0 && rest>.3f && vertical<.75f) {
      if(fabsf(baseZ)>.84f && fabsf(z)<.66f) {
        held=true;window=0;cool=1.8f;return Cue::Lift;
      }
      if(held && fabsf(z)>.88f && fabsf(baseZ)<.7f) {
        held=false;window=0;cool=1.6f;return Cue::Land;
      }
    }
    float mag=sqrtf(jx*jx+jy*jy);
    if(mag>.29f && elapsed>.085f &&
       (!reversals || jx*previousX+jy*previousY<-.55f*mag)) {
      previousX=jx/mag;previousY=jy/mag;elapsed=0;
      if(++reversals>=3) {
        reversals=0;pending=true;quiet=0;window=0;
      }
    }
    return Cue::Count;
  }
};

// Learn the in-plane gravity direction independently of display rotation.
// Hold the first upright pose briefly. Flat and side-on readings cannot flip.
struct Orientation {
  float ux=0,uy=0,stable=0,opposite=0,back=0;
  bool ready=false,flipped=false;
  bool sample(float x,float y,float z,float dt,float motion) {
    float xy=sqrtf(x*x+y*y),g2=xy*xy+z*z;
    bool valid=g2>.64f&&g2<1.44f&&motion<.34f;
    if(!ready) {
      if(!valid||xy<.57f){stable=0;return false;}
      if(!stable || (ux*x+uy*y)<.94f*xy) {
        ux=x/xy;uy=y/xy;stable=0;
      }
      stable+=dt;
      ready=stable>=.25f;
      return false;
    }
    float dot=ux*x+uy*y;
    bool upside=valid&&xy>.46f&&dot<-.72f*xy;
    if(upside)opposite+=dt;
    else opposite=fmaxf(0,opposite-2*dt);
    back=valid&&(xy<.4f||dot>-.3f*xy)?back+dt:0;
    if(back>.28f){flipped=false;opposite=0;}
    if(!flipped&&opposite>=.28f){flipped=true;return true;}
    return false;
  }
};
