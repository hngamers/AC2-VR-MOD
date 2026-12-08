// Native sword trial and XR Sim observation. Steam AC2 layouts and read-only discovery adapted
// from Fabian Thomys' DiscordPresenceAC2 (see DiscordPresenceAC2-LICENSE.txt).
// AC1's character publication rule: check reciprocal ownership in the
// current world again at contact. A position match alone is never authority.
#include "npc_candidates.inc"
namespace movingNpc {
using Id=uint32_t;
constexpr Id entityType=0x01CB3720, humanType=0x01DE6B70, aiType=0x01E0A738;
// The Steam executable is large-address-aware. Respect the process limit
// reported by Windows, including the complete field in each bounds check.
static Id addressLimit(){
  static const Id limit=[](){SYSTEM_INFO info{};GetSystemInfo(&info);
    return Id(reinterpret_cast<uintptr_t>(info.lpMaximumApplicationAddress));}();
  return limit;
}
static Id field(Id p,Id offset=0){
  if(p<65536 || uint64_t(p)+offset+3>addressLimit())return 0;
  __try {return *reinterpret_cast<volatile const Id*>(p+offset);}
  __except(EXCEPTION_EXECUTE_HANDLER){return 0;}
}
static float coord(Id e,int n){
  Id raw=field(e,0x40+n*4);float x;memcpy(&x,&raw,4);return x;
}
static XMFLOAT3 position(Id e){return {coord(e,0),coord(e,1),coord(e,2)};}
static float distance(XMFLOAT3 a,XMFLOAT3 b){return rig::length(XMLoadFloat3(&a)-XMLoadFloat3(&b));}
struct Actor {
  Id entity,behavior,ai,human,slot;
  XMFLOAT3 start,pos;
  bool walked;
  Id token,actorType,aiClass;
  bool combatObserved=false;
  ActorWindow watch{};
  ActorContact contact[2]{};
  unsigned long long seen[2]{},overlap[2]{};
};
static Actor actors[512],previous[512];
static Id priorCount;
static Id serial;
static Id count,world,player,found,people,links,walkers;
static ULONGLONG nextScan,nextSample;
static bool live(const Actor &a){
  return a.entity!=player && field(a.entity)==entityType && field(a.entity,0x6c)==world &&
    field(a.slot)==a.behavior && field(a.behavior,8)==a.entity &&
    field(a.behavior,0x10)==a.ai && field(a.behavior,0x18)==a.human &&
    field(a.ai,0x64)==a.behavior && field(a.ai,0x68)==a.entity &&
    field(a.ai,0x74)==a.human && field(a.human)==a.actorType && field(a.ai)==a.aiClass && a.actorType && a.aiClass;
}
static void observe(Id e){
  if(e==player || field(e,0x6c)!=world || count>=512)return;
  auto pos=position(e);
  if(!(distance(pos,anchor)<35.f))return;
  found++;
  Id data=field(e,0x74),n=(field(e,0x78)>>16)&0x3fff;
  if(!data || n>128)return;
  for(Id j=0;j<n;j++){
    Id b=field(data,j*4);
    if(!b || field(b,8)!=e)continue;
    Id ai=field(b,0x10),human=field(b,0x18);
    // A shared AI may serve different character classes. Preserve the
    // concrete class for revalidation, and require all reciprocal links.
    if(!human || !ai || !field(human) || field(ai,0x68)!=e || field(ai,0x64)!=b ||
       field(ai,0x74)!=human || !field(ai))continue;
    // Observation only. Distinct subclasses can share the actor graph.
    // Keep both concrete classes as part of the identity across frames.
    people++;
    Actor a{e,b,ai,human,data+4*j,pos,pos,false,0,field(human),field(ai)};
    if(!live(a))continue;
    a.token=0;
    for(Id i=0;i<priorCount;i++){
      auto &old=previous[i];
      if(old.entity==e && old.ai==ai && old.behavior==b && old.human==human && old.actorType==a.actorType && old.aiClass==a.aiClass && distance(old.pos,pos)<2.f){
        a.token=old.token;a.combatObserved=old.combatObserved;a.watch=old.watch;a.walked=old.walked;a.start=old.start;
        std::copy_n(old.contact,2,a.contact);
        std::copy_n(old.seen,2,a.seen);
        std::copy_n(old.overlap,2,a.overlap);
        break;
      }
    }
    if(!a.token)a.token=++serial;
    links++;
    actors[count++]=a;
    return;
  }
}
#include "npc_listeners.inc"
// Keep the last complete roster usable during a refresh. Stage addresses only,
// then verify ownership again at publication and again on each hit.
static uintptr_t scanAt=0;
static Id pendingEntities[16384],pendingCount=0;
static void collectRegion(uintptr_t start,size_t bytes){
  __try{
    auto words=reinterpret_cast<const volatile Id*>(start);
    for(size_t j=0;j<bytes/4;j++){
      Id v=words[j],addr=Id(start+j*4);
      if(v==entityType && pendingCount<16384 && field(addr,0x6c)==world &&
         distance(position(addr),anchor)<45.f)pendingEntities[pendingCount++]=addr;
      else if(listeners::collecting && (v==0x67f2e868 || v==0x13f3be59))listeners::candidate(addr);
    }
  }__except(EXCEPTION_EXECUTE_HANDLER){}
}
static void refresh(ULONGLONG now){
  if(!scanAt){listeners::beginSurvey();pendingCount=0;scanAt=65536;}
  MEMORY_BASIC_INFORMATION m{};
  size_t budget=count?8u*1024*1024:0xFFFFFFFFu;
  unsigned queries=count?256:0xffffffffu;
  while(scanAt<=addressLimit()){
    if(!budget || !queries--)return;
    if(!VirtualQuery((void*)scanAt,&m,sizeof(m)))break;
    uintptr_t end=(uintptr_t)m.BaseAddress+m.RegionSize;
    if(end<=scanAt)break;
    if(m.State==MEM_COMMIT && m.Type==MEM_PRIVATE && m.Protect==PAGE_READWRITE){
      size_t bytes=std::min<size_t>(budget,end-scanAt);
      collectRegion(scanAt,bytes);budget-=bytes;scanAt+=bytes;
    }else scanAt=end;
  }
  scanAt=0;nextScan=now+2500;
  priorCount=count;std::copy_n(actors,count,previous);
  found=people=links=count=walkers=0;
  for(Id i=0;i<pendingCount;i++)if(field(pendingEntities[i])==entityType)observe(pendingEntities[i]);
  listeners::survey();
  Id variants=0;
  for(Id j=0;j<count;j++)variants+=actors[j].actorType!=humanType;
  note("NPC census nearby=%u human=%u reciprocal=%u variant=%u",found,people,links,variants);
}
static bool enabled(){
  static const bool requested=GetEnvironmentVariableW(L"AC2VR_SIM_NPC_OBSERVE",nullptr,0)>0;
  return listeners::active() || (simulationSession && requested);
}
static Id singleToken=0;
// XR Sim comparison across a perspective change. Never transfer a token
// to the nearest actor when the original subject disappears.
// Never translate an unreadable field or a changed owner into an empty slot.
static bool readLink(Id base,Id offset,Id& value){
  if(base<65536 || uint64_t(base)+offset+3>addressLimit())return false;
  __try {value=*reinterpret_cast<volatile const Id*>(base+offset);return true;}
  __except(EXCEPTION_EXECUTE_HANDLER){return false;}
}
struct ServiceLink {
  Id instance=0,type=0,owner=0;
  bool known=false;
  const char* state(Id ai)const{
    if(!known)return "unknown";
    if(!instance)return "empty";
    return owner==ai?"linked":owner?"other-owner":"detached";
  }
};
static ServiceLink readService(Id data,Id j){
  ServiceLink s;Id verify=0;
  if(!readLink(data,j*4,s.instance))return {};
  if(s.instance && (!readLink(s.instance,0,s.type) || !readLink(s.instance,0x20,s.owner)))return {};
  if(!readLink(data,j*4,verify) || verify!=s.instance)return {};
  s.known=true;return s;
}
struct Comparison {
  Id target=0;
  struct Subject {
    Id token=0,serviceCount=0;
    long long lastSlotEnd=0;
    ServiceLink linked[128]{};
    XMFLOAT3 position{};
  } subjects[8]{};
  ULONGLONG until=0;
  bool first=false;
} comparison;
static void observeResponse(ULONGLONG now,bool baseline=false){
  auto& c=comparison;
  if(!c.target)return;
  if(now>c.until){c={};return;}
  bool changedView=c.first!=firstPerson;c.first=firstPerson;
  for(auto& row:c.subjects){
    if(!row.token)continue;
    Actor* a=nullptr;
    for(Id j=0;j<count;++j)if(actors[j].token==row.token && live(actors[j])){a=&actors[j];break;}
    if(!a){
      note("response lost token=%u touched=%d",row.token,row.token==c.target);
      row={};continue;
    }
    const auto data=field(a->ai,0x30),n=(field(a->ai,0x34)>>16)&0x3fff;
    if(!data || !n || n>128)continue;
    LARGE_INTEGER sampleStart{},sampleEnd{};
    ServiceLink current[128]{};
    for(Id j=0;j<n;++j){
      if(j==1)QueryPerformanceCounter(&sampleStart);
      current[j]=readService(data,j);
      if(j==1)QueryPerformanceCounter(&sampleEnd);
    }
    if(!live(*a) || field(a->ai,0x30)!=data || ((field(a->ai,0x34)>>16)&0x3fff)!=n)continue;
    if(changedView || distance(row.position,a->pos)>.25f){
      note("response actor=%u touched=%d first=%d frame=%llu pos=%.2f,%.2f,%.2f",row.token,row.token==c.target,c.first,drawFrame,a->pos.x,a->pos.y,a->pos.z);
      row.position=a->pos;
    }
    if(row.serviceCount && n!=row.serviceCount)
      note("response resize actor=%u prior=%u count=%u",row.token,row.serviceCount,n);
    for(Id j=0;j<n;++j){
      const auto& old=row.linked[j];const auto& next=current[j];
      if(!next.known)continue;
      bool different=old.instance!=next.instance || old.owner!=next.owner || old.type!=next.type;
      if(j==1 && old.known && different){
        unsigned movedTo=0;
        for(Id k=0;k<n;k++)if(k!=1 && old.instance && current[k].known && current[k].instance==old.instance)
          movedTo=k+1;
        note("slot-one actor=%u touched=%d first=%d frame=%llu previous=%s current=%s relocated=%d slot3=%s slot4=%s sampleStartQpc=%lld sampleEndQpc=%lld previousSampleEndQpc=%lld",
             row.token,row.token==c.target,firstPerson,drawFrame,old.state(a->ai),next.state(a->ai),
             int(movedTo)-1,current[3].state(a->ai),current[4].state(a->ai),sampleStart.QuadPart,sampleEnd.QuadPart,row.lastSlotEnd);
      }
      if((baseline && (j==1 || j==3 || j==4)) || (old.known && different)){
        note("service actor=%u touched=%d first=%d frame=%llu slot=%u before=%s after=%s sameInstance=%d oldType=%08x newType=%08x",
             row.token,row.token==c.target,c.first,drawFrame,j,old.state(a->ai),next.state(a->ai),
             old.instance!=0 && old.instance==next.instance,old.type,next.type);
      }
      row.linked[j]=next;
    }
    for(Id j=n;j<row.serviceCount;++j)row.linked[j]={};
    if(n<=1)row.lastSlotEnd=0;
    else if(current[1].known)row.lastSlotEnd=sampleEnd.QuadPart;
    row.serviceCount=n;
  }
}
static void compareContact(const Actor& subject){
  auto now=GetTickCount64();
  if(comparison.target==subject.token && now<=comparison.until){
    comparison.until=now+90000;
    observeResponse(now);
    return;
  }
  comparison={};
  comparison.target=subject.token;comparison.until=now+90000;
  comparison.first=!firstPerson;
  comparison.subjects[0].token=subject.token;
  unsigned used=1;
  for(Id j=0;j<count && used<8;++j){
    auto& a=actors[j];
    if(a.token!=subject.token && live(a) && distance(a.pos,subject.pos)<3.5f)
      comparison.subjects[used++].token=a.token;
  }
  observeResponse(now,true);
}
static void followPinned(Actor& a);
static void update(Id ezio){
  if(!enabled())return;
  Id current=ezio?field(ezio,0x6c):0;
  if(player!=ezio || current!=world){
    comparison={};singleToken=0;count=0;scanAt=0;player=ezio;world=current;nextScan=GetTickCount64()+1800;
    if(player)note("NPC domain playerMatch=%d worldPresent=%d",field(player)==entityType,world!=0);
  }
  auto now=GetTickCount64();
  if(!world || field(player)!=entityType)return;
  if(simulationSession && listeners::collecting)for(Id k=0;k<count;k++)listeners::sample(actors[k]);
  // Keep the general census slow. During the controlled trial sample the
  // small comparison group once per frame to retain brief transitions.
  if(now>=nextScan)refresh(now);
  if(now<nextSample){if(comparison.target)observeResponse(now);return;}
  nextSample=now+80;

  for(Id j=0;j<count;j++){
    auto &a=actors[j];
    if(!a.entity)continue;
    if(!live(a)){a.entity=0;continue;}
    auto p=position(a.entity);
    if(!(distance(p,a.pos)<3.f)){a.entity=0;continue;}
    a.pos=p;
    followPinned(a);
    float dx=p.x-a.start.x,dy=p.y-a.start.y;
    if(!a.walked && dx*dx+dy*dy>.36f){
      a.walked=true;walkers++;
      if(walkers<=12)note("NPC moving id=%u start=%.2f,%.2f now=%.2f,%.2f aiMatch=%d services=%u",a.token,a.start.x,a.start.y,p.x,p.y,field(a.ai)==aiType,(field(a.ai,0x34)>>16)&0x3fff);
    }
  }
  observeResponse(now);
}
// Mirror AC1's association order: tag the candidate before selecting
// a winning triangle, then recheck the live owner after the frame.
// AC2VR_SIM_ONE_ACTOR retains the original single-subject control.
// The normal diagnostic observes all eligible actors in the current world.
static bool singleMode(){
  static const bool requested=GetEnvironmentVariableW(L"AC2VR_SIM_ONE_ACTOR",nullptr,0)>0;
  return requested;
}
static void followPinned(Actor& a){
  if(!a.watch.due(drawFrame) || !live(a))return;
  note("actor phase=repeat token=%u frame=%llu sameOwner=1 afterImpact=%d travel=%.3f",
     a.token,drawFrame,a.watch.impact!=0,distance(a.watch.origin,a.pos));
  a.watch={};
}
static void preflight(Actor& a,const XMFLOAT3& pos,XMVECTOR viewPoint,unsigned samples){
  if(a.watch.start || samples<5 || (singleMode() && (singleToken || swordHand!=1)))return;
  float depth=-XMVectorGetZ(viewPoint),right=XMVectorGetX(viewPoint);
  if(!(depth>.30f && depth<1.25f && fabsf(right)<.36f) || !live(a))return;
  if(!a.watch.begin(drawFrame,pos))return;
  if(singleMode())singleToken=a.token;
  note("actor phase=start token=%u frame=%llu samples=%u pos=%.3f,%.3f,%.3f depth=%.2f right=%.2f",
     a.token,drawFrame,samples,pos.x,pos.y,pos.z,depth,right);
}
static Id associate(const rig::BindMesh& mesh,const rig::Palette& palette,const XMMATRIX& worldMatrix,const XMMATRIX& view){
  if(!enabled() || !count)return 0;
  // Track torso joints independently. A turning shoulder can lose alignment
  // while the pelvis and lower spine stay attached to the same live actor.
  int indices[3]={-1,-1,-1};float scores[3]={.54f,.54f,.54f};
  for(unsigned k=0;k<rig::bones;k++){
    const auto &b=mesh.centre[k];
    if(!b.w || b.z<.60f || b.z>1.82f)continue;
    float score=fabsf(b.z-1.02f)*.5f+fabsf(b.x)+fabsf(b.y);
    for(int slot=0;slot<3;++slot)if(score<scores[slot]){
      for(int n=2;n>slot;--n){indices[n]=indices[n-1];scores[n]=scores[n-1];}
      indices[slot]=int(k);scores[slot]=score;break;
    }
  }
  Id confirmed=0;
  for(int best:indices){
  if(best<0)break;
  const auto *r=palette.row+best*3;
  auto bone=XMMatrixTranspose(XMMATRIX(XMLoadFloat4(r),XMLoadFloat4(r+1),XMLoadFloat4(r+2),XMVectorSet(0,0,0,1)));
  float height=mesh.centre[best].z;
  XMFLOAT3 center;
  XMStoreFloat3(&center,XMVector3TransformCoord(rig::vec(0,0,height),bone*worldMatrix));
  center.z-=height;
  Actor *unique=nullptr; XMFLOAT3 pos{};
  for(Id i=0;i<count;i++){
    auto &a=actors[i];
    if(!a.entity || !(distance(a.pos,center)<1.3f) || !live(a))continue;
    auto p=position(a.entity);
    if(!(distance(p,center)<.36f))continue;
    if(unique)return 0;
    unique=&a;pos=p;
  }
  if(!unique)continue;
  using Key=std::tuple<Id,uint64_t,uint64_t,int>;
  static std::map<Key,SurfaceMotion> tracks;
  if(tracks.size()>=4096)tracks.clear();
  auto &track=tracks[{unique->token,mesh.signature[0],mesh.signature[1],best}];
  Id token=track.observe(unique->token,drawFrame,pos,center);
  if(token){
    if(track.correlated)unique->walked=true;
    if(simulationSession)preflight(*unique,pos,XMVector3TransformCoord(rig::vec(0,0,height),bone*view),track.samples);
    if(!track.reported){note("NPC surface %s token=%u samples=%u variant=%d",track.correlated?"co-motion":"stationary",token,track.samples,unique->actorType!=humanType);track.reported=true;}
  }
  if(token && confirmed && token!=confirmed)return 0;
  if(token)confirmed=token;
  }
  return confirmed;
}
// Shared skin batches can have different mesh IDs but the same animated
// joint. Compare complete world-space joint transforms within one frame.
struct SkinLink {
  using Joint=std::array<uint32_t,12>;
  std::map<Joint,Id> owners;
  std::vector<Joint> pending[2];
  ULONGLONG frame=0;
  void observe(Id token,const rig::BindMesh& mesh,const rig::Palette& pose,
               const XMMATRIX& worldMatrix,int side=-1){
    if(frame!=drawFrame){owners.clear();pending[0].clear();pending[1].clear();frame=drawFrame;}
    if(side>=0)pending[side].clear();
    for(unsigned k=0;k<rig::bones;k++){
      if(!mesh.centre[k].w)continue;
      const auto* r=pose.row+k*3;
      auto joint=XMMatrixTranspose(XMMATRIX(XMLoadFloat4(r),XMLoadFloat4(r+1),XMLoadFloat4(r+2),XMVectorSet(0,0,0,1)))*worldMatrix;
      if(!(rig::length(joint.r[3]-XMLoadFloat3(&anchor))<3.f))continue;
      XMFLOAT3 rows[4];
      for(int n=0;n<4;n++)XMStoreFloat3(rows+n,joint.r[n]);
      Joint key{};memcpy(key.data(),rows,sizeof(rows));
      if(side>=0)pending[side].push_back(key);
      else{
        auto result=owners.emplace(key,token);
        if(result.first->second!=token)result.first->second=0;
      }
    }
  }
  void resolve(rig::Impact& hit,int side){
    if(!hit.sample || hit.ambiguous || hit.motionToken || frame!=hit.observedFrame || frame+1!=drawFrame)return;
    Id match=0;
    for(auto& key:pending[side]){
      auto it=owners.find(key);if(it==owners.end())continue;
      if(!it->second || (match && match!=it->second))return;
      match=it->second;
    }
    if(!match)return;
    for(Id i=0;i<count;i++)if(actors[i].token==match && live(actors[i])){
      hit.motionToken=match;hit.sharedJoint=true;
      actors[i].seen[side]=actors[i].overlap[side]=frame;
      if(simulationSession)note("VR shared joint token=%u frame=%llu",match,frame);
      return;
    }
  }
};
static SkinLink skin;
static const Actor* surface(Id token,const rig::SurfaceHit& hit){
  if(!token)return nullptr;
  for(Id j=0;j<count;j++)if(actors[j].token==token){
    auto& a=actors[j];
    for(int i=0;i<2;i++)if(hit.sampled[i]){
      a.seen[i]=drawFrame;
      if(hit.strike[i].sample)a.overlap[i]=drawFrame;
    }
    return &a;
  }
  return nullptr;
}
static bool entered(const rig::Impact& hit,int side,bool moving,ULONGLONG now,Id matched){
  bool entry=false;
  for(Id j=0;j<count;j++){
    auto& a=actors[j];
    if(!a.entity)continue;
    bool selected=hit.current(drawFrame,now) && hit.motionToken==a.token;
    bool observed=a.seen[side]==drawFrame-1;
    bool overlap=a.overlap[side]==drawFrame-1;
    if(a.contact[side].step(drawFrame,now,observed,overlap,selected && moving,
                            matched && matched==a.token && live(a)))entry=true;
  }
  return entry;
}
static Id check(const rig::Impact& impact,int side){
  const auto &hit=impact.point;
  auto d=impact.drawOrigin,r=impact.paletteOrigin;
  note("impact origins draw=%.4f,%.4f,%.4f palette=%.4f,%.4f,%.4f",d.x,d.y,d.z,r.x,r.y,r.z);
  
  NpcCandidates candidates;
  Id valid=0,which=0,linked=count;
  float closest=1000.f;
  XMFLOAT3 nearest{};
  bool retried=false;
  for(Id j=0;j<count;j++){
    const auto &a=actors[j];
    if(!a.entity || !live(a))continue;
    auto p=position(a.entity);
    float x=p.x-hit.x,y=p.y-hit.y;
    valid++;
    if(x*x+y*y<closest){closest=x*x+y*y;nearest=p;}
    if(candidates.consider(a.token,a.walked,p,hit)){
      which=j;
      if(impact.motionToken==a.token)linked=j;
      note("impact actor=%u drawError=%.5f paletteError=%.5f",a.token,distance(d,p),distance(r,p));
    }
  }
  // A later census cannot identify the owner on a past crossing.
  // Never stall a hit frame for a synchronous rescan.
  if(!candidates.nearby)note("NPC miss valid=%u nearestXY=%.2f z=%.2f",valid,sqrtf(closest),nearest.z);
  if(candidates.nearby==1){
    auto &a=actors[which];auto p=position(a.entity);
    if(!impact.motionToken)note("NPC missing surface track token=%u walked=%d ambiguous=%d",a.token,a.walked,impact.ambiguous);
    note("NPC candidate token=%u human=%08x ai=%08x xyz=%.2f,%.2f,%.2f",a.token,a.actorType,a.aiClass,p.x,p.y,p.z);
  }
  bool fresh=impact.current(drawFrame,GetTickCount64());
  // A second person inside the broad radius is not a second joint owner.
  // Keep rejecting ties on the crossed surface and conflicting skeletons.
  bool revalidated=fresh && !impact.ambiguous && linked<count &&
    (candidates.matchesSurface(impact.motionToken) || impact.sharedJoint ||
     actors[linked].overlap[side]==impact.observedFrame) &&
    actors[linked].token==impact.motionToken && live(actors[linked]);
  note("NPC surface motionToken=%u liveMatch=%d colliderOwner=unverified ambiguous=%d fresh=%d frame=%llu",impact.motionToken,revalidated,impact.ambiguous,fresh,drawFrame);
  note("NPC context live=%u nearestXY=%.2f z=%.2f refreshed=%d",valid,sqrtf(closest),nearest.z,retried);
  note("NPC contact candidates=%u moving=%u soleCandidate=%u soleWalker=%u",candidates.nearby,candidates.walked,candidates.token,candidates.soleWalker());
  return revalidated?impact.motionToken:0;
}
static Id processContact(const rig::Impact& hit,int side,int kind,float speed,bool moving,bool pulse){
  bool pending=false;
  if(moving && hit.current(drawFrame,GetTickCount64())){
    for(Id j=0;j<count;j++)if(actors[j].token==hit.motionToken){
      pending=!actors[j].contact[side].held;
      break;
    }
  }
  // Resolve against the same census that supplied the candidate.
  Id match=(pending || pulse)?check(hit,side):0;
  if(!entered(hit,side,moving,GetTickCount64(),match))return 0;
  for(Id j=0;j<count;j++){
    auto& a=actors[j];
    if(a.token!=match || !live(a))continue;
    if(simulationSession && kind>=1 && kind<=3){listeners::sample(a,true);compareContact(a);}
    bool recorded=a.watch.mark(drawFrame,a.token,hit.motionToken,true);
    note("actor phase=impact token=%u recorded=%d frame=%llu",a.token,recorded,drawFrame);
    note("NPC entry frame=%llu hand=%d token=%u kind=%d speed=%.2f point=%.3f,%.3f,%.3f",
         drawFrame,side,match,kind,speed,hit.point.x,hit.point.y,hit.point.z);
    return match;
  }
  return 0;
}
}
