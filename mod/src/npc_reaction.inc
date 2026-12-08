// Short, additive VR pose. The game retains exclusive ownership of health,
// AI and death. Never send an attack input or advance a synthetic hit count.
namespace recoil {
static ULONGLONG key(const rig::BindMesh& m){
  return m.signature[0]^(m.signature[1]*0x9e3779b97f4a7c15ULL);
}
static XMMATRIX matrix(const XMFLOAT4* p){
  return XMMatrixTranspose(XMMATRIX(XMLoadFloat4(p),XMLoadFloat4(p+1),
    XMLoadFloat4(p+2),XMVectorSet(0,0,0,1)));
}
// All material passes belonging to the same actor must move together.
// Transform the draw before stereo projection, never the simulation or player.
#include "guard_blend.inc"
struct Reaction {
  unsigned token=0, entity=0, behavior=0,world=0;
  XMFLOAT3 pos{},axis{},impact{},landing{};
  float turn=0,strength=0,restPitch=0,nextPitch=0;
  ULONGLONG start=0;
  GuardPose from{},pose{};
  bool interrupted=false,reported=false;
  bool settled=false,lethal=false,damaged=false;
  ULONGLONG surface=0;
  float standing=0,lowest=10;
  unsigned dropping=0;
  bool nativeFall=false;
};
static std::vector<Reaction> responses;
static void beginReaction(unsigned token,bool lethal,bool damaged,const rig::Impact& hit,float speed){
  for(unsigned i=0;i<movingNpc::count;i++){
    auto& a=movingNpc::actors[i];
    if(a.token!=token || !movingNpc::live(a))continue;
    Reaction f{token,a.entity,a.behavior,movingNpc::world,movingNpc::position(a.entity)};
    auto away=XMVectorSetZ(XMLoadFloat3(&f.pos)-XMLoadFloat3(&anchor),0);
    if(rig::length(away)<.01f)away=rig::vec(0,1,0);
    away=rig::unit(away);
    auto up=rig::vec(0,0,1),right=XMVector3Cross(up,away);
    auto swing=XMVectorSetZ(XMLoadFloat3(&hit.travel),0);
    float side=rig::length(swing)>.001f?rig::dot3(right,rig::unit(swing)):0.f;
    float offset=rig::dot3(right,XMLoadFloat3(&hit.point)-XMLoadFloat3(&f.pos));
    f.landing=f.pos;f.impact=hit.point;f.damaged=damaged;
    f.surface=hit.meshKey;
    f.turn=std::clamp(side*.55f-offset*1.05f,-.65f,.65f);
    f.strength=std::clamp(speed*.09f,.45f,1.f);
    XMStoreFloat3(&f.axis,XMVector3Cross(up,rig::unit(away+right*(side*.6f))));
    f.start=GetTickCount64();f.lethal=lethal;
    if(!lethal && hit.observedMs && hit.observedMs<=f.start)
      f.start-=std::min<ULONGLONG>(33,f.start-hit.observedMs);
    for(auto& prior:responses)if(prior.token==token && prior.world==f.world &&
        prior.entity==a.entity && prior.behavior==a.behavior){
      if(prior.lethal)return;
      if(f.start>=prior.start && f.start-prior.start<reactionDuration(prior.strength)){f.from=prior.pose;f.interrupted=true;}
      prior=f;return;
    }
    responses.push_back(f);return;
  }
}
static ULONGLONG clockMs,cameraFrame;
static XMMATRIX impactCamera;
static void updateReactions(){
  clockMs=GetTickCount64();
  for(auto& f:responses)for(unsigned i=0;i<movingNpc::count;i++){
    auto& a=movingNpc::actors[i];
    if(i==0)f.restPitch=f.nextPitch;
    if(a.token==f.token && a.entity==f.entity && a.behavior==f.behavior && movingNpc::live(a)){
      auto p=movingNpc::position(a.entity);
      if(movingNpc::distance(p,f.pos)<1.5f)f.pos=p;
      break;
    }
  }
  responses.erase(std::remove_if(responses.begin(),responses.end(),[](const Reaction& f){
    if(f.world!=movingNpc::world || (!f.lethal && clockMs-f.start>=reactionDuration(f.strength)))return true;
    for(unsigned i=0;i<movingNpc::count;i++){
      auto& a=movingNpc::actors[i];
      if(a.token==f.token && a.entity==f.entity && a.behavior==f.behavior && movingNpc::live(a))
      {

        return movingNpc::distance(movingNpc::position(a.entity),f.pos)>1.5f;
      }
    }
    return true;
  }),responses.end());
  for(auto& f:responses){
    // Decide once between frames so both eyes and all attachments agree.
    if(f.lethal && !f.nativeFall && f.standing>0){
      f.dropping=f.lowest<f.standing-.24f?f.dropping+1:0;
      if(f.dropping>=2){
        f.nativeFall=true;
        note("native falling pose token=%u dt=%llu",f.token,clockMs-f.start);
      }
    }
    f.lowest=10;
    f.pose=sampleGuard(f,float(clockMs-f.start));
  }
}
static XMMATRIX responseMatrix(const Reaction& f){
  auto base=XMLoadFloat3(&f.pos);
  return rig::around(base,base+XMLoadFloat3(&f.pose.shift),XMMatrixRotationQuaternion(XMLoadFloat4(&f.pose.root)));
}
// Match only a verified rigid equipment mesh. Keep Ezio and other owners separate.
static bool equipment(const XMMATRIX& world,XMMATRIX& viewWorld,bool guardPart){
  auto grip=world.r[3];
  float best=guardPart?1.19f:.92f;
  auto distance=[&](const XMFLOAT3& p){return rig::length(grip-XMLoadFloat3(&p)-rig::vec(0,0,1.03f));};
  const Reaction* hit=nullptr;
  for(auto& f:responses)if(distance(f.pos)<best){hit=&f;best=distance(f.pos);}
  XMFLOAT3 playerFeet{anchor.x,anchor.y,playerGround};
  if(!hit || hit->nativeFall)return false;
  auto delta=grip-XMLoadFloat3(&hit->pos);
  float radius=rig::length(XMVectorSetZ(delta,0));
  // A drawn attachment rises with the wrist during the last pose.
  if(guardPart && (radius>1.02f || XMVectorGetZ(delta)<.23f || XMVectorGetZ(delta)>2.13f))return false;
  if(!guardPart && distance(playerFeet)<std::max(.60f,best+.16f))return false;
  for(unsigned i=0;i<movingNpc::count;i++){
    auto& a=movingNpc::actors[i];
    if(a.entity && a.token!=hit->token && distance(a.pos)<best+.07f)return false;
  }
  auto tr=responseMatrix(*hit);
  auto gripAfter=XMVector3TransformCoord(grip,tr);
  // Keep the released prop next to the body as its last animation finishes.
  // Position and flatten around the same pivot for every section.

  if(hit->lethal && clockMs-hit->start>1190){
    float t=std::min(1.f,float(clockMs-hit->start-1190)/397.f);
    t=t*t*(3-2*t);
    auto blade=XMVector3Normalize(XMVector3TransformNormal(world.r[2],tr));
    auto pivot=XMVector3Cross(blade,rig::vec(0,0,1));
    if(rig::length(pivot)<1e-4f)pivot=rig::vec(1,0,0);
    float angle=-asinf(std::clamp(XMVectorGetZ(blade),-1.f,1.f));
    float dz=hit->landing.z+.045f-XMVectorGetZ(gripAfter);
    if(simulationSession && t==1.f && clockMs-hit->start<1690)
      note("settled gear actor=%u v=%u t=%u height=%.3f",hit->token,meshVertices,meshTriangles,XMVectorGetZ(gripAfter)+dz-hit->landing.z);
    tr*=rig::around(gripAfter,gripAfter+rig::vec(0,0,dz*t),XMMatrixRotationAxis(pivot,angle*t));
  }
  viewWorld=world*tr*XMMatrixInverse(nullptr,world)*viewWorld;
  if(simulationSession && clockMs-hit->start<120)note("NPC gear token=%u frame=%llu",hit->token,drawFrame);
  return true;
}
// Retarget the relative spine motion, keeping the live actor's starting stance.
// All draw batches use the same frame time and world-space joint pivots.
static void articulate(const Reaction& f,const rig::Palette& bones,const rig::BindMesh* mesh,
    unsigned size,unsigned vertices,const XMMATRIX& world,StereoPass& pass){
  float ms=float(clockMs-f.start);
  if(!f.lethal && ms>=float(reactionDuration(f.strength)))return;
  auto ease=[](float t){t=std::clamp(t,0.f,1.f);return t*t*(3.f-2.f*t);};
  auto up=rig::vec(0,0,1),base=XMLoadFloat3(&f.pos),axis=XMLoadFloat3(&f.axis);
  auto pivot=[&](float z,const XMMATRIX& rot){auto pt=base+up*z;return rig::around(pt,pt,rot);};
  auto inv=XMMatrixInverse(nullptr,world);
  auto knee=XMLoadFloat4(&f.pose.knee);
  auto flex=[&](float amount){
    return XMMatrixRotationQuaternion(XMQuaternionSlerp(XMQuaternionIdentity(),knee,amount));
  };
  bool face=(mesh && mesh->headOnly)||vertices==840||vertices==130||vertices==457||vertices==458||vertices==459||vertices==462;
  pass.saved=bones;pass.responsePose=bones;
  // Split meshes may weight the same joint at very different bind heights.
  // Share the first resolved world-space correction for that exact bone
  // across the actor's boots, clothing and skin, never across actors/frames.
  struct JointPose { unsigned token; XMFLOAT4X4 bind,delta; };
  static std::vector<JointPose> jointsThisFrame;
  static ULONGLONG frameId=~0ULL;
  if(frameId!=drawFrame){frameId=drawFrame;jointsThisFrame.clear();}
  unsigned changed=0;
  for(unsigned k=0;k<size;k++){
    if(!face && (!mesh || !mesh->centre[k].w))continue;
    float z=face?1.65f:mesh->centre[k].z;
    if(vertices==343 || vertices==304)z=1.38f;
    if(!(z>0 && z<2.2f))continue;
    float chest=ease((z-.87f)/.44f);
    auto spin=XMQuaternionSlerp(XMQuaternionIdentity(),XMLoadFloat4(&f.pose.spine),chest);
    auto torso=XMMatrixRotationQuaternion(spin);
    auto joints=pivot(1.03f,torso)*pivot(.94f,flex(-ease((z-.78f)/.28f)))*
      pivot(.48f,flex(2*ease((z-.34f)/.32f)))*
      pivot(.08f,flex(-ease(z/.23f)));
    auto worldBone=matrix(bones.row+k*3)*world;
    XMFLOAT4X4 bind;XMStoreFloat4x4(&bind,worldBone);
    auto found=std::find_if(jointsThisFrame.begin(),jointsThisFrame.end(),[&](const JointPose& j){
      return j.token==f.token && !memcmp(&j.bind,&bind,sizeof(bind));
    });
    if(found!=jointsThisFrame.end())joints=XMLoadFloat4x4(&found->delta);
    else if(jointsThisFrame.size()<512){
      JointPose entry{f.token,bind,{}};XMStoreFloat4x4(&entry.delta,joints);
      jointsThisFrame.push_back(entry);
    }
    auto posed=XMMatrixTranspose(worldBone*joints*inv);
    for(int r=0;r<3;r++)XMStoreFloat4(pass.responsePose.row+3*k+r,posed.r[r]);
    changed++;
  }
  if(changed)pass.responseRows=size*3;
  if(simulationSession && changed && ms<180)note("guard track token=%u lethal=%d vertices=%u joints=%u",f.token,f.lethal,vertices,changed);
}
static bool reactionDraw(Dev* d,int reg,const XMMATRIX& world,XMMATRIX& viewWorld,unsigned vertices,StereoPass& pass){
  if(responses.empty())return false;
  rig::Palette bones{};
  if(reg<0 || reg>253)return false;
  unsigned size=std::min<unsigned>(rig::bones,(256-reg)/3);
  if(FAILED(d->GetVertexShaderConstantF(reg,&bones.row[0].x,size*3)))return false;
  auto root=XMVector3TransformCoord(XMVectorZero(),matrix(bones.row)*world);
  bool nearBody=false;
  for(auto& f:responses)if(rig::length(root-XMLoadFloat3(&f.pos))<4.2f)nearBody=true;
  if(!nearBody)return false;
  auto mesh=rig::mesh(d,vertices);
  // Body palettes use an actor origin. Exposed skin and facial draws
  // can instead start at a wrist or face, or use scaled bind coordinates.
  auto error=[&](FXMVECTOR base){
    auto delta=root-base;
    float z=XMVectorGetZ(delta);
    float horizontal=rig::length(XMVectorSetZ(delta,0));
    float err=(z>.45f && z<1.95f)?horizontal:100.f;
    for(unsigned k=0;k<size;k++){
      if(!mesh || !mesh->centre[k].w)continue;
      auto& b=mesh->centre[k];
      auto tr=matrix(bones.row+3*k)*world;
      auto pt=XMVector3TransformCoord(rig::vec(0,0,b.z),tr);
      err=std::min(err,rig::length(pt-base-rig::vec(0,0,b.z)));
      auto actual=XMVector3TransformCoord(rig::vec(b.x,b.y,b.z),tr)-base;
      float height=XMVectorGetZ(actual);
      if(height>1.42f && height<1.96f && fabsf(b.x)<.24f)
        err=std::min(err,rig::length(XMVectorSetZ(actual,0)));
    }
    auto first=matrix(bones.row)*world;
    // The face uses a separate local scale. Intersect the transformed
    // bind axis with the height of the face, instead of using the feet.
    const bool faceBatch=vertices==840 || vertices==130 || vertices==457 || vertices==458 || vertices==459 || vertices==462 || (mesh && mesh->headOnly);
    if((z<-.85f && z>-2.45f) || faceBatch){
      auto dir=first.r[2];
      float dz=XMVectorGetZ(dir);
      if(fabsf(dz)>.001f){
        auto face=delta+dir*((1.64f-z)/dz);
        err=std::min(err,rig::length(XMVectorSetZ(face,0)));
      }
      if(faceBatch && mesh){
        // The head can be pitched well forward. Reconstruct the centre
        // from the actual skin weights rather than the first joint alone.
        auto centre=XMVectorZero();float mass=0;
        for(unsigned k=0;k<size;k++){
          auto& b=mesh->centre[k];if(!b.w)continue;
          auto p=XMVector3TransformCoord(rig::vec(b.x,b.y,b.z),matrix(bones.row+3*k)*world);
          centre+=p*b.w;mass+=b.w;
        }
        if(mass>0){
          auto relative=centre/mass-base;
          if(XMVectorGetZ(relative)>.85f && XMVectorGetZ(relative)<2.1f)
            return rig::length(XMVectorSetZ(relative,0));
        }
      }
      if(mesh)for(auto& b:mesh->centre)if(b.w && fabsf(b.z)>.01f){
        auto v=XMVector3TransformNormal(rig::vec(b.x,b.y,b.z),first);
        float vz=XMVectorGetZ(v);
        if(fabsf(vz)>.01f){
          auto face=delta+v*((1.64f-z)/vz);
          err=std::min(err,rig::length(XMVectorSetZ(face,0)));
        }
      }
    }
    for(float h:{.05f,.8f,1.25f,1.65f}){
      auto pt=XMVector3TransformCoord(rig::vec(0,0,h),first);
      err=std::min(err,rig::length(pt-base-rig::vec(0,0,h)));
    }
    return err;
  };
  Reaction* match=nullptr;
  const bool splitSkin=vertices==840 || vertices==130 || vertices==457 || vertices==458 ||
      vertices==459 || vertices==462 || vertices==343 || vertices==304 || (mesh && mesh->headOnly);
  float best=splitSkin?.79f:.49f;
  for(auto& f:responses){
    auto base=XMLoadFloat3(&f.pos);
    float err=error(base);
    auto dt=clockMs-f.start;
    if(simulationSession && f.lethal && dt>=300 && dt<365){
      XMFLOAT3 v;XMStoreFloat3(&v,root-base);
      note("fall draw actor=%u vertices=%u reg=%d err=%.3f root=%.2f,%.2f,%.2f",f.token,vertices,reg,err,v.x,v.y,v.z);
    }
    if(simulationSession && f.lethal && dt>=300 && dt<365 && XMVectorGetZ(root-base)<-.9f){
      auto dir=(matrix(bones.row)*world).r[2];
      note("face check vertices=%u axis=%.3f %.3f %.3f",vertices,XMVectorGetX(dir),XMVectorGetY(dir),XMVectorGetZ(dir));
    }
    if(err<best){best=err;match=&f;}
  }
  if(!match)return false;
  auto& f=*match;
  auto base=XMLoadFloat3(&f.pos);
  for(unsigned j=0;j<movingNpc::count;j++){
    auto& a=movingNpc::actors[j];
    if(!a.entity || a.token==f.token || movingNpc::distance(a.pos,f.pos)>1.2f)continue;
    if(error(XMLoadFloat3(&a.pos))<best+(splitSkin?0.f:.025f))return false;
  }
  if(f.lethal && (vertices==39 || vertices==49 || vertices==54 || vertices==840)){
    auto head=root-base;
    float height=XMVectorGetZ(head);
    if(height>1.32f && height<1.94f && rig::length(XMVectorSetZ(head,0))<.68f){
      auto direction=XMVector3Cross(XMLoadFloat3(&f.axis),rig::vec(0,0,1));
      float target=atan2f(.025f-rig::dot3(head,direction),height);
      f.nextPitch=f.restPitch+.24f*(std::clamp(target,-.32f,.36f)-f.restPitch);
    }
  }
  if(f.nativeFall)return true;
  if(f.lethal && mesh && key(*mesh)==f.surface){
    // Measure the unmodified torso palette, never our rendered pose.
    float sum=0;unsigned n=0;
    for(unsigned k=0;k<size;k++){
      const auto& b=mesh->centre[k];
      if(!b.w || b.z<.88f || b.z>1.46f || fabsf(b.x)>.24f || fabsf(b.y)>.26f)continue;
      auto pt=XMVector3TransformCoord(rig::vec(b.x,b.y,b.z),matrix(bones.row+3*k)*world);
      sum+=XMVectorGetZ(pt-base);++n;
    }
    if(n>=2){
      float h=sum/n;
      if(!f.standing && clockMs-f.start<125 && h>.8f && h<1.65f)f.standing=h;
      if(h>.02f)f.lowest=std::min(f.lowest,h);
    }
  }
  articulate(f,bones,mesh,size,vertices,world,pass);
  if(pass.responseRows && !f.reported){
    f.reported=true;
    note("guard blend session=%s token=%u track=%s interrupted=%d frame=%llu",
      simulationSession?"sim":"xr",f.token,f.lethal?"death":f.strength>.62f?"heavy":"light",f.interrupted,drawFrame);
  }
  auto elapsed=clockMs-f.start;
  auto tr=responseMatrix(f);
  viewWorld=world*tr*XMMatrixInverse(nullptr,world)*viewWorld;
  if(simulationSession && !f.lethal && elapsed<165)
    note("VR flinch token=%u frame=%llu vertices=%u",f.token,drawFrame,vertices);
  if(simulationSession && f.lethal && (elapsed<1620 || !f.settled)){
    note("VR fall token=%u frame=%llu vertices=%u dt=%llu",f.token,drawFrame,vertices,elapsed);
    if(elapsed>=1587)f.settled=true;
  }
  return f.lethal;
}

// Reconstruct a common torso reference from each batch's own palette.
static bool locate(const rig::BindMesh& m,const rig::Palette& pose,const XMMATRIX& world,XMFLOAT3& result){
  int index=-1;float score=.58f;
  for(unsigned i=0;i<rig::bones;i++){
    auto b=m.centre[i];
    if(!b.w || b.z<.55f || b.z>1.95f)continue;
    float cost=fabsf(b.z-1.02f)*.45f+fabsf(b.x)+fabsf(b.y);
    if(cost<score){index=int(i);score=cost;}
  }
  if(index<0)return false;
  float z=m.centre[index].z;
  auto centre=XMVector3TransformCoord(rig::vec(0,0,z),matrix(pose.row+3*index)*world);
  centre+=rig::vec(0,0,1.02f-z);
  XMStoreFloat3(&result,centre);
  return rig::length(centre-XMLoadFloat3(&anchor))<2.55f;
}
}
