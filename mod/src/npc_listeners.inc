// Steam AC2 build verified by the stereo trial launcher. AC2 stores interleaved, sorted event keys and listener records.
// A match is evidence about registration, never a request to invoke a callback.
namespace listeners {
static Id samples[1024],used=0;
static bool collecting=false;
static bool active(){
  static const bool requested=GetEnvironmentVariableW(L"AC2VR_NATIVE_SWORD",nullptr,0)>0;
  return requested;
}
static void beginSurvey(){
  used=0;collecting=world && (active() || (simulationSession && GetEnvironmentVariableW(L"AC2VR_SIM_LISTENERS",nullptr,0)));
}
static void candidate(Id address){
  Id type=field(address);
  if(used>=1024 || (type!=0x67f2e868 && type!=0x13f3be59) || field(address,4)<65536)return;
  if(type==0x67f2e868 && (field(address-8)>=type || field(address,8)<=type))return;
  samples[used++]=address;
}
struct Link {
  Id token=0,behavior=0,entry=0,list=0,items=0,index=0,object=0;
  bool ambiguous=false;
  Id payload[6]{};bool known=false;
  Id gauge=0,last=0;
  bool valid(const Actor& a)const{
    return token && !ambiguous && token==a.token && behavior==a.behavior && live(a) &&
      field(entry)==0x67f2e868 && field(entry,4)==list && field(list)==items &&
      ((field(list,4)>>16)&0x3fff)>index && field(items,index*4)==object+8 &&
      field(object)==0x01e3130c && field(object,4)==behavior &&
      field(object,8)==0x01e31300 && field(object,12)==object &&
      field(object,16)==0x0141a9e0 && field(object,20)==0x01e07228;
  }
};
// Steam AC2 registers FightDamageEvent separately from DamageEvent. Keep the
// listener record, never a copied event or a pointer from another session.
struct FightLink {
  Id entry=0, slot=0, object=0;
  bool conflict=false;
  bool valid(const Actor& a) const {
    if(!entry || conflict || field(entry)!=0x13f3be59 || !live(a))return false;
    Id list=field(entry,4),items=field(list),n=(field(list,4)>>16)&0x3fff;
    return items && n<=64 && slot<n && field(items,slot*4)==object+12 &&
      field(object)==0x01e312f0 && field(object,4)==a.behavior &&
      field(object,12)==0x01e312d8 && field(object,16)==object &&
      field(object,20)==0x01419770 && field(0x01e312f0)==0x0141a710 &&
      field(0x01e312d8,4)==0x01419970 && field(0x01e04580,20)==0x00f86210;
  }
};
static FightLink fight[512];
static void linkFight(Id entry,Id items,Id n){
  for(Id k=0;k<n;k++){
    Id r=field(items,4*k);
    if(field(r)!=0x01e312d8)continue;
    Id obj=field(r,4),behavior=field(obj,4);
    for(Id i=0;i<count;++i)if(actors[i].behavior==behavior){
      FightLink link{entry,k,obj};
      if(!link.valid(actors[i]))continue;
      if(fight[i].entry && fight[i].object!=obj)fight[i].conflict=true;
      else if(!fight[i].conflict)fight[i]=link;
    }
  }
}
// Third-person capture native10d: phase 0 enters human service 0x2b.
// Phase 1 alone bypasses it. Each phase owns its embedded response.
static unsigned resolveHit(const Actor& a,const FightLink& link,Id ref,bool preview){
  if(!link.valid(a) || field(ref)!=player || field(player,0xe0)!=ref)return 0;
  XMFLOAT3 p=position(a.entity),from=position(player);
  float dx=p.x-from.x,dy=p.y-from.y,len=sqrtf(dx*dx+dy*dy);
  if(!(len>.001f && len<4.f))return 0;
  unsigned accepted=0;
  using Lifecycle=void(__thiscall*)(void*);
  using Receive=void(__thiscall*)(void*,void*);
  alignas(16) Id ev[56]{};
  reinterpret_cast<Lifecycle>(0xf87900)(ev);
  if(ev[0]==0x1e04580 && ev[1]==0x223dcec && ev[17]==0x223dcec && link.valid(a)){
    // Borrow both attacker references only over this synchronous call.
    Id original=ev[1],source=ev[17];
    ev[1]=ev[17]=ref;ev[2]=17;ev[3]=0;ev[5]=0;
    XMFLOAT4 direction{dx/len,dy/len,0,0};memcpy(ev+8,&direction,sizeof direction);
    {
      ev[2]=1;ev[5]=1;
      XMFLOAT4 origin{from.x,from.y,from.z,0};memcpy(ev+12,&origin,sizeof origin);
      float step=1.f/30.f;memcpy(ev+18,&step,sizeof step);
      ev[16]=preview?0:1;ev[20]=1;ev[47]=preview?2:1;ev[48]=1;
    }
    reinterpret_cast<Receive>(0x1419970)(reinterpret_cast<void*>(link.object+12),ev);
    ev[1]=original;ev[17]=source;
    if(!preview && ev[5]==1 && field(ev[36])==a.entity)accepted=ev[32];
    note("NPC native %s token=%u frame=%llu result=%u victimRef=%d response=%u",preview?"reaction":"resolution",a.token,drawFrame,ev[5],field(ev[36])==a.entity,ev[32]);
  }
  reinterpret_cast<Lifecycle>(0xf86720)(ev);
  return accepted;
}
static Link mapped[512]{};
static void survey(){
  if(!collecting || !count)return;
  Id matched=0,ambiguous=0;
  for(Id j=0;j<count;++j){mapped[j]={};fight[j]={};}
  for(Id j=0;j<used;j++){
    Id p=samples[j],d=field(p,4),items=field(d),n=(field(d,4)>>16)&0x3fff;
    if(!items || !n || n>64)continue;
    if(field(p)==0x13f3be59){linkFight(p,items,n);continue;}
    for(Id ix=0;ix<n;ix++){
      Id r=field(items,4*ix);if(!r || field(r)!=0x01e31300)continue;
      Id o=field(r,4),b=field(o,4);
      for(Id k=0;k<count;k++){
        auto& a=actors[k];if(a.behavior!=b)continue;
        Link link{a.token,b,p,d,items,ix,o};if(!link.valid(a))continue;
        auto& prior=mapped[k];
        if(prior.token){if(prior.object!=o)prior.ambiguous=true;continue;}
        prior=link;
      }
    }
  }
  for(Id k=0;k<count;k++){matched+=mapped[k].valid(actors[k]);ambiguous+=mapped[k].ambiguous;}
  note("damage survey actors=%u registrations=%u uniqueOwners=%u ambiguous=%u",count,used,matched,ambiguous);
}
static Id gaugeOf(const Actor& a){
  if(!live(a) || ((field(a.ai,0x5c)>>16)&0x3fff)<3)return 0;
  Id data=field(a.ai,0x58),g=field(data,8);
  if(!g || field(a.ai,0x58)!=data || field(data,8)!=g || !field(g))return 0;
  return g;
}
static void sample(const Actor& a,bool contact=false){
  if(!collecting)return;
  auto& l=mapped[&a-actors];
  bool valid=l.valid(a);
  if(contact)note("damage recipient token=%u frame=%llu sameBehavior=%d ambiguous=%d first=%d",a.token,drawFrame,valid,l.ambiguous,firstPerson);
  if(!valid)return;
  Id g=gaugeOf(a);if(!g)return;
  Id hp=field(g,8),ref=field(player,0xe0);
  if(contact || l.gauge!=g || l.last!=hp){
    note("gauge token=%u frame=%llu first=%d class=%08x behavior=%08x prior=%d current=%d limit=%d flags=%x ezioRef=%d referenceFlags=%08x xyz=%.1f,%.1f,%.1f",
      a.token,drawFrame,firstPerson,field(g),field(a.behavior),l.gauge==g?int(l.last):-9999,int(hp),int(field(g,12)),field(g,32),field(ref)==player,field(ref,8),a.pos.x,a.pos.y,a.pos.z);
    l.gauge=g;l.last=hp;
  }
  Id v[6];for(Id k=0;k<6;k++)v[k]=field(l.object,24+4*k);
  if(!l.valid(a))return;
  for(Id k=0;k<6;k++)if(v[k]!=field(l.object,24+4*k))return;
  if(contact || (l.known && memcmp(v,l.payload,sizeof(v)))){
    LARGE_INTEGER ts{};QueryPerformanceCounter(&ts);
    note("damage record token=%u frame=%llu first=%d contact=%d changed=%d qpc=%lld data=%08x,%08x,%08x,%08x,%08x,%08x",
      a.token,drawFrame,firstPerson,contact,l.known && memcmp(v,l.payload,sizeof(v))!=0,ts.QuadPart,v[0],v[1],v[2],v[3],v[4],v[5]);
  }
  memcpy(l.payload,v,sizeof(v));l.known=true;
}
// Observed native Tuscany sword event. The game copies the borrowed attacker
// reference synchronously. Never synthesize a reference or change a gauge.
struct DamageEvent {
  Id type,attacker,source;
  int amount;
  unsigned char flags[4];
  Id reason,extra;
};
static_assert(sizeof(DamageEvent)==28);
#include "incoming_guard.inc"
static bool strike(Id token,bool& lethal,bool& damaged,bool& gameOwned){
    gameOwned=false;
  damaged=false;
  lethal=false;
  if(!token || !firstPerson || !collecting || !active())return false;
  for(Id j=0;j<count;j++){
    auto& a=actors[j];auto& l=mapped[j];
    if(a.token!=token)continue;
    auto reject=[&](const char* why){
      note("VR sword skipped token=%u frame=%llu reason=%s walked=%d",token,drawFrame,why,a.walked);
      return false;
    };
    if(!l.valid(a))return reject(l.ambiguous?"ambiguous":"expired-receiver");
    Id g=gaugeOf(a),ref=field(player,0xe0);
    if(!g || field(g)!=0x01dd18e4 || field(ref)!=player || !(field(ref,8)&0x80000000u) ||
       field(player,0x6c)!=world || field(a.behavior)!=0x01e21ff0)return reject("owner-or-gauge");
    int before=int(field(g,8));
    // Movement history is diagnostic only. A stationary NPC can own a hit.
    if(before<=0)return reject("inactive");
    // Slot 1 is transient AI state. Only the validated DamageEvent receiver owns delivery.
    const Id services=field(a.ai,0x30),n=(field(a.ai,0x34)>>16)&0x3fff;
    const Id state=services && n>=2 && n<=128?field(services,4):0;
    const bool legacy=state && field(state)==0x01e11728 && field(state,0x20)==a.ai;
    if(!incoming::knownReceiver(field(field(l.object),8)) ||
       field(field(l.object,8),4)!=0x0141ac40 || field(0x01e07228,20)!=0x00fbb3b0)return reject("build-mismatch");
    DamageEvent event{0x01e07228,ref,17,4,{0,0,0,0},1,0};
    using Receive=void(__thiscall*)(void*,const DamageEvent*);
    auto receive=reinterpret_cast<Receive>(field(field(l.object,8),4));
    if(!l.valid(a) || gaugeOf(a)!=g || field(g,8)!=Id(before) || field(player,0xe0)!=ref)return reject("changed-owner");
    a.combatObserved=true;
    note("VR direct begin token=%u frame=%llu before=%d first=%d legacySlot=%d walked=%d",token,drawFrame,before,firstPerson,legacy,a.walked);
    resolveHit(a,fight[j],ref,true);
    if(!live(a) || gaugeOf(a)!=g)return false;
    unsigned response=0;
    if(field(g,8)==Id(before) && l.valid(a) && field(player,0xe0)==ref)
      response=resolveHit(a,fight[j],ref,false);
    if(!live(a) || gaugeOf(a)!=g)return false;
    // AC2 consumes these responses on the next update. Do not add another
    // DamageEvent or draw a second pose over the game's own animation.
    if(response==2 || response==3 || response==10){
      gameOwned=true;note("NPC game owned token=%u before=%d response=%u",token,before,response);
      return true;
    }
    if(field(g,8)==Id(before) && l.valid(a) && field(player,0xe0)==ref)
      receive(reinterpret_cast<void*>(l.object+8),&event);
    bool same=live(a) && gaugeOf(a)==g;
    int after=same?int(field(g,8)):-9999;
    lethal=crossedTerminalHealth(same,before,after);
    if(lethal)note("VR terminal transition token=%u frame=%llu",token,drawFrame);
    note("VR direct return token=%u frame=%llu same=%d before=%d after=%d receiverCurrent=%d",token,drawFrame,same,before,after,l.valid(a));
    damaged=same && after<before;
    return same && after<=before;
  }
  return false;
}
}

