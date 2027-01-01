#include <DirectXMath.h>
#include <DirectXCollision.h>
#include <cassert>
#include <initializer_list>
#include <cmath>
#include <cstdio>
using namespace DirectX;
static float dot3(XMVECTOR a,XMVECTOR b){return XMVectorGetX(XMVector3Dot(a,b));}
#include "../src/impact.inc"
#include "../src/gameplay_sword_combat.h"
#include "../src/npc_candidates.inc"
#include "../src/grip_travel.inc"
#include "../src/pose_limits.h"
#include "../src/held_pose.h"
#include "../src/pickup_pose.inc"
// A deterministic gameplay adapter for the AC1 delivery rules only.
static void testSwordDelivery(){
  using namespace npcHit;
  struct Game {
    TargetState state{102,4,7,6,false};
    FightOutcome reply=FightOutcome::Settled;
    int nativeLoss=0,fights=0,extra=0,deaths=0;
    bool replace=false;
    TargetState observe(Key actor){assert(actor==102);return state;}
    int nativeUnits(TargetState,unsigned pips){return 3*pips;}
    FightOutcome reactToContact(TargetState,const SwordHit&){
      ++fights;
      if(replace)++state.human;
      state.health-=nativeLoss;state.reacting=true;
      return reply;
    }
    bool applyDamage(TargetState,const SwordHit&,int amount){
      assert(!extra);extra=amount;state.health-=amount;return true;
    }
    bool beginDeath(TargetState a,const SwordHit&){assert(a.health==0);++deaths;return true;}
  };
  SwordHit hit{102,90,1,20,0,0,0,2,1};
  Game g;g.nativeLoss=1;
  auto r=deliver(g,hit);
  assert(r.reduced() && r.after==3 && g.extra==2 && r.reacted && !g.deaths);
  g={};g.nativeLoss=3;r=deliver(g,hit);
  assert(r.after==3 && !g.extra && !g.deaths);
  g={};g.state.health=1;r=deliver(g,hit);
  assert(r.after==0 && g.extra==1 && g.deaths==1 && r.deathRequested);
  g={};g.reply=FightOutcome::Pending;r=deliver(g,hit);
  assert(!r.reduced() && !g.extra && !g.deaths);
  g={};g.reply=FightOutcome::Blocked;r=deliver(g,hit);
  assert(!r.reduced() && !g.extra && !g.deaths);
  g={};g.replace=true;r=deliver(g,hit);
  assert(!r.reduced() && !g.extra && !g.deaths);
  g={};g.state.protectedActor=true;r=deliver(g,hit);
  assert(!g.fights && !g.extra && !g.deaths);
  g={};g.state.dying=true;r=deliver(g,hit);
  assert(!g.fights && !g.deaths);
  puts("PASS: simulated AC1 delivery, partial/full loss, zero, pending, block, owner replacement, protected and dying");
}
int main(){
  assert(poseLimits::turnScale(true,true,1.f)>1.17f);
  assert(poseLimits::turnScale(true,true,.20f)==1.f);
  assert(poseLimits::turnScale(false,true,1.f)==1.f);
  assert(poseLimits::turnScale(true,false,1.f)==1.f);
  assert(crossedTerminalHealth(true,2,-1));
  assert(crossedTerminalHealth(true,4,0));
  assert(!crossedTerminalHealth(false,2,-9999));
  assert(!crossedTerminalHealth(true,6,2));
  assert(!crossedTerminalHealth(true,-1,-1));
  puts("PASS: terminal health, retained receiver, changed owner, no repeat");
  testSwordDelivery();
  {
    assert(npcHit::contactReady(true,true,102,102));
    assert(!npcHit::contactReady(true,true,102,103));
    assert(!npcHit::contactReady(true,true,0,0));
    assert(!npcHit::contactReady(true,false,102,102));
    assert(npcHit::contactReady(false,true,0,0));
    puts("PASS: same contact entry, mismatched actor, missing actor, held contact and provider-only path");
    static int pips[3]={0,1,5};
    static npcHit::Provider fake{sizeof(npcHit::Provider),
      [](npcHit::Key,npcHit::Key,unsigned,float,float,float)->npcHit::Key{return 2;},
      [](const npcHit::SwordHit* h)->int{
        if(h->actor>2 || !pips[h->actor])return 0;
        pips[h->actor]-=h->requestedPips;return 1;
      }};
    assert(npcHit::install(&fake));
    npcHit::Delivery d;
    Impact h;h.sample=1;h.observedFrame=6;h.observedMs=100;
    assert(!d.send(h,7,101,0,2));
    h.meshKey=1;h.motionToken=88;
    h.actorKey=npcHit::resolveTarget(h,6,0,0,0);
    assert(h.actorKey==2 && !npcHit::resolveTarget(h,6,NAN,0,0));
    Impact conflict=h,other=h;other.actorKey=1;
    conflict.merge(other,XMMatrixIdentity(),3);
    assert(conflict.ambiguous && !d.send(conflict,7,101,0,2));
    assert(!d.send(h,8,101,0,2) && !d.send(h,7,450,0,2));
    assert(d.send(h,7,101,0,2) && !d.send(h,7,102,0,2));
    assert(pips[1]==1 && pips[2]==4);
    h.observedFrame=8;h.actorKey=1;
    assert(d.send(h,9,150,0,2) && pips[1]==0 && pips[2]==4);
    npcHit::Receipt r{sizeof(npcHit::Receipt),2,6,1,0,5,pips[2],1,0};
    assert(!npcHit::ledger.receive(r));
    r.ownerAfter=2;r.hand=1;assert(!npcHit::ledger.receive(r));
    r.hand=0;assert(npcHit::ledger.receive(r) && r.lostHealth());
    assert(!npcHit::ledger.receive(r));
    r={sizeof(r),1,8,1,0,1,pips[1],0,0};
    assert(npcHit::ledger.receive(r) && r.lostHealth() && !r.deathAnimationCompleted);
    npcHit::ContactStamp stamp{};
    assert(!npcHit::ledger.receive(r));
    r.deathAnimationCompleted=1;r.actor=r.ownerAfter=2;
    assert(!npcHit::ledger.receive(r,&stamp) && !stamp.token);
    r.actor=r.ownerAfter=1;r.before=r.after=-1;
    assert(npcHit::ledger.receive(r,&stamp) && stamp.token==88 && stamp.observedMs==100);
    assert(!npcHit::ledger.receive(r,&stamp) && !stamp.token);
    puts("PASS: delayed death receipt, wrong recipient and duplicate rejection, contact timestamp");
    r.before=r.after=1;r.reacted=1;assert(!r.lostHealth());
    r.after=-1;assert(!r.lostHealth());
    puts("PASS: AC1-style receipt, changed owner, wrong hand, replay, recoil only and zero health without death proof");
    puts("PASS: mock NPC provider, targeted pip, stale, duplicate, ambiguous and bystander isolation");
  }
  assert(poseLimits::reactionStrength(0,2)==0 && poseLimits::reactionStrength(6,5)==1);
  assert(poseLimits::shoulderTurn(0,.3f)==0 && poseLimits::shoulderTurn(85,.3f)==.3f);
  assert(poseLimits::shoulderTurn(305,.3f)<0 && poseLimits::shoulderTurn(480,.3f)==0);
  for(unsigned t=0;t<=480;++t)assert(poseLimits::shoulderTurn(t,.3f)==-poseLimits::shoulderTurn(t,-.3f));
  assert(poseLimits::reactionEnvelope(0)==0 && poseLimits::reactionEnvelope(75)==1);
  assert(poseLimits::reactionEnvelope(180)>.5f && poseLimits::reactionEnvelope(480)==0);
  assert(poseLimits::reactionWeight(.7f)==0 && poseLimits::reactionWeight(1.4f)==1);
  assert(poseLimits::reactionRadians(60)>.31f && poseLimits::reactionRadians(105)<.315f);
  for(unsigned t=106;t<=480;t++)assert(poseLimits::reactionRadians(t)<=poseLimits::reactionRadians(t-1));
  assert(poseLimits::reactionRadians(500)==0);
  puts("PASS: 18 degree NPC recoil, grounded feet and full recovery");
  assert(poseLimits::gripWeight(.88f,false)==1 && poseLimits::gripWeight(1.01f,false)==1);
  assert(poseLimits::gripWeight(1.38f,false)==0 && poseLimits::gripWeight(1.14f,true)==1);
  assert(fabsf(poseLimits::gripWeight(1.12f,false)-.5f)<.0001f);
  puts("PASS: ledge grip keeps fingers, palm and cuff together and tapers to elbow");
  {
    static_assert(poseLimits::defaultEyeCm==162);
    assert(fabsf(poseLimits::crouchOffset(.20f,true,false)-.33f)<.0001f);
    assert(!poseLimits::crouchOffset(.60f,true,false) && !poseLimits::crouchOffset(0,true,true));
    assert(rightPullWeight(0,.12f,0,0)==0 && rightPullWeight(0,0,0,.12f)==1);
    assert(rightPullWeight(.2f,0,-.2f,0)==.5f && rightPullWeight(0,0,0,0)==.5f);
    assert(rightPullWeight(.01f,0,0,.11f)>.99f);
    puts("PASS: standing reference, physical crouch, climbing and loaded hand transfer");
  }
  {
    PullReference p;p.reset(.1f,1.8f,100);
    p.sample(.1f,1.6f,145);
    assert(p.up()>.14f && p.up()<.15f && fabsf(p.across())<.001f);
    p.reset(.1f,1.6f,160);assert(p.up()==0);
    p.sample(.34f,1.6f,225);assert(p.across()<-.14f);
    p.sample(.34f,.8f,500);assert(p.up()==0);
    SwingFeedback r,l;
    assert(!r.update(.2f,100) && r.update(1.5f,120) && !r.update(2.f,256));
    assert(l.update(2.f,256) && !r.update(0,257) && r.update(1.6f,280));
    auto neutral=XMQuaternionIdentity(),rot=neutral;
    for(int i=0;i<120;++i){
      auto noise=XMQuaternionRotationRollPitchYaw(0,(i%2?1.f:-1.f)*.003f,0);
      rot=heldPose::steady(rot,i%3?noise:XMVectorNegate(noise),1.f/90.f);
      assert(XMVector4Equal(rot,neutral));
    }
    for(float hz:{45.f,72.f,90.f,120.f}){
      auto rest=XMVectorZero();
      auto noise=XMVectorSet(.0042f,0,0,0);
      auto reach=XMVectorSet(.08f,0,0,0);
      assert(XMVector4Equal(heldPose::position(rest,noise,.006f,.025f,1.f/hz),rest));
      assert(XMVector4Equal(heldPose::position(rest,reach,.006f,.025f,1.f/hz),reach));
    }
    auto slow=heldPose::steady(rot,XMQuaternionRotationRollPitchYaw(0,.012f,0),1.f/90.f);
    assert(XMVectorGetY(slow)>0 && XMVectorGetY(slow)<.006f);
    auto swing=XMQuaternionRotationRollPitchYaw(.04f,-.1f,.2f);
    assert(XMVector4Equal(heldPose::steady(slow,swing,1.f/90.f),swing));
    puts("PASS: held rotation jitter, quaternion sign, slow adjustment and immediate swing");
    assert(poseLimits::stillGain(.0007f)==0 && poseLimits::stillGain(.005f)==1);
    puts("PASS: AC1 filtered travel, handover, side pull, lost tracking, independent swing feedback, stationary wrist");
  }
  {
    for(auto size:{2272u,3040u}){
      float ax=poseLimits::titleAnchor(1920,size,.497f);
      for(float centre:{.412f,.588f}){
        float span=std::min(.79f,std::min(centre/ax,(1.f-centre)/(1.f-ax)));
        float start=centre-span*ax;
        assert(start>=-.00001f && start+span<1.00001f && fabsf(start+span*ax-centre)<.00001f);
      }
    }
    assert(fabsf(poseLimits::titleAnchor(1080,1632,.456f)-.30176f)<.0001f);
    puts("PASS: title optical centre at simulator and SteamVR source sizes");
  }
  {
    for(float previous:{-3.13f,-1.f,0.f,1.f,3.13f})for(float current:{3.13f,-3.13f,.07f,-.5f}){
      const float prior=.35f,corrected=poseLimits::correctedYaw(prior,previous,current,true);
      assert(fabsf(remainderf((current-corrected)-(previous-prior),XM_2PI))<.00001f);
      assert(poseLimits::correctedYaw(prior,previous,current,false)==prior);
    }
    float span=std::min(poseLimits::hudSpan(-1.3f,.68f,1,-1),poseLimits::hudSpan(-.72f,1.2f,.92f,-.88f));
    assert(span>.6f && span<.68f);
    puts("PASS: early scene yaw, wraparound, manual turn and asymmetric stereo HUD bounds");
  }
  for(float side:{-1.f,1.f}){
    auto ground=XMMatrixRotationZ(.48f)*XMMatrixTranslation(3,2,.035f);
    auto palm=XMMatrixRotationRollPitchYaw(-1.4f,.3f,side*.7f)*XMMatrixTranslation(side*.21f,1.3f,-.4f);
    auto view=XMMatrixRotationY(.68f)*XMMatrixTranslation(.34f,-1.f,.7f);
    auto target=palm*XMMatrixInverse(nullptr,view);
    for(int i=0;i<=100;i++){
      auto p=pickupPose(ground,target,i*.01f);
      assert(fabsf(XMVectorGetX(XMMatrixDeterminant(p))-1.f)<.0001f);
      if(i>=75)assert(dot3(p.r[2],target.r[2])>.99999f);
    }
    for(float offset:{.04f,.11f}){
      auto held=gripMeshPose(palm,offset);
      auto caught=gripMeshPose(pickupPose(ground,target,1.f)*view,offset);
      for(int j=0;j<4;j++)assert(XMVector4NearEqual(held.r[j],caught.r[j],XMVectorReplicate(.00001f)));
      assert(XMVector3NearEqual(XMVector3TransformCoord(XMVectorSet(0,0,offset,1),caught),palm.r[3],XMVectorReplicate(.00001f)));
    }
  }
  puts("PASS: both palms, hover rotation, grip offsets and seamless handover");
  {
    for(float dt:{.011f,.016f,.033f,.05f}){
      float value=0;
      for(int i=0;i<20;i++)value=poseLimits::slide(value,true,dt);
      assert(value==1.f);
      for(int i=0;i<20;i++)value=poseLimits::slide(value,false,dt);
      assert(value==0.f);
    }
    poseLimits::SupportPlane support;
    support.observe(.33f,500);
    assert(fabsf(support.limit(510,.1f)-.218f)<.001f);
    support.observe(NAN,520);
    assert(support.limit(520,.1f)<.22f);
    assert(support.limit(601,.1f)==.39f);
    puts("PASS: full insert travel and retraction, fingertip allowance and stale grip rejection");
  }
  {
    auto v=[](float x,float y,float z){return XMVectorSet(x,y,z,1);};
    auto p=v(0,0,0),q=v(1,0,0),r=v(0,.06f,0),s=v(1,.06f,0);
    auto a=v(.4f,.02f,-.01f),b=v(.5f,.03f,.01f),c=v(.6f,.04f,-.01f);
    XMVECTOR point;
    assert(sweepCrossing(p,q,r,s,a,b,c,point));
    assert(fabsf(XMVectorGetZ(point))<1e-5f && XMVectorGetY(point)>.01f);
    assert(sweepCrossing(r,s,p,q,c,b,a,point));
    assert(!sweepCrossing(p,q,p,q,a,b,c,point));
    assert(!sweepCrossing(p,q,r,s,v(.4f,.02f,.001f),b,v(.6f,.04f,.001f),point));
    assert(!sweepCrossing(p,q,r,s,v(1.1f,.02f,-1),v(1.2f,.03f,1),v(1.3f,.04f,-1),point));
    puts("PASS: between-pose crossing, reverse travel, stationary, depth and endpoint misses");
  }
  ActorContact actorA,actorB;
  ActorContact crowd;
  assert(!crowd.step(1,100,true,true,true,false) && !crowd.held);
  assert(crowd.step(2,120,true,true,true,true));
  assert(!crowd.step(3,140,true,true,true,false) && crowd.held);
  assert(!crowd.step(4,160,true,true,true,true));
  puts("PASS: ambiguous approach preserves the first valid contact and cannot rearm a held contact");
  assert(actorA.step(1,100,true,true,true));
  assert(!actorA.step(1,100,true,true,true));
  assert(actorB.step(2,120,true,true,true));
  assert(!actorA.step(2,120,true,true,true));
  assert(!actorA.step(3,130,true,false,false));
  assert(!actorA.step(4,280,false,false,false));
  assert(!actorA.step(5,300,true,true,true));
  assert(!actorA.step(6,320,true,false,false));
  assert(!actorA.step(8,500,true,false,false) && actorA.held);
  assert(!actorA.step(9,534,true,false,false) && actorA.held);
  assert(!actorA.step(10,535,true,false,false) && !actorA.held);
  assert(!actorA.step(11,640,true,true,false));
  assert(actorA.step(12,660,true,true,true) && actorB.held);
  puts("PASS: per-actor contact, duplicate draws, missing geometry, continuous separation, re-entry");
  ActorWindow a1,a2;
  assert(a1.begin(100,{}) && a2.begin(100,{}));
  assert(!a1.begin(101,{}) && !a1.mark(102,82,83,true));
  assert(!a2.mark(102,83,83,false) && !a2.impact);
  assert(a1.mark(103,82,82,true) && !a1.mark(104,82,82,true));
  assert(a2.mark(105,83,83,true));
  assert(!a1.due(108) && a1.due(109) && !a2.due(109) && a2.due(111));
  a1={};assert(a1.begin(200,{}) && !a1.mark(260,82,82,true) && a1.due(260));
  puts("PASS: concurrent actors, mismatched IDs, overlap, duplicate, expiry and independent follow-up");
  SurfaceMotion track;
  for(unsigned i=0;i<4;i++){
    float x=i*.05f;
    for(int pass=0;pass<3;pass++)assert(track.observe(8,10+i,{x,1,0},{x+.03f,1,0})==(i==3?8u:0u));
  }
  assert(track.samples==4);
  NpcCandidates shortTrack;
  assert(shortTrack.consider(8,false,{.15f,1,0},{.18f,1,1}));
  assert(shortTrack.matchesSurface(8) && !shortTrack.matchesSurface(0) && !shortTrack.matchesSurface(9));
  assert(shortTrack.consider(9,true,{.19f,1,0},{.18f,1,1}));
  assert(!shortTrack.matchesSurface(8) && !shortTrack.matchesSurface(9));
  SurfaceMotion paused=track;
  assert(paused.observe(8,14,{.06f,1,0},{.09f,1,0})==8);
  assert(paused.observe(8,15,{0,1,0},{.03f,1,0})==8);
  assert(paused.observe(8,16,{0,1,0},{.03f,1,0})==8);
  assert(!paused.observe(8,17,{0,1,0},{.21f,1,0}));
  assert(!paused.observe(8,18,{0,1,0},{.21f,1,0}));
  assert(!paused.observe(8,21,{0,1,0},{.03f,1,0}));
  SurfaceMotion stillGuard;
  for(unsigned frame=1;frame<=9;++frame)
    for(int pass=0;pass<3;pass++)
      assert(stillGuard.observe(96,frame,{1,2,3},{1.04f,2,3})==(frame==9?96u:0u));
  assert(!stillGuard.observe(96,10,{1.04f,2,3},{1.04f,2,3}));
  assert(!stillGuard.observe(97,11,{1,2,3},{1.04f,2,3}));
  assert(!stillGuard.observe(97,13,{1,2,3},{1.04f,2,3}));
  for(unsigned frame=14;frame<35;frame++)
    assert(!stillGuard.observe(97,frame,{1,2,3},{1.22f,2,3}));
  SurfaceMotion stationary;
  for(unsigned i=0;i<=4;i++)
    assert(!stationary.observe(5,10+i,{i*.032f,1,0},{0,1,0}));
  assert(!track.observe(9,14,{.2f,1,0},{.23f,1,0}));
  assert(!track.observe(9,18,{.4f,1,0},{.43f,1,0}));
  assert(!track.observe(9,19,{.6f,1,0},{.43f,1,0}));
  assert(!track.observe(9,20,{.6f,1,0},{NAN,1,0}));
  puts("PASS: co-motion, duplicate render passes, owner change, missing frames, divergent motion");
  GripTravel travel;
  assert(!travel.continuous(0,1,0,50));
  assert(travel.continuous(.01f,.96f,0,65));
  assert(!travel.continuous(.01f,.55f,0,80));
  assert(travel.continuous(.01f,.53f,0,95));
  assert(!travel.continuous(.01f,.52f,0,290));
  puts("PASS: climbing reach, discontinuity, rebase and stale pose");

  using namespace ac1Contact;
  assert(swordDamage(0)==10 && swordDamage(.25f)==10 && swordDamage(NAN)==10);
  assert(swordDamage(1.625f)==16 && swordDamage(3)==22 && swordDamage(7)==22);
  assert(damageRemaining(32,25,10)==3 && damageRemaining(10,0,20)==0);
  assert(damageRemaining(32,34,10)==0 && damageRemaining(32,15,10)==0);
  Counter window{7,1200};
  assert(!window.take(8,1000) && window.take(7,1001) && !window.take(7,1002));
  window={7,1200};assert(!window.take(7,1200));
  puts("PASS: AC1 speed curve, remaining damage, same-target single-use counter expiry");
  XMFLOAT3 contact{39.384f,-67.183f,-8.687f},walker{39.54f,-67.09f,-9.99f};
  NpcCandidates candidates;
  assert(candidates.consider(162,true,walker,contact));
  assert(candidates.soleWalker()==162);
  assert(!candidates.consider(0,true,walker,contact));
  assert(!candidates.consider(3,true,{walker.x,walker.y,-6.f},contact));
  assert(!candidates.consider(4,true,{NAN,walker.y,walker.z},contact));
  assert(candidates.consider(5,false,{39.42f,-67.19f,-9.99f},contact));
  assert(!candidates.soleWalker() && !candidates.token);
  candidates={};
  assert(candidates.consider(5,false,walker,contact) && !candidates.soleWalker());
  assert(candidates.consider(162,true,walker,contact) && !candidates.soleWalker());
  candidates={};
  assert(candidates.consider(6,true,walker,contact));
  assert(candidates.consider(7,true,walker,contact) && !candidates.soleWalker());
  puts("PASS: observed walker coordinates, missing ID, floor separation, invalid pose, stationary overlap, two walkers");
  auto a=XMVectorZero(),b=XMVectorSet(1,0,0,0),c=XMVectorSet(0,1,0,0);
  auto check=[&](float x,float y,float u,float v){
    auto q=surfacePoint(XMVectorSet(x,y,.02f,0),a,b,c);
    assert(XMVector3NearEqual(q,XMVectorSet(u,v,0,0),XMVectorReplicate(.0001f)));
  };
  check(.2f,.3f,.2f,.3f);check(1,1,.5f,.5f);check(-1,-1,0,0);
  check(.5f,-1,.5f,0);check(-1,.5f,0,.5f);check(2,0,1,0);check(0,2,0,1);
  Impact late,early;
  late.offer(5,.01f,b,8);early.offer(2,.31f,b,4);early.offer(2,.2f,c,2);
  early.offer(1,NAN,c,9);early.motionToken=8;late.motionToken=9;
  for(int order=0;order<2;order++){
    Impact best;
    auto world=XMMatrixTranslation(10,20,30);
    if(order)best.merge(late,world,200);
    best.merge(early,world,300);best.merge(late,world,200);
    assert(best.motionToken==8 && best.vertices==300 && best.triangle==2 && best.sample==2);
    assert(best.point.x==10 && best.point.y==21 && best.point.z==30);
  }
  early.observedFrame=44;early.observedMs=1000;
  assert(early.current(45,1349) && !early.current(45,1350));
  assert(!early.current(44,1010) && !early.current(46,1010) && !early.current(45,999));
  for(unsigned token:{0u,8u,9u})for(int order=0;order<2;order++){
    Impact best,other=early;other.motionToken=token;
    best.merge(order?other:early,XMMatrixIdentity(),300);
    best.merge(order?early:other,XMMatrixIdentity(),300);
    best.merge(early,XMMatrixIdentity(),300);
    assert(best.current(45,1010)==(token==8));
    assert(best.ambiguous==(token!=8));
    Impact nearer=early;nearer.gap=.1f;
    best.merge(nearer,XMMatrixIdentity(),300);
    assert(best.current(45,1010) && best.motionToken==8);
  }
  puts("PASS: tied surfaces in both orders, unknown owner, duplicate draw, closer surface, stale frames");
  ContactGate left,right;
  assert(!left.update(false,true,10));
  assert(!left.update(true,false,20));
  assert(left.update(true,true,30) && right.update(true,true,30));
  assert(!left.update(true,false,300));
  assert(!left.update(true,true,310));
  assert(!left.update(false,true,350));
  assert(!left.update(true,true,360));
  assert(!left.update(false,true,470));
  assert(left.held);
  assert(!left.update(false,true,480));
  assert(left.update(true,true,490));
  puts("PASS: triangle projection, frame ordering, transform, independent hands, miss, hold, dropout, re-entry");
}
