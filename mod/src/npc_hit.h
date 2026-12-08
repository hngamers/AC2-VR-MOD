#pragma once
#include <cstdint>
#include <atomic>
#include <mutex>
#include <cmath>
// Provider lives for the process lifetime. Calls occur on the render thread.
// Resolve only a verified current draw owner. Return zero for missing,
// ambiguous, protected or vendor actors. IDs must include world/spawn generation.
// Submit must recheck ownership on the gameplay thread before processing
// one NPC-only sword hit. Never emulate player input. Zero means declined.
namespace npcHit {
using Key=std::uint64_t;
struct SwordHit {
  Key actor,frame;
  unsigned hand,triangle;
  float x,y,z,speed;
  unsigned requestedPips;
};
using Resolve=Key (__cdecl *)(Key frame,Key mesh,unsigned triangle,float x,float y,float z);
using Submit=int (__cdecl *)(const SwordHit*);
struct Provider {unsigned size; Resolve resolve; Submit submit;};
inline std::atomic<const Provider*> provider{nullptr};
inline bool install(const Provider* p){
  if(!p || p->size!=sizeof(Provider) || !p->resolve || !p->submit)return false;
  const Provider* empty=nullptr;
  return provider.compare_exchange_strong(empty,p);
}
// A provider copies the request before returning. After gameplay processing,
// report once with the independently revalidated, generation-qualified owner.
// Health uses the same native units before and after. -1 means unavailable.
// Reaction and completed death animation are independent observations.
struct Receipt {
  unsigned size;
  Key actor,frame,ownerAfter;
  unsigned hand;
  int before,after;
  unsigned reacted,deathAnimationCompleted;
  bool lostHealth() const {return before>0 && after>=0 && after<before;}
};
struct ContactStamp {unsigned token=0;Key observedMs=0;};
class Ledger {
  struct Slot {Key actor=0,frame=0;ContactStamp stamp{};bool awaitingDeath=false;int prior=-1;};
  Slot slots[2][32]{};
  std::mutex lock;
public:
  void stage(const SwordHit& h,ContactStamp stamp={}){
    if(h.hand>1 || !h.actor || !h.frame)return;
    std::lock_guard<std::mutex> guard(lock);
    slots[h.hand][h.frame%32]={h.actor,h.frame,stamp};
  }
  bool consume(Key actor,Key frame,unsigned hand){
    if(!actor || !frame || hand>1)return false;
    std::lock_guard<std::mutex> guard(lock);
    auto& slot=slots[hand][frame%32];
    if(slot.actor!=actor || slot.frame!=frame)return false;
    slot={};return true;
  }
  bool receive(const Receipt& r,ContactStamp* stamp=nullptr){
    if(stamp)*stamp={};
    if(r.size!=sizeof(Receipt) || r.actor!=r.ownerAfter ||
       r.before< -1 || r.after< -1 || r.reacted>1 || r.deathAnimationCompleted>1)return false;
    if(!r.actor || !r.frame || r.hand>1)return false;
    std::lock_guard<std::mutex> guard(lock);
    auto& slot=slots[r.hand][r.frame%32];
    if(slot.actor!=r.actor || slot.frame!=r.frame)return false;
    // A later animation completion may repeat the lethal receipt or omit HP.
    if(slot.awaitingDeath && (!r.deathAnimationCompleted || r.after>0 ||
       (r.before>0 && r.before!=slot.prior)))return false;
    if(r.deathAnimationCompleted && r.after>0)return false;
    if(stamp)*stamp=slot.stamp;
    if(!r.deathAnimationCompleted && r.lostHealth() && r.after==0){
      slot.awaitingDeath=true;slot.prior=r.before;
    }else slot={};
    return true;
  }
};
inline Ledger ledger;
}
