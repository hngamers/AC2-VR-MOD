// Adapted from AC1 V1.4 release_blade_guard.h. AC2 holds its own guard
// input while the displayed edge intersects a defensive lane. AC2 still
// decides the outcome of incoming attacks. No AC1 addresses are used.
namespace bladeGuard {
static uintptr_t actor;
static ULONGLONG stamp;
static int kind[2];
static bool raised[2];
static XMVECTOR root,front;
static int held(int i){
  return heldItem==WheelItem::Knives && itemHand==i ? 4 : rig::meleeKind(i);
}
static bool corridor(const rig::Edge& edge, XMVECTOR forward,float gap,XMVECTOR base=root){
  auto right=XMVector3Cross(forward,rig::vec(0,1,0));
  auto local=[&](XMVECTOR p){
    auto d=p-base;
    return rig::vec(rig::dot3(d,forward),rig::dot3(d,right),XMVectorGetY(d));
  };
  auto a=local(edge.start),v=local(edge.end)-a;
  if(rig::length(v)<.01f || hypotf(XMVectorGetY(v),XMVectorGetZ(v))<.2f*rig::length(v))return false;
  float lo[]={.025f,-.085f,1.05f},hi[]={std::min(gap,.95f),.085f,1.82f};
  float enter=0,leave=1;
  for(unsigned j=0;j<3;j++){
    float x=XMVectorGetByIndex(a,j),d=XMVectorGetByIndex(v,j);
    if(!std::isfinite(x) || !std::isfinite(d))return false;
    if(fabsf(d)<1.e-6f){if(x<lo[j] || x>hi[j])return false;continue;}
    float t=(lo[j]-x)/d,u=(hi[j]-x)/d;
    enter=std::max(enter,std::min(t,u));leave=std::min(leave,std::max(t,u));
    if(enter>leave)return false;
  }
  return true;
}
static rig::Edge edges[2];
static void publish(bool active){
  actor=active?owner:0;stamp=GetTickCount64();
  root=XMVectorSetY(rig::lean,rig::floorY);
  front=XMVector3TransformNormal(rig::vec(0,0,-1),rig::bodyTurn);
  for(int i=0;i<2;i++){
    kind[i]=0;raised[i]=false;
    if(!active || !rig::arms[i].valid || (hands[i].grip.locationFlags&3)!=3)continue;
    int k=held(i);if(!k)continue;
    if(k==4){
      // Same grip correction and native mesh coordinates as drawThrowingDagger.
      auto m=rig::arms[i].weapon;
      m.r[3]+=XMVector3TransformNormal(rig::vec(i?-.009f:.009f,0,.012f),rig::bodyTurn);
      edges[i]={XMVector3TransformCoord(rig::vec(0,0,1387.f/32767.f),m),
                XMVector3TransformCoord(rig::vec(0,0,6605.f/32767.f),m)};
    }else if(!rig::weaponEdge(i,edges[i]))continue;
    kind[i]=k;
    raised[i]=corridor(edges[i],front,.95f);
  }
}
static void observe(const XMFLOAT3& pos,const XMMATRIX& view){
  if(!actor || actor!=owner || GetTickCount64()-stamp>150)return;
  auto d=XMVector3TransformCoord(XMLoadFloat3(&pos),view)-root;
  if(fabsf(XMVectorGetY(d))>1.f)return;
  d=XMVectorSetY(d,0);
  float gap=rig::length(d);
  if(!(gap>=.05f && gap<=1.5f) || rig::dot3(d,front)<=0)return;
  for(int i=0;i<2;i++)if(kind[i] && !raised[i])raised[i]=corridor(edges[i],d/gap,gap);
}
}
bool swordAcrossChest(){
  using namespace bladeGuard;
  if(!firstPerson || !shiftValid || !actor || actor!=owner || GetTickCount64()-stamp>150 ||
     climbingView() || codexOpen() || chestWheelOpen() || shopVisible() || pistolAiming())return false;
  for(int i=0;i<2;i++)if(raised[i] && kind[i]==held(i) && (hands[i].grip.locationFlags&3)==3)return true;
  return false;
}
