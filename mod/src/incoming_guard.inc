// AC2 Steam, inside movingNpc::listeners. Only the render thread publishes
// tracked poses. The gameplay callback consumes a short-lived immutable copy.
namespace incoming {
constexpr Id original=0x141b3a0,slot=0x1e3130c+8;
struct Pose {
  Id defender{},scene{};
  ULONGLONG tick{};
  XMMATRIX view{};
  XMVECTOR base{},front{};
  rig::Edge edge[2]{};
  int kind[2]{};
};
static SRWLOCK lock=SRWLOCK_INIT;
static Pose latest;
static XMMATRIX view;
static ULONGLONG viewTime;
static Id viewOwner;
static volatile LONG feedback;
static void camera(const XMMATRIX& m){
  view=m;viewTime=GetTickCount64();viewOwner=owner;
}
static Id gauge(Id b){
  Id ai=field(b,16);
  return field(ai,0x64)==b?field(field(ai,0x58),8):0;
}
static int intercept(Id self,Id event){
  if(!TryAcquireSRWLockShared(&lock))return -1;
  Pose p=latest;
  ReleaseSRWLockShared(&lock);
  if(!p.defender || GetTickCount64()-p.tick>150 || field(self)!=0x1e3130c)return -1;
  Id b=field(self,4),target=field(b,8);
  if(target!=p.defender || field(target,0x6c)!=p.scene || field(event)!=0x1e07228)return -1;
  Id ref=field(event,4),source=field(ref),type=field(event,8);
  if(simulationSession)note("guard incoming type=%u value=%d source=%08x hp=%d blades=%d,%d",type,int(field(event,12)),source,int(field(gauge(b),8)),p.kind[0],p.kind[1]);
  if(source==target || !source || field(source,0xe0)!=ref || field(source,0x6c)!=p.scene ||
     field(source)!=entityType || type!=17)return -1;
  auto from=position(source),to=position(target);
  auto d=XMVectorSetZ(XMLoadFloat3(&from)-XMLoadFloat3(&to),0);
  float gap=rig::length(d);
  if(!(gap>.05f && gap<=2.5f && fabsf(from.z-to.z)<=1.f))return -1;
  auto dir=XMVectorSetY(XMVector3TransformNormal(d/gap,p.view),0);
  if(simulationSession)note("guard lane gap=%.2f front=%.2f",gap,rig::dot3(dir,p.front));
  if(!(rig::length(dir)>.95f && rig::dot3(dir,p.front)>0))return -1;
  // Only a current humanoid melee source and a transverse blade may block.
  Id list=field(source,0x74),n=(field(source,0x78)>>16)&0x3fff;
  bool human=false;
  for(Id j=0;list && j<n && n<=128;j++){
    Id behavior=field(list,j*4);
    if(!behavior || field(behavior,8)!=source)continue;
    Id ai=field(behavior,16);
    if(ai && field(ai,0x64)==behavior && field(ai,0x68)==source &&
       field(ai,0x74) && field(ai,0x74)==field(behavior,24)){human=true;break;}
  }
  if(!human)return -1;
  for(int i=0;i<2;i++)if(p.kind[i] && bladeGuard::corridor(p.edge[i],rig::unit(dir),gap,p.base)){
    InterlockedOr(&feedback,1L<<i);
    if(simulationSession)note("physical block hand=%d kind=%d distance=%.2f hp=%d source=%08x",i,p.kind[i],gap,int(field(gauge(b),8)),source);
    return i;
  }
  return -1;
}
using Handler=Id(__thiscall*)(void*,void*);
static Id __fastcall receive(void* self,void*,void* event){
  Id s=Id(uintptr_t(self)),e=Id(uintptr_t(event));
  if(intercept(s,e)>=0)return 0;
  return reinterpret_cast<Handler>(original)(self,event);
}
static bool knownReceiver(Id a){return a==original || a==Id(uintptr_t(&receive));}
static void install(){
  if(!active() || field(slot)!=original || field(0x1e31300,4)!=0x141ac40 ||
      field(0x1e07228,20)!=0xfbb3b0)return;
  HMODULE module{};
  if(!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_PIN,
       reinterpret_cast<LPCWSTR>(&receive),&module))return;
  auto table=reinterpret_cast<void* volatile*>(slot);
  DWORD old,ignored;
  if(!VirtualProtect((void*)slot,sizeof(void*),PAGE_READWRITE,&old))return;
  auto previous=InterlockedCompareExchangePointer(table,(void*)&receive,(void*)original);
  VirtualProtect((void*)slot,sizeof(void*),old,&ignored);
  if(previous==(void*)original)note("AC2 incoming melee guard installed");
}
static void publish(){
  Pose p{};
  if(bladeGuard::actor && player==bladeGuard::actor && world && viewOwner==player &&
     GetTickCount64()-viewTime<=150 && active()){
    install();
    p.defender=player;p.scene=world;p.tick=std::min(viewTime,bladeGuard::stamp);
    p.base=bladeGuard::root;p.front=bladeGuard::front;p.view=view;
    for(int i=0;i<2;i++){
      int k=bladeGuard::kind[i];
      if(k>=1 && k<=3){p.kind[i]=k;p.edge[i]=bladeGuard::edges[i];}
    }
  }
  AcquireSRWLockExclusive(&lock);latest=p;ReleaseSRWLockExclusive(&lock);
  LONG buzz=InterlockedExchange(&feedback,0);
  for(int i=0;i<2;i++)if((buzz&(1<<i)) && p.kind[i])contactPulse(i,.80f,90,"physical-block");
}
}
