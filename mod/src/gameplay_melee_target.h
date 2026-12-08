#pragma once
#include "npc_hit.h"

// AC2 counterpart of AC1-V1.4/gameplay_melee_target.h. A snapshot must
// come from gameplay, never from the rendered mesh or an estimated pip count.
namespace npcHit {
// A motion token is supplementary evidence only. The game provider
// must independently identify the owner of the winning draw.
inline bool contactReady(bool tracking,bool pulse,unsigned observed,unsigned entered){
  return pulse && (!tracking || (observed && observed==entered));
}

struct TargetState {
  Key actor=0,behavior=0,human=0;
  int health=-1;
  bool protectedActor=true, dead=false, reacting=false, dying=false;
  bool validFor(Key expected)const {
    return actor && actor==expected && behavior && human && health>=0 && !protectedActor;
  }
  bool sameOwner(const TargetState& other)const {
    return other.validFor(actor) && other.behavior==behavior && other.human==human;
  }
};
template<class Hit>
inline Key resolveTarget(const Hit& hit,Key frame,float x,float y,float z){
  auto api=provider.load();
  if(!api || !hit.sample || hit.ambiguous || !frame || !hit.meshKey ||
     !std::isfinite(x) || !std::isfinite(y) || !std::isfinite(z))return 0;
  return api->resolve(frame,hit.meshKey,hit.triangle,x,y,z);
}
}
