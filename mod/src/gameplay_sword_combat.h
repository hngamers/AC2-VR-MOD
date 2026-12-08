#pragma once
#include "gameplay_melee_target.h"

// Adapted from AC1-V1.4/gameplay_sword_combat.h::deliver. This part
// belongs on the gameplay thread, after a provider dequeues one SwordHit.
// AC2 must supply the native operations. No AC1 binary layouts are used.
namespace npcHit {
enum class FightOutcome { Blocked, Pending, Settled };
struct Outcome {
  int before=-1,after=-1;
  bool reacted=false,deathRequested=false;
  bool reduced()const {return before>0 && after>=0 && after<before;}
};
template<class Game>
Outcome deliver(Game& game,const SwordHit& hit){
  Outcome result;
  if(!hit.actor || !hit.requestedPips || hit.hand>1 || !hit.frame)return result;
  const auto original=game.observe(hit.actor);
  if(!original.validFor(hit.actor) || original.health<=0 || original.dead || original.dying)return result;
  // Convert through the actor's real gauge. Never assume a fixed HP per pip.
  const int amount=game.nativeUnits(original,hit.requestedPips);
  if(amount<=0)return result;
  result.before=original.health;
  const auto reply=game.reactToContact(original,hit);
  if(reply!=FightOutcome::Settled)return result;
  auto current=game.observe(hit.actor);
  if(!original.sameOwner(current) || current.health>original.health)return result;
  result.reacted=current.reacting;
  const int remaining=amount-(original.health-current.health);
  if(remaining>0 && current.health>0 && !current.dead && !current.dying){
    // A refusal or pending response must never cause a second dispatch.
    if(!game.applyDamage(current,hit,remaining<current.health?remaining:current.health))return result;
    current=game.observe(hit.actor);
    if(!original.sameOwner(current) || current.health>original.health)return result;
    result.reacted|=current.reacting;
  }
  result.after=current.health;
  if(current.health==0 && !current.dead && !current.dying)
    result.deathRequested=game.beginDeath(current,hit);
  // Only an independent animation observation can confirm completion.
  return result;
}

struct Delivery {
  Key last[2]{};
  template<class Hit> bool send(const Hit& hit,Key frame,Key now,unsigned hand,float speed){
    auto p=provider.load();
    if(!p || !std::isfinite(hit.point.x) || !std::isfinite(hit.point.y) ||
       !std::isfinite(hit.point.z) || hand>1 || !hit.sample || !hit.actorKey || hit.ambiguous ||
       !hit.observedFrame || frame-1!=hit.observedFrame || frame<=last[hand] ||
       now<hit.observedMs || now-hit.observedMs>=350 ||
       !std::isfinite(speed) || speed<=0)return false;
    last[hand]=frame;
    SwordHit request{hit.actorKey,hit.observedFrame,hand,hit.triangle,
                     hit.point.x,hit.point.y,hit.point.z,speed,1};
    ledger.stage(request,{hit.motionToken,hit.observedMs});
    if(p->submit(&request))return true;
    ledger.consume(request.actor,request.frame,request.hand);
    return false;
  }
};
}

