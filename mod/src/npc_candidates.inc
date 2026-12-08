// Some AC2 actors keep the listener installed after the gauge reaches -1.
// The before/after values must belong to the same live actor and gauge.
static constexpr bool crossedTerminalHealth(bool sameOwner,int before,int after){
  return sameOwner && before>0 && after<=0;
}

// One entry per tracked actor and hand. Missing geometry cannot prove separation.
struct ActorContact {
  unsigned long long lastFrame=0,clearSince=0;
  bool held=false,clearing=false;
  bool step(unsigned long long frame,unsigned long long now,bool observed,bool overlap,bool moving,bool matched=true){
    if(!frame || frame<=lastFrame)return false;
    if(frame-lastFrame!=1 || now<clearSince)clearing=false;
    lastFrame=frame;
    if(!observed || overlap){
      clearing=false;
      if(!observed || !moving || !matched || held)return false;
      held=true;
      return true;
    }
    if(held){
      if(!clearing){clearing=true;clearSince=now;}
      if(now-clearSince>=35){held=false;clearing=false;}
    }
    return false;
  }
};

// Broad phase only. A single nearby walker still needs a verified link to
// the contacted surface before it can be treated as the gameplay target.
struct NpcCandidates {
  unsigned nearby=0,walked=0,token=0;
  bool consider(unsigned id,bool moved,const XMFLOAT3& p,const XMFLOAT3& hit){
    float x=p.x-hit.x,y=p.y-hit.y,z=hit.z-p.z;
    if(!id || !(z>=-.15f && z<=2.25f && x*x+y*y<.72f*.72f))return false;
    ++nearby;if(moved)++walked;
    token=nearby==1?id:0;
    return true;
  }
  // A short verified co-motion track is sufficient for observation.
  // Travel since census is unrelated to identity on the impact frame.
  bool matchesSurface(unsigned tracked) const {
    return tracked && nearby==1 && token==tracked;
  }
  unsigned soleWalker() const {return nearby==1 && walked==1?token:0;}
};

// Keep a provisional render association separate from a native collider ID.
// A stationary match needs consecutive, tightly aligned draws of a unique actor.
struct SurfaceMotion {
  unsigned actor=0,samples=0;
  unsigned long long frame=0;
  XMFLOAT3 first{},initialOffset{};
  bool reported=false,correlated=false;
  unsigned stillSamples=0;
  XMFLOAT3 stillPos{},stillOffset{};
  unsigned observe(unsigned id,unsigned long long tick,XMFLOAT3 p,XMFLOAT3 surface){
    XMFLOAT3 offset{surface.x-p.x,surface.y-p.y,surface.z-p.z};
    auto squared=[](XMFLOAT3 a,XMFLOAT3 b){
      float x=a.x-b.x,y=a.y-b.y,z=a.z-b.z;return x*x+y*y+z*z;
    };
    if(!id || !(squared(offset,{})<.30f*.30f)){*this={};return 0;}
    if(actor!=id || tick<frame || tick-frame>1 ||
       !(squared(offset,initialOffset)<.135f*.135f)){
      *this={id,1,tick,p,offset};return 0;
    }
    if(tick!=frame){
      ++samples;frame=tick;
      if(squared(offset,{})>=.18f*.18f)stillSamples=0;
      else if(!stillSamples || squared(p,stillPos)>.025f*.025f ||
              squared(offset,stillOffset)>.065f*.065f){
        stillSamples=1;stillPos=p;stillOffset=offset;
      }else if(stillSamples<8)++stillSamples;
    }
    float dx=p.x-first.x,dy=p.y-first.y;
    float sx=dx+offset.x-initialOffset.x,sy=dy+offset.y-initialOffset.y;
    // Keep the observed association when an actor stops or returns to
    // its starting point. All continuity and offset checks above still
    // apply on every draw. Never promote this to a native collider ID.
    float moved=dx*dx+dy*dy;
    if(moved>=.12f*.12f)correlated=samples>=4 && sx*dx+sy*dy>=.5f*moved;
    bool stable=stillSamples>=8 && squared(p,stillPos)<=.025f*.025f &&
                squared(offset,stillOffset)<=.065f*.065f && squared(offset,{})<.18f*.18f;
    return (correlated || stable)?id:0;
  }
};

// Each actor owns its own observation window. No gameplay dispatch.
struct ActorWindow {
  unsigned long long start=0,impact=0;
  XMFLOAT3 origin{};
  bool begin(unsigned long long tick,XMFLOAT3 p){
    if(!tick || start)return false;
    start=tick;origin=p;return true;
  }
  bool mark(unsigned long long tick,unsigned expected,unsigned observed,bool unique){
    if(!start || impact || tick<start || tick-start>=60 || !unique ||
       !expected || expected!=observed)return false;
    impact=tick;return true;
  }
  bool due(unsigned long long tick)const{
    return start && (impact ? tick>=impact+6 : tick>=start+60);
  }
};
