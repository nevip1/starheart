#pragma once
#include <initializer_list>
#include "motions.h"
#include <math.h>
enum class Cue { Idle, Pet, Hold, Poke, Double, Gentle, Flip, Lift, Land, Up, Down, Across, Charge, Low, Unplug, Count };
class Personality {
  Motion history[3]={Motion::Count,Motion::Count,Motion::Count};
  float pressure=0;
  static float unit(float x){return fmaxf(0,fminf(1,x));}
public:
  float trust=.35f, energy=.75f, curiosity=.6f, irritation=0;
  bool charging=false, low=false;
  void tick(float dt,bool asleep) {
    pressure=fmaxf(0,pressure-dt*.72f);
    irritation=fmaxf(0,irritation-dt*.042f);
    trust+=(.35f-trust)*dt*.002f;
    curiosity+=(.64f-curiosity)*dt*.035f;
    energy=unit(energy+dt*(charging?.034f:asleep?.017f:-.0018f));
    if(low&&!charging)energy=fminf(.19f,energy);
  }
  Motion choose(Cue c,float random) {
    using M=Motion;
    auto pick=[&](std::initializer_list<M> list){
      unsigned start=unsigned(random*list.size())%list.size();
      for(int avoid=3;avoid>=0;--avoid)for(unsigned j=0;j<list.size();++j){
        M m=list.begin()[(start+j)%list.size()];
        bool ok=true;for(int k=0;k<avoid;++k)if(m==history[k])ok=false;
        if(ok){history[2]=history[1];history[1]=history[0];return history[0]=m;}
      }
      return M::Peek;
    };
    switch(c) {
      case Cue::Hold: case Cue::Pet: {
        bool tense=irritation>.38f;
        pressure=0;irritation=unit(irritation-.38f);trust=unit(trust+.085f);
        curiosity=unit(curiosity-.1f);
        if(tense)return pick({M::Soothe,M::Nestle,M::Shy});
        if(c==Cue::Hold||energy<.29f)return pick({M::Melt,M::Nestle,M::Soothe,M::Purr});
        if(trust>.62f)return pick({M::Purr,M::Tickle,M::Nuzzle,M::ChinLift,M::Melt});
        return pick({M::Nestle,M::ChinLift,M::Nuzzle,M::Shy});
      }
      case Cue::Double: case Cue::Poke:
        pressure+=1;curiosity=unit(curiosity+.11f);
        if(pressure>2.2f)irritation=unit(irritation+.29f);
        if(irritation>.72f)return pick({M::Glare,M::Sulky,M::Roll});
        if(pressure>2.2f||irritation>.38f)return pick({M::SideEye,M::Dodge,M::Peek});
        if(c==Cue::Double)return pick({M::Skip,M::Excited,M::Tickle});
        return pick({M::Boop,M::Inspect,M::Wonder,M::Hello});
      case Cue::Gentle:energy=unit(energy-.035f);return pick({M::Rattle,M::Unsure,M::Float,M::Anxious});
      case Cue::Flip:return pick({M::Dangle,M::Invert,M::HangPeek});
      case Cue::Lift:return pick({M::Lift,M::Hello,M::Startle,M::Wonder});
      case Cue::Land:return pick({M::Land,M::Settle,M::Nod});
      case Cue::Up:return pick({M::Wonder,M::Lift,M::Spark});
      case Cue::Down:return pick({M::Sad,M::Settle,M::Shy});
      case Cue::Across:return pick({M::Shiver,M::Dodge,M::Rattle});
      case Cue::Charge:return pick({M::PowerRush,M::Recharge,M::ChargeSip});
      case Cue::Unplug:return pick({M::CableTug,M::ReleaseHop,M::Unsure});
      case Cue::Low:return pick({M::Spent,M::Doze,M::Sad});
      default:
        if(irritation>.48f)return pick({M::SideEye,M::Sulky,M::Roll,M::Sneak});
        if(energy<.32f)return pick({M::Doze,M::Breathe,M::Drift,M::Settle});
        if(curiosity>.7f)return pick({M::Firefly,M::Listen,M::Track,M::Recall,M::Peek});
        if(trust>.6f&&random<.45f)return pick({M::Shy,M::Purr,M::Hello,M::Nod});
        return pick({M::Horizon,M::Sneak,M::Listen,M::Firefly,M::Drift,M::Recall,M::Breathe,M::Track,M::Peek});
    }
  }
};
