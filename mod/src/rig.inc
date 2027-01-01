#include "held_pose.h"
#include <map>
#include <tuple>

namespace rig {
constexpr unsigned bones=42;
#include "blade_points.inc"
struct Palette { XMFLOAT4 row[bones*3]; };
struct SkinPoint {
  short p[3];
  BYTE index[4],weight[4];
};
struct SkinSurface {
  std::vector<SkinPoint> points;
  std::vector<WORD> indices;
  ComPtr<IDirect3DIndexBuffer9> buffer;
  UINT start=0,minimum=0;
};
static UINT indexStart,indexMinimum,triangleCount;
struct BindMesh {
  mutable SkinSurface surface;
  bool headOnly=false,legPanel=false;
  uint64_t signature[2]{};
  ComPtr<IDirect3DVertexBuffer9> buffer;
  ComPtr<IDirect3DVertexDeclaration9> declaration;
  int bladeSide=-1;
  UINT positionOffset=0;
  std::vector<UINT> insertVertices;
  std::vector<BYTE> nativeVertices;
  mutable ComPtr<IDirect3DVertexBuffer9> bladeBuffer;
  mutable ComPtr<IDirect3DVertexBuffer9> sleeveBuffer;
  mutable std::vector<std::pair<WORD,WORD>> seams;
  mutable float lastExtension=-1;
  XMFLOAT4 centre[bones]{};
  mutable int bracerSide=-2, locationBone=0;
};
using Key=std::tuple<uintptr_t,uintptr_t,UINT,UINT,UINT>;
static std::map<Key,BindMesh> meshes;
static int firstVertex;
static XMVECTOR vec(float x,float y,float z) { return XMVectorSet(x,y,z,0); }
static XMVECTOR point(XrVector3f p) {return vec(p.x,p.y,p.z);}
static float length(XMVECTOR p){return XMVectorGetX(XMVector3Length(p));}
static XMVECTOR unit(XMVECTOR p){return XMVector3Normalize(p);}
static XMMATRIX basis(XMVECTOR forward,XMVECTOR up) {
  auto f=XMVectorSetW(unit(forward),0.f),r=unit(XMVector3Cross(f,up));
  return XMMATRIX(r,unit(XMVector3Cross(r,f)), -f,XMVectorSet(0,0,0,1));
}
static XMMATRIX around(XMVECTOR src,XMVECTOR dst,XMMATRIX rotation){
  return XMMatrixTranslationFromVector(-src)*rotation*XMMatrixTranslationFromVector(dst);
}
static XMMATRIX swing(XMVECTOR from, XMVECTOR to){
  from=unit(from);to=unit(to);
  float dot=std::clamp(XMVectorGetX(XMVector3Dot(from,to)),-1.f,1.f);
  if(dot>.99999f)return XMMatrixIdentity();
  auto axis=XMVector3Cross(from,to);
  if(dot<-.99999f) axis=XMVector3Orthogonal(from);
  return XMMatrixRotationAxis(axis,acosf(dot));
}
static const BindMesh* mesh(Dev *d,UINT count){
  ComPtr<IDirect3DVertexBuffer9> vb;
  ComPtr<IDirect3DVertexDeclaration9> decl;
  UINT offset=0,stride=0;
  if(firstVertex<0 || count==0 || count>16000 ||
    FAILED(d->GetStreamSource(0,&vb,&offset,&stride)) || !vb || !stride ||
    FAILED(d->GetVertexDeclaration(&decl)) || !decl) return nullptr;
  D3DVERTEXBUFFER_DESC desc{};
  const uint64_t begin=uint64_t(offset)+uint64_t(firstVertex)*stride;
  if(FAILED(vb->GetDesc(&desc)) || begin+uint64_t(count)*stride>desc.Size) return nullptr;
  Key key{(uintptr_t)vb.Get(),(uintptr_t)decl.Get(),UINT(begin),stride,count};
  auto found=meshes.find(key);if(found!=meshes.end())return &found->second;
  if(meshes.size()>=768)meshes.clear();
  auto &m=meshes[key];m.buffer=vb;m.declaration=decl;
  D3DVERTEXELEMENT9 e[MAXD3DDECLLENGTH+1];UINT n=0;
  if(FAILED(decl->GetDeclaration(e,&n)))return nullptr;
  int pos=-1,idx=-1,wt=-1;
  for(UINT i=0;i<n;i++)if(e[i].Stream==0){
    if(e[i].Usage==D3DDECLUSAGE_POSITION && e[i].Type==D3DDECLTYPE_SHORT4N)pos=e[i].Offset;
    if(e[i].Usage==D3DDECLUSAGE_BLENDINDICES && e[i].Type==D3DDECLTYPE_UBYTE4)idx=e[i].Offset;
    if(e[i].Usage==D3DDECLUSAGE_BLENDWEIGHT && e[i].Type==D3DDECLTYPE_UBYTE4N)wt=e[i].Offset;
  }
  if(pos<0 || idx<0 || wt<0 || unsigned(pos+8)>stride || unsigned(idx+4)>stride || unsigned(wt+4)>stride)return nullptr;
  void *ptr=nullptr;if(FAILED(vb->Lock(UINT(begin),stride*count,&ptr,D3DLOCK_READONLY)))return nullptr;
  if(stride>=16)memcpy(m.signature,ptr,sizeof(m.signature));
  m.surface.points.resize(count);
  m.headOnly=true;float minZ=10,maxZ=-10,maxX=0;unsigned facePoints=0;
  for(UINT i=0;i<count;i++){
    auto v=(const BYTE*)ptr+i*stride;
    auto &point=m.surface.points[i];
    memcpy(point.p,v+pos,6);memcpy(point.index,v+idx,4);memcpy(point.weight,v+wt,4);
    const auto &xyz=point.p;
    float z=xyz[2]/2048.f,x=fabsf(xyz[0]/2048.f);
    minZ=std::min(minZ,z);maxZ=std::max(maxZ,z);maxX=std::max(maxX,x);
    if(z>1.48f && x<.205f)++facePoints;
    // Eye, hair, hood and face batches are entirely above the bind neckline.
    if(xyz[2]<int(1.435f*2048) || abs(int(xyz[0]))>int(.25f*2048))m.headOnly=false;
    for(int j=0;j<4;j++){unsigned k=v[idx+j];int w=v[wt+j];if(k>=bones || !w)continue;
      auto &c=m.centre[k];c.x+=xyz[0]*w/2048.f;c.y+=xyz[1]*w/2048.f;c.z+=xyz[2]*w/2048.f;c.w+=w;}}
  if(count && facePoints*100u>=count*96u && minZ>1.30f)m.headOnly=true;
  m.legPanel=minZ>=.15f && minZ<.63f && maxZ>.69f && maxZ<1.14f && maxX<.42f;
  // Only substitute a stream when every point of the equipped native
  // insert is present. Other outfits retain their own original draw.
  if(count==448 || count==452 || count==485){
    int side=count==485?1:0;
    const auto &points=bladePoints[count==452?2:side];
    bool found[25]{};
    for(UINT i=0;i<count;i++){
      auto v=(const BYTE*)ptr+i*stride+pos;
      for(int j=0;j<25;j++)if(memcmp(v,points[j],6)==0){
        found[j]=true;m.insertVertices.push_back(i);break;
      }
    }
    if(std::all_of(found,found+25,[](bool value){return value;})){
      m.bladeSide=side;m.positionOffset=pos;
      m.nativeVertices.assign((const BYTE*)ptr,(const BYTE*)ptr+count*stride);
    }
  }
  if(count==84 || count==173){
    m.positionOffset=pos;
    m.nativeVertices.assign((const BYTE*)ptr,(const BYTE*)ptr+count*stride);
  }
  vb->Unlock();
  for(auto &c:m.centre)if(c.w){c.x/=c.w;c.y/=c.w;c.z/=c.w;}
  return &m;
}

// Native first robes, captured in the private Auditore study after the chest.
enum class FirstRobe { None, Torso, LeftArm, RightArm };
static FirstRobe firstRobe(Dev* d, UINT n, UINT triangles){
  uint64_t a,b;
  FirstRobe part;
  if(n>65535 || triangles>65535)return FirstRobe::None;
  switch((n<<16)|triangles){
    case (188u<<16)|267: a=0x7fff07e9006efca8ULL; b=0xff0a814b007efd85ULL; part=FirstRobe::RightArm; break;
    case (142u<<16)|104: a=0x7fff07f4ffdcfcfbULL; b=0x0096e3c800583de4ULL; part=FirstRobe::RightArm; break;
    case (1018u<<16)|1496: a=0x7fff0c15ffbffecfULL; b=0x00124b56ffbc145eULL; part=FirstRobe::Torso; break;
    case (412u<<16)|439: a=0x7fff0a5efef30023ULL; b=0x00e0a6c6003675e6ULL; part=FirstRobe::Torso; break;
    case (156u<<16)|106: a=0x7fff09f5fecf0013ULL; b=0x003599e20079039bULL; part=FirstRobe::Torso; break;
    case (1060u<<16)|638: a=0x7fff0b76ff06ff3fULL; b=0x00d98ed600a5076dULL; part=FirstRobe::Torso; break;
    case (125u<<16)|178: a=0x7fff0b91feeb0059ULL; b=0xff0d5aaa00b41bb8ULL; part=FirstRobe::Torso; break;
    case (290u<<16)|430: a=0x7fff068cffac03c7ULL; b=0x009dabf1ff3be867ULL; part=FirstRobe::LeftArm; break;
    case (177u<<16)|250: a=0x7fff0842008302ffULL; b=0xff0d49920046e44bULL; part=FirstRobe::LeftArm; break;
    case (70u<<16)|66: a=0x7fff07e3fff502f5ULL; b=0x007123d500762822ULL; part=FirstRobe::LeftArm; break;
    default:return FirstRobe::None;
  }
  auto m=mesh(d,n);
  return m && m->signature[0]==a && m->signature[1]==b ? part : FirstRobe::None;
}

// Use the same rigid translation for the displayed insert and contact edge.
// Keep the insert clear of the curled fingers throughout extension.
static XMVECTOR insertSlide(int side,float extension){
  // Tip minus heel in the packed insert. Leave the heel inside the guide.
  auto travel=side==0?vec(180.f,-56.f,-232.f):vec(-183.f,-55.f,-229.f);
  return travel*(.94f*std::clamp(extension,0.f,1.f)/2048.f);
}
static bool bindBlade(Dev* d,UINT count,int side,ComPtr<IDirect3DVertexBuffer9>& original,UINT &offset,UINT &stride){
  const auto *m=mesh(d,count);
  if(!m || m->bladeSide!=side)return false;
  bladePresent(side);
  float extension=bladeExtension[side];
  if(extension<.001f || FAILED(d->GetStreamSource(0,&original,&offset,&stride)))return false;
  auto size=UINT(m->nativeVertices.size());
  if(!m->bladeBuffer && FAILED(d->CreateVertexBuffer(size,D3DUSAGE_WRITEONLY|D3DUSAGE_DYNAMIC,
               0,D3DPOOL_DEFAULT,&m->bladeBuffer,nullptr)))return false;
  if(extension!=m->lastExtension){
    BYTE *dst=nullptr;
    if(FAILED(m->bladeBuffer->Lock(0,size,(void**)&dst,D3DLOCK_DISCARD)))return false;
    memcpy(dst,m->nativeVertices.data(),size);
    // Translate all vertices by the same packed delta. No stretching
    // along the rail and no per-vertex rounding differences.
    auto slide=insertSlide(side,extension)*2048.f;
    int delta[3];
    for(int i=0;i<3;i++)delta[i]=int(lroundf(XMVectorGetByIndex(slide,i)));
    for(auto idx:m->insertVertices){
      short packed[3];
      BYTE *v=dst+stride*idx+m->positionOffset;
      memcpy(packed,v,6);
      for(int i=0;i<3;i++)packed[i]=short(packed[i]+delta[i]);
      memcpy(v,packed,6);
    }
    if(FAILED(m->bladeBuffer->Unlock()))return false;
    m->lastExtension=extension;
  }
  bool bound=SUCCEEDED(d->SetStreamSource(0,m->bladeBuffer.Get(),0,stride));
  if(simulationSession && bound && extension>.99f){
    static bool seen[2]{};
    if(!seen[side]){seen[side]=true;note("rigid insert side=%d vertices=%u",side,unsigned(m->insertVertices.size()));}
  }
  return bound;
}
// Rigid bracers use forearm-local palettes with no weighted root at
// register zero. Identify the rest mesh and use an occupied palette entry.
static int bracer(Dev* d,UINT count,int &locationBone){
  if(count<60 || count>1000)return -1;
  const auto *m=mesh(d,count);
  if(!m)return -1;
  if(m->bracerSide!=-2){locationBone=m->locationBone;return m->bracerSide;}
  m->bracerSide=-1;
  int side=-1;
  for(unsigned i=0;i<bones;i++){
    auto &p=m->centre[i];
    if(!p.w)continue;
    const int current=p.x>0?0:1;
    if(fabsf(p.x)<.245f || fabsf(p.x)>.51f || fabsf(p.y)>.17f ||
       p.z<.95f || p.z>1.21f || (side>=0 && side!=current))return -1;
    side=current;
  }
  if(side>=0)for(unsigned i=0;i<bones;i++)if(m->centre[i].w){locationBone=i;break;}
  m->locationBone=locationBone;m->bracerSide=side;
  return side;
}
static XMVECTOR lean;
static poseLimits::SupportPlane supportDepth[2];
static XMMATRIX bodyTurn;
static bool bodyReady=false;
static float neckClearance=0;
static HandSample visualHands[2];
static void updateBody(bool reset,float seconds){
  auto head=(point(eyes[0].pose.position)+point(eyes[1].pose.position))*.5f;
  auto measured=XMVector3TransformNormal(head-point(origin),XMMatrixRotationY(-originYaw));
  lean=reset?measured:heldPose::position(lean,measured,.006f,.025f,seconds);
  auto q=eyes[0].pose.orientation;
  // FRIK 0.80.2 Skeleton::setBodyPosture uses neck pitch for clearance.
  // Use the AC2 bind-space collar depth, with no filter lag or camera shift.
  float down=std::clamp(2.f*(q.y*q.z-q.w*q.x),0.f,1.f);
  float bend=std::clamp((down-.24f)/.68f,0.f,1.f);
  float clearance=.111f*bend*bend*(3.f-2.f*bend);
  neckClearance=reset?clearance:neckClearance+(clearance-neckClearance)*heldPose::weight(fabsf(clearance-neckClearance),.002f,.015f,seconds);
  float hx=2.f*(q.w*q.y+q.x*q.z),hz=1.f-2.f*(q.y*q.y+q.x*q.x);
  float yaw=atan2f(hx,hz)-originYaw;
  // Keep the visible hips and shoulders centred under the headset.
  static float heading=0;static ULONGLONG last=0;
  auto now=GetTickCount64();
  if(bodyReady && hx*hx+hz*hz<.02f)yaw=heading;
  if(reset){heading=yaw;bodyReady=true;}
  else{
    float delta=remainderf(yaw-heading,XM_2PI);
    float gain=1.f-expf(-float(now-last)*.001f*(12.f+std::min(30.f,fabsf(delta)*36.f)));
    if(fabsf(delta)>.012f)heading+=gain*(delta-copysignf(.012f,delta));
  }
  last=now;bodyTurn=XMMatrixRotationY(heading);
}
struct Arm {
  bool valid=false;
  XMMATRIX weapon,rail,upper,lower,bend,hand,finger[5][3];
};
// Bind-pose finger segment centres measured from the native weighted vertices.
static constexpr XMFLOAT3 digits[5][3]={
  {{.421f,-.062f,.927f},{.418f,-.080f,.914f},{.416f,-.102f,.905f}},
  {{.474f,-.043f,.878f},{.477f,-.050f,.856f},{.475f,-.055f,.831f}},
  {{.478f,-.014f,.867f},{.481f,-.014f,.844f},{.477f,-.013f,.817f}},
  {{.473f,.013f,.872f},{.472f,.017f,.851f},{.469f,.022f,.824f}},
  {{.467f,.039f,.884f},{.468f,.046f,.868f},{.462f,.052f,.849f}}};
static XMVECTOR bindDigit(int d,int j,float sign){auto p=digits[d][j];return vec(sign*p.x,p.y,p.z);}
static bool good(const HandSample& h,int j){return h.jointsActive && (h.joints[j].locationFlags&XR_SPACE_LOCATION_POSITION_VALID_BIT);}
static XMMATRIX restFrame(){
  return XMMATRIX(vec(-1,0,0),vec(0,0,1),vec(0,1,0),XMVectorSet(0,0,0,1))*bodyTurn;
}
static XMMATRIX shoulderFrame(){
  return around(vec(0,.06f,1.46f),lean+XMVector3TransformNormal(vec(0,-.16f,.16f+neckClearance),bodyTurn),restFrame());
}
#include "legs.inc"
static XMVECTOR wristNoise[2],wristAdjustment[2];
static bool wristReady[2]{};
static XMVECTOR heldRotation[2];
static int heldSource[2]{};
static Arm solve(int side, XMVECTOR correction, XMVECTOR &palm){
  const auto &h=visualHands[side];Arm arm{};
  bool fingers=!heldSource[side] && good(h,XR_HAND_JOINT_WRIST_EXT) && good(h,XR_HAND_JOINT_MIDDLE_PROXIMAL_EXT) && good(h,XR_HAND_JOINT_INDEX_PROXIMAL_EXT) && good(h,XR_HAND_JOINT_LITTLE_PROXIMAL_EXT);
  bool controller=(h.grip.locationFlags&3)==3;
  // A runtime may synthesize bent joints around a physical controller.
  // An open controller hand uses the native bind pose; optical hands retain
  // per-joint tracking when identified or when no controller pose is present.
  fingers=fingers && (!controller || h.opticalJoints);
  bool skeleton=fingers && !controller;
  if(!controller && !skeleton)return arm;
  float sign=side==0?1.f:-1.f;
  auto level=XMMatrixRotationY(-originYaw);
  auto local=[&](XrVector3f p){return XMVector3TransformNormal(point(p)-point(origin),level);};
  auto joint=[&](int j){return local(h.joints[j].pose.position);};
  auto bs=vec(sign*.18f,.06f,1.46f),be=vec(sign*.28f,.052f,1.214f),bw=vec(sign*.42f,0,1.f);
  auto shoulder=XMVectorSetW(XMVector3TransformCoord(bs,shoulderFrame()),0.f);
  XMVECTOR wrist,forward,up;
  if(skeleton){
    wrist=joint(XR_HAND_JOINT_WRIST_EXT);forward=joint(XR_HAND_JOINT_MIDDLE_PROXIMAL_EXT)-wrist;
    up=joint(XR_HAND_JOINT_INDEX_PROXIMAL_EXT)-joint(XR_HAND_JOINT_LITTLE_PROXIMAL_EXT);
  }else{
    auto orientation=heldRotation[side];
    auto rot=XMMatrixRotationQuaternion(orientation)*level;
    forward=XMVector3TransformNormal(vec(0,0,-1),rot);up=rot.r[1];
    wrist=local(h.grip.pose.position)-forward*.065f;
  }
  if(length(forward)<.001f || length(XMVector3Cross(forward,up))<.00001f)return arm;

  wrist+=correction+wristAdjustment[side];
  if(usingClimbPose() && !climbHeld(side)){
    // Keep the reaching hand on the player's side of the conservative reach limit.
    float projection=-XMVectorGetZ(unit(forward))*.155f;
    float front=XMVectorGetZ(lean)-supportDepth[1-side].limit(GetTickCount64(),projection);
    wrist=XMVectorSetZ(wrist,std::max(front,XMVectorGetZ(wrist)));
  }
  if(length(wrist-shoulder)<.01f)return arm;
  auto dir=unit(wrist-shoulder);
  float l1=length(be-bs),l2=length(bw-be),d=std::clamp(length(wrist-shoulder),.065f,l1+l2-.0001f);
  auto reachable=shoulder+dir*d;
  palm=reachable+unit(forward)*.075f;
  auto pole=XMVector3TransformNormal(vec(-sign*.65f,-.8f,.18f),bodyTurn);
  pole-=dir*XMVector3Dot(dir,pole);
  if(length(pole)<.001f)pole=XMVector3Orthogonal(dir);
  float x=(d*d+l1*l1-l2*l2)/(2*d);
  auto elbow=shoulder+dir*x+unit(pole)*sqrtf(std::max(0.f,l1*l1-x*x));
  // Carry the native bind frame through the shoulder and elbow. Neither
  // sleeve inherits controller roll or stretches to meet an unreachable pose.
  auto rest=restFrame();
  auto upper=rest*swing(XMVector3TransformNormal(be-bs,rest),elbow-shoulder);
  auto flex=swing(XMVector3TransformNormal(bw-be,upper),reachable-elbow);
  auto half=XMMatrixRotationQuaternion(XMQuaternionSlerp(XMQuaternionIdentity(),XMQuaternionRotationMatrix(flex),.5f));
  arm.upper=around(bs,shoulder,upper);
  arm.bend=around(be,elbow,upper*half);
  arm.lower=around(be,elbow,upper*flex);
  auto originalForward=vec(.30f*sign,-.06f,-.95f);
  auto rot=XMMatrixTranspose(basis(originalForward,vec(0,-1,0)))*basis(forward,up);
  // Map two orthonormal frames. The rail follows wrist roll around the
  // elbow-to-wrist axis without inheriting the sleeve's axial stretch.
  auto bindAxis=unit(bw-be),forearmAxis=unit(reachable-elbow);
  auto wristUp=XMVector3TransformNormal(vec(0,-1,0),rot);
  auto wristAxis=XMVector3TransformNormal(bindAxis,rot);
  wristUp=XMVector3TransformNormal(wristUp,swing(wristAxis,forearmAxis));
  auto railRotation=XMMatrixTranspose(basis(bindAxis,vec(0,-1,0)))*basis(forearmAxis,wristUp);
  arm.rail=around(bw,reachable,railRotation);
  arm.hand=around(bw,reachable,rot);
  // The pistol housing spans the sleeve and palm. Use its wrist pivot and
  // forearm roll across this seam, including the frames around release.
  // The rail maps the elbow and wrist onto the same two solved IK joints.
  if(side==0 && wristPistolEquipped()){
    arm.lower=arm.rail;
    arm.hand=arm.rail;
    rot=railRotation;
  }
  // Derive the grip from the same bind-space knuckles as the visible hand.
  // The axis runs from the little finger toward the index finger.
  auto knuckle=[&](int i){return XMVector3TransformCoord(bindDigit(i,0,sign),arm.hand);};
  auto knuckles=(knuckle(1)+knuckle(2)+knuckle(3)+knuckle(4))*.25f;
  auto axis=unit(knuckle(1)-knuckle(4));
  auto inward=XMVector3TransformNormal(vec(-sign,0,0),rot);
  auto centre=knuckles+inward*.024f-unit(forward)*.016f;
  auto right=unit(XMVector3Cross(unit(forward),axis));
  arm.weapon=XMMATRIX(right,XMVector3Cross(axis,right),axis,XMVectorSetW(centre,1));
  static constexpr int first[]={XR_HAND_JOINT_THUMB_METACARPAL_EXT,XR_HAND_JOINT_INDEX_PROXIMAL_EXT,XR_HAND_JOINT_MIDDLE_PROXIMAL_EXT,XR_HAND_JOINT_RING_PROXIMAL_EXT,XR_HAND_JOINT_LITTLE_PROXIMAL_EXT};
  for(int f=0;f<5;f++){
    XMMATRIX chain=arm.hand;
    for(int j=0;j<3;j++){
      auto centre=bindDigit(f,j,sign);
      auto step=j<2?bindDigit(f,j+1,sign)-centre:centre-bindDigit(f,j-1,sign);
      auto pivot=centre-step*.5f;
      if(fingers && codexSupportingHand()!=side && !fistClosed(side) && !grabbingCharacter(side) && good(h,first[f]+j) && good(h,first[f]+j+1)){
        auto a=joint(first[f]+j),b=joint(first[f]+j+1);
        if(length(b-a)>.001f){
          auto pivotView=XMVector3TransformCoord(pivot,chain);
          chain*=around(pivotView,pivotView,swing(XMVector3TransformNormal(step,chain),b-a));
        }
      }else{
        float curl=f==1?h.trigger:(f==0?h.squeeze*.45f:h.squeeze);
        curl=std::clamp((curl-.08f)/.92f,0.f,1.f);
        if(fistClosed(side) || grabbingCharacter(side) || climbHeld(side))curl=std::max(curl,f==0?.52f:.94f);
        if(codexSupportingHand()==side)curl=std::max(curl,f==0?.35f:(f==1?.52f:.68f));
        if(swordHand==side || itemHand==side)curl=std::max(curl,f==0?.55f:.86f);
        chain=around(pivot,pivot,XMMatrixRotationAxis(vec(0,sign,0),curl*(j==0?.85f:1.f)))*chain;
      }
      arm.finger[f][j]=chain;
    }
  }
  arm.valid=true;return arm;
}
static Arm arms[2];
// Mesh rendering may bridge a momentary tracking gap. Inputs, collision and
// weapon contacts continue to use the live solve above.
static Arm lastVisibleArm[2];
static ULONGLONG lastVisibleAt[2]{};
static bool useLastVisible[2]{};
static const Arm& visualArm(int side){
  return useLastVisible[side]?lastVisibleArm[side]:arms[side];
}
static void finishVisualFrame(){
  const auto now=GetTickCount64();
  for(int side=0;side<2;side++){
    if(arms[side].valid){
      lastVisibleArm[side]=arms[side];
      lastVisibleAt[side]=now;
    }
    useLastVisible[side]=!arms[side].valid && lastVisibleAt[side] && now-lastVisibleAt[side]<=150;
  }
}
// Sweep between the last displayed palms and the requested tracked poses.
static bool havePalms=false;
static XMVECTOR lastPalms[2];
struct Edge {XMVECTOR start,end;};
static Edge leftGunSight(){
  auto &rail=arms[0].rail;
  auto rear=XMVector3TransformCoord(vec(.303f,.032f,1.090f),rail);
  auto front=XMVector3TransformCoord(vec(.391f,.004f,.977f),rail);
  return {front,front+unit(front-rear)*18.f};
}
static float swordTip=26950.f/32767.f;
static int meleeKind(int side){
  if(swordHand==side)return shortSword?3:1;
  return bladeExtension[side]>=.8f?2:0;
}
static bool meleeDrawn(){return meleeKind(0) || meleeKind(1);}
static bool strikingHand(int side){return meleeKind(side) || fistClosed(side);}
static bool trackingMelee(){return meleeDrawn() || fistClosed(0) || fistClosed(1);}
static bool weaponEdge(int side,Edge &edge){
  if(swordHand==side){
    edge={XMVector3TransformCoord(vec(0,0,.05f),arms[side].weapon),XMVector3TransformCoord(vec(0,0,swordTip),arms[side].weapon)};
    return true;
  }
  if(bladeExtension[side]<.8f)return false;
  float sign=side==0?1.f:-1.f;
  auto root=vec(sign*.303f,.032f,1.090f),tip=vec(sign*.391f,.004f,.977f);
  auto slide=insertSlide(side,bladeExtension[side]);
  edge={XMVector3TransformCoord(root+slide,arms[side].rail),
        XMVector3TransformCoord(tip+slide,arms[side].rail)};
  return true;
}
static float dot3(XMVECTOR a,XMVECTOR b){return XMVectorGetX(XMVector3Dot(a,b));}
// Sample the entire displayed edge between consecutive poses. Discard the
// history on a draw, tracking discontinuity or change of held item.
struct ContactSweep {
  Edge previous{};
  Edge samples[17];
  bool moving=false;
  int count=0,kind=0;
  float speed=0;
  ULONGLONG time=0;
};
static ContactSweep contacts[2];
struct FistMotion {
  float speed=0;
  XMVECTOR previous{},from{},to{};
  ULONGLONG stamp=0;
  bool moving=false,extended=false;
  float nearest=0;
};
static FistMotion fists[2];
static SwingFeedback swings[2];
static void sampleFist(int i,bool active){
  auto &m=fists[i];auto now=GetTickCount64();
  if(!active || !fistClosed(i) || !arms[i].valid || (hands[i].grip.locationFlags&3)!=3){m={};return;}
  auto p=XMVector3TransformCoord(bindDigit(2,0,i? -1.f:1.f),arms[i].hand);
  auto dt=now-m.stamp;
  float travel=length(p-m.previous);
  m.moving=m.stamp && dt>=4 && dt<=110 && travel<.48f && travel>float(dt)*.00095f;
  m.speed=m.moving?travel*1000.f/float(dt):0.f;
  auto shoulder=XMVector3TransformCoord(vec(i?-.18f:.18f,.06f,1.46f),shoulderFrame());
  float reach=length(p-shoulder);
  if(!m.stamp || dt>110 || travel>=.48f){m.nearest=reach;m.extended=false;}
  float change=reach-m.nearest;
  if(!m.extended && m.moving && change>.045f){
    requestNativePunch(i);
    m.extended=true;
    m.nearest=reach;
  }else if(m.extended){
    m.nearest=std::max(m.nearest,reach);
    if(m.nearest-reach>.045f){m.extended=false;m.nearest=reach;}
  }else m.nearest=std::min(m.nearest,reach);
  if(swings[i].update(m.speed,now))
    contactPulse(i,.28f,22,"fist-swing");
  m.from=m.previous;m.to=m.previous=p;m.stamp=now;
}
static void sampleContact(int side,bool active){
  sampleFist(side,active);
  auto &s=contacts[side];
  Edge current;
  s.moving=false;s.speed=0;
  if(!active || !arms[side].valid || (hands[side].grip.locationFlags&3)!=3 ||
     !weaponEdge(side,current)){s.count=0;return;}
  int kind=meleeKind(side);
  auto now=GetTickCount64();
  if(s.count && s.kind==kind && now-s.time<100){
    auto before=s.samples[s.count-1];
    s.previous=before;
    float distance=std::max(length(current.start-before.start),length(current.end-before.end));
    if(!std::isfinite(distance)){s.count=0;return;}
    s.moving=distance>.002f && distance<.96f;
    if(s.moving && now>s.time)s.speed=distance*1000.f/float(now-s.time);
    s.count=distance<.96f?std::max(1,int(ceilf(distance/.06f))):1;
    for(int i=0;i<s.count;i++){
      float t=float(i+1)/s.count;
      s.samples[i]={XMVectorLerp(before.start,current.start,t),XMVectorLerp(before.end,current.end,t)};
    }
  }else{s.count=1;s.samples[0]=current;}
  if(swings[side].update(s.speed,now))contactPulse(side,.34f,24,
    kind==1?"sword-swing":kind==3?"short-swing":"blade-swing");
  s.time=now;s.kind=kind;
}
#include "contact.inc"
static XMVECTOR edgeGap(const Edge &a,const Edge &b){
  auto u=a.end-a.start,v=b.end-b.start,r=a.start-b.start;
  float aa=dot3(u,u),bb=dot3(v,v),ab=dot3(u,v),ar=dot3(u,r),br=dot3(v,r);
  float denom=aa*bb-ab*ab;
  float s=denom>1e-9f?std::clamp((ab*br-bb*ar)/denom,0.f,1.f):0;
  float t=std::clamp((ab*s+br)/bb,0.f,1.f);
  s=std::clamp((ab*t-ar)/aa,0.f,1.f);
  return b.start+v*t-a.start-u*s;
}
static Edge priorEdge[2];
static bool hadEdges;
static XMVECTOR weaponSeparation(){
  Edge edges[2];
  if(!weaponEdge(0,edges[0]) || !weaponEdge(1,edges[1])){hadEdges=false;return XMVectorZero();}
  XMVECTOR push=XMVectorZero();
  auto current=edgeGap(edges[0],edges[1]);
  bool sweep=hadEdges && havePalms;
  int steps=1;
  if(sweep){
    float travel=0;
    for(int side=0;side<2;side++)travel+=std::max(length(edges[side].start-priorEdge[side].start),length(edges[side].end-priorEdge[side].end));
    steps=std::clamp(int(ceilf(travel/.012f)),1,48);
  }
  for(int n=1;n<=steps;n++){
    Edge at[2];float t=float(n)/steps;
    for(int side=0;side<2;side++)at[side]=sweep?Edge{XMVectorLerp(priorEdge[side].start,edges[side].start,t),XMVectorLerp(priorEdge[side].end,edges[side].end,t)}:edges[side];
    auto gap=edgeGap(at[0],at[1]);float distance=length(gap);
    if(distance>=.020f)continue;
    auto normal=distance>.0001f?unit(gap):unit(lastPalms[1]-lastPalms[0]);
    if(length(normal)<.5f)normal=vec(1,0,0);
    push=normal*std::clamp(.020f-dot3(current,normal),0.f,.25f);
    break;
  }
  hadEdges=true;priorEdge[0]=edges[0];priorEdge[1]=edges[1];
  return push;
}
static void frame(float floorHeight){
  static ULONGLONG previousFrame=0;
  const auto now=GetTickCount64();
  bool reset=!bodyReady || now-previousFrame>300;
  float seconds=std::min(.3f,float(now-previousFrame)*.001f);
  previousFrame=now;
  if(reset)lastVisibleAt[0]=lastVisibleAt[1]=0;
  updateBody(reset,seconds);
  // Suppress millimetre-scale controller jitter once per frame. Never smooth
  // the headset, large hand motion or the second IK solve for the same pose.
  for(int i=0;i<2;i++){
    auto &h=hands[i];auto p=point(h.grip.pose.position);
    // Keep the held hand and its edge on one controller pose even if
    // optical joints flicker. Free hands and climbing retain their own IK.
    bool tracked=(h.grip.locationFlags&3)==3;
    int source=(!tracked || usingClimbPose())?0:
        swordHand==i?(shortSword?3:1):itemHand==i?4:bladeExtension[i]>0?2:0;
    bool continuous=!reset && source==heldSource[i] && wristReady[i];
    heldSource[i]=source;
    auto previous=visualHands[i];
    visualHands[i]=h;
    if(!reset && h.jointsActive && previous.jointsActive){
      for(unsigned j=0;j<XR_HAND_JOINT_COUNT_EXT;j++){
        if(!good(h,j) || !good(previous,j))continue;
        auto filtered=heldPose::position(point(previous.joints[j].pose.position),point(h.joints[j].pose.position),.003f,.015f,seconds);
        auto &pos=visualHands[i].joints[j].pose.position;
        pos={XMVectorGetX(filtered),XMVectorGetY(filtered),XMVectorGetZ(filtered)};
      }
    }
    if(tracked){
      auto q=h.grip.pose.orientation;
      auto raw=XMQuaternionNormalize(XMVectorSet(q.x,q.y,q.z,q.w));
      heldRotation[i]=continuous?heldPose::steady(heldRotation[i],raw,seconds):raw;
    }
    bool valid=tracked;
    wristAdjustment[i]=XMVectorZero();
    if(valid && continuous){
      auto delta=p-wristNoise[i];
      float scale=heldPose::weight(length(delta),.006f,.025f,seconds);
      wristAdjustment[i]=XMVector3TransformNormal(delta*(scale-1.f),XMMatrixRotationY(-originYaw));
      wristNoise[i]+=delta*scale;
    }else wristNoise[i]=p;
    wristReady[i]=valid;
  }
  floorY=floorHeight;
  XMVECTOR target[2]{};
  for(int side=0;side<2;++side)
    arms[side]=solve(side,XMVectorZero(),target[side]);
  XMVECTOR floorCorrection[2]={XMVectorZero(),XMVectorZero()};
  for(int side=0;side<2;side++){
    Edge edge;
    if(arms[side].valid && weaponEdge(side,edge)){
      float low=std::min(XMVectorGetY(edge.start),XMVectorGetY(edge.end));
      if(low<floorHeight+.012f){
        floorCorrection[side]=vec(0,floorHeight+.012f-low,0);
        arms[side]=solve(side,floorCorrection[side],target[side]);
      }
    }
  }
  if(!arms[0].valid || !arms[1].valid){havePalms=false;hadEdges=false;return;}
  constexpr float separation=.09f;
  auto delta=target[1]-target[0];
  auto start=havePalms?lastPalms[1]-lastPalms[0]:delta;
  auto motion=delta-start;
  auto dot=[](XMVECTOR a,XMVECTOR b){return XMVectorGetX(XMVector3Dot(a,b));};
  float speed=dot(motion,motion), toward=dot(start,motion);
  float disc=toward*toward-speed*(dot(start,start)-separation*separation);
  XMVECTOR correction=XMVectorZero();
  if(havePalms && speed>1.e-9f && speed<.09f && toward<0 && disc>=0){
    float t=(-toward-sqrtf(disc))/speed;
    if(t>=-.01f && t<=1.f){
      auto normal=unit(start+motion*std::max(0.f,t));
      correction=normal*std::max(0.f,separation-dot(delta,normal));
    }
  }
  auto weaponPush=weaponSeparation();correction+=weaponPush;
  auto resolved=delta+correction;
  if(length(resolved)<separation){
    auto normal=length(resolved)>.0001f?unit(resolved):vec(1,0,0);
    correction+=normal*(separation-length(resolved));
  }
  lastPalms[0]=target[0];lastPalms[1]=target[1];
  if(length(correction)>.00001f){
    arms[0]=solve(0,floorCorrection[0]-correction*.5f,lastPalms[0]);
    arms[1]=solve(1,floorCorrection[1]+correction*.5f,lastPalms[1]);
    static ULONGLONG lastReport=0;
    if(simulationSession && GetTickCount64()-lastReport>1000){
      note("palm contact requested=%.3f resolved=%.3f",length(delta),length(lastPalms[1]-lastPalms[0]));
      lastReport=GetTickCount64();
    }
  }
  static bool crossing=false;
  bool crossed=hadEdges && length(weaponPush)>.0001f;
  if(crossed && !crossing && !codexOpen() && !chestWheelOpen()){
    for(int i=0;i<2;i++)contactPulse(i,.32f,26,"crossing");
  }
  crossing=crossed;
  if(crossed){
    weaponEdge(0,priorEdge[0]);weaponEdge(1,priorEdge[1]);
    static ULONGLONG logged;
    if(simulationSession && GetTickCount64()-logged>450){logged=GetTickCount64();note("weapon contact correction=%.3f",length(weaponPush));}
  }
  havePalms=arms[0].valid && arms[1].valid;
}
static const XMMATRIX* transform(const XMFLOAT4 &p){
  float x=fabsf(p.x);
  if(!p.w || x<.16f || x>.56f || p.z<.79f || p.z>1.51f || fabsf(p.y)>.16f)return nullptr;
  float nearestX=.18f+.24f*std::clamp((1.46f-p.z)/.46f,0.f,1.f);
  if(x<nearestX-.085f || x>nearestX+.105f)return nullptr;
  int side=p.x>0?0:1; const Arm &a=visualArm(side);if(!a.valid)return nullptr;
  if(p.z<.948f && x>.39f){
    float best=.034f*.034f;const XMMATRIX* selected=&a.hand;
    for(int f=0;f<5;f++)for(int j=0;j<3;j++){
      auto c=digits[f][j];float dx=x-c.x,dy=p.y-c.y,dz=p.z-c.z;
      float ds=dx*dx+dy*dy+dz*dz;if(ds<best){best=ds;selected=&a.finger[f][j];}
    }
    return selected;
  }
  if(p.z<=1.023f && x>.37f)return &a.hand;
  return p.z<1.18f?&a.lower:&a.upper;
}
// Shift the native hook as a unit, tapering the forearm into the elbow.
static bool adjustLedgeGrip(Dev *d,const BindMesh &mesh,int reg,const XMMATRIX &view,Palette &saved,int bracer,XMVECTOR forward){
  if(reg<0 || reg+int(bones*3)>256 ||
     FAILED(d->GetVertexShaderConstantF(reg,&saved.row[0].x,bones*3)))return false;
  auto inverse=XMMatrixInverse(nullptr,view);
  // Measured on the Tuscany stone lip. Work in the actor's horizontal
  // frame so turning the headset cannot move a planted palm.
  auto flat=XMVectorSetW(XMVectorSetY(forward,0),0);
  auto delta=length(flat)>.5f ? vec(0,.018f,0)-unit(flat)*.039f : XMVectorZero();
  auto localDelta=XMVector3TransformNormal(delta,inverse);
  Palette out=saved;
  bool changed=false;
  for(unsigned i=0;i<bones;i++){
    auto &c=mesh.centre[i];
    if(!c.w || (bracer<0 && !transform(c)))continue;
    int side=bracer>=0?bracer:(c.x>0?0:1);
    if(climbHeld(side)){
      float weight=poseLimits::gripWeight(c.z,bracer>=0);
      if(weight>0){
        auto offset=localDelta*weight;
        out.row[i*3].w+=XMVectorGetX(offset);
        out.row[i*3+1].w+=XMVectorGetY(offset);
        out.row[i*3+2].w+=XMVectorGetZ(offset);
        changed=true;
      }
      continue;
    }
    // While one hand is supporting Ezio let the other reach the next hold.
    // With both released retain AC2's native resting hang.
    if(!climbHeld(side) && climbHeld(1-side) && visualArm(side).valid){
      auto tracked=bracer>=0?&visualArm(side).rail:transform(c);
      if(tracked){
        auto rows=XMMatrixTranspose(*tracked*inverse);
        for(int j=0;j<3;j++)XMStoreFloat4(&out.row[3*i+j],rows.r[j]);
        changed=true;continue;
      }
    }
  }
  return changed && SUCCEEDED(d->SetVertexShaderConstantF(reg,&out.row[0].x,bones*3));
}
// Preserve the cloth's native edge lengths through a bent elbow. Work in
// posed coordinates and return corrections to bind space, retaining native
// weights, normals, UVs and the original game buffer.
static bool sleeveDraw(UINT n){
  return (n==84 && triangleCount==130) || (n==173 && triangleCount==241);
}
static bool bindSleeve(Dev *d,UINT n,int reg,ComPtr<IDirect3DVertexBuffer9>& original,UINT &offset,UINT &stride){
  if(!sleeveDraw(n) || reg<0 || reg+int(bones*3)>256)return false;
  auto m=mesh(d,n);
  if(!m || m->nativeVertices.empty() || !loadSurface(d,*m) ||
     FAILED(d->GetStreamSource(0,&original,&offset,&stride)) || m->nativeVertices.size()!=n*stride)return false;
  const auto &surface=m->surface;
  Palette palette;
  if(FAILED(d->GetVertexShaderConstantF(reg,&palette.row[0].x,bones*3)))return false;
  XMVECTOR rest[173],posed[173],initial[173];
  XMMATRIX inverse[173];
  for(UINT i=0;i<n;i++){
    auto &v=surface.points[i];
    rest[i]=vec(v.p[0],v.p[1],v.p[2])/2048.f;
    XMVECTOR rows[3]={XMVectorZero(),XMVectorZero(),XMVectorZero()};
    for(int j=0;j<4;j++)if(v.weight[j]){
      if(v.index[j]>=bones)return false;
      for(int k=0;k<3;k++)rows[k]+=XMLoadFloat4(&palette.row[v.index[j]*3+k])*(v.weight[j]/255.f);
    }
    auto skin=XMMatrixTranspose(XMMATRIX(rows[0],rows[1],rows[2],XMVectorSet(0,0,0,1)));
    XMVECTOR det;inverse[i]=XMMatrixInverse(&det,skin);
    if(!(fabsf(XMVectorGetX(det))>.0005f))return false;
    posed[i]=initial[i]=XMVector3TransformCoord(rest[i],skin);
  }
  auto &edges=m->seams;
  if(edges.empty()){
    for(UINT i=0;i<n;i++)for(UINT j=0;j<i;j++)
      if(length(rest[i]-rest[j])<.0006f)edges.push_back({WORD(i),WORD(j)});
  }
  auto &ix=surface.indices;
  for(int pass=0;pass<9;pass++){
    for(size_t j=0;j<ix.size();j++){
      auto a=ix[j],b=ix[j%3==2?j-2:j+1];
      float limit=length(rest[a]-rest[b])*1.06f+.0005f;
      auto delta=posed[b]-posed[a];float distance=length(delta);
      if(distance<=limit)continue;
      auto correction=delta*(.5f*(1.f-limit/distance));
      posed[a]+=correction;posed[b]-=correction;
    }
    for(auto pair:edges)posed[pair.first]=posed[pair.second]=(posed[pair.first]+posed[pair.second])*.5f;
  }
  auto size=UINT(m->nativeVertices.size());
  if(!m->sleeveBuffer && FAILED(d->CreateVertexBuffer(size,D3DUSAGE_DYNAMIC|D3DUSAGE_WRITEONLY,0,D3DPOOL_DEFAULT,&m->sleeveBuffer,nullptr)))return false;
  BYTE *dst=nullptr;
  if(FAILED(m->sleeveBuffer->Lock(0,size,(void**)&dst,D3DLOCK_DISCARD)))return false;
  memcpy(dst,m->nativeVertices.data(),size);
  for(UINT i=0;i<n;i++){
    auto delta=XMVector3TransformNormal(posed[i]-initial[i],inverse[i]);
    if(!(length(delta)<.20f))continue;
    auto p=(rest[i]+delta)*2048.f;
    short packed[3];
    for(int j=0;j<3;j++)packed[j]=short(lroundf(XMVectorGetByIndex(p,j)));
    memcpy(dst+i*stride+m->positionOffset,packed,6);
  }
  if(FAILED(m->sleeveBuffer->Unlock()))return false;
  if(simulationSession){
    static ULONGLONG last[2]{};
    if(GetTickCount64()-last[n==173]>2000){
      last[n==173]=GetTickCount64();float before=0,after=0;
      for(size_t j=0;j<ix.size();j++){
        auto a=ix[j],b=ix[j%3==2?j-2:j+1];float base=length(rest[a]-rest[b]);
        before=std::max(before,length(initial[a]-initial[b])-base);
        after=std::max(after,length(posed[a]-posed[b])-base);
      }
      note("sleeve %u excess mm before %.1f after %.1f",n,before*1000,after*1000);
    }
  }
  return SUCCEEDED(d->SetStreamSource(0,m->sleeveBuffer.Get(),0,stride));
}
// Young Ezio uses two combined garment palettes and a wrist-relative hand palette.
enum class EarlyPart {None, Face, Hands, Doublet, Trousers};
static EarlyPart earlyPart(UINT n,UINT t){
  if(n==598 && t==892)return EarlyPart::Hands;
  if(n==1298 && t==1576)return EarlyPart::Doublet;
  if(n==1594 && t==1631)return EarlyPart::Trousers;
  if((n==49 && t==69)||(n==54 && t==89)||(n==828 && t==1002)||(n==857 && t==1434))return EarlyPart::Face;
  return EarlyPart::None;
}
// AC2's first-robes hands are separate mesh draws. All hand vertices,
// including the root and unmapped knuckles, share the wrist transform at
// rest. Only digit bones acquire extra rotation during an actual curl.
static bool fitRobeHand(Dev* d,UINT n,int reg,const XMMATRIX &view,Palette &saved,int side){
  auto m=mesh(d,n);
  const auto &arm=visualArm(side);
  if(!m || !arm.valid || reg<0 || reg+int(bones*3)>256 ||
     FAILED(d->GetVertexShaderConstantF(reg,&saved.row[0].x,bones*3)))return false;
  auto inv=XMMatrixInverse(nullptr,view);
  auto result=saved;
  for(unsigned i=0;i<bones;i++){
    const auto &p=m->centre[i];if(!p.w)continue;
    auto pose=transform(p);
    if(!pose || pose==&arm.lower || pose==&arm.upper || pose==&arm.bend)pose=&arm.hand;
    auto rows=XMMatrixTranspose(*pose*inv);
    for(int j=0;j<3;j++)XMStoreFloat4(&result.row[3*i+j],rows.r[j]);
  }
  return SUCCEEDED(d->SetVertexShaderConstantF(reg,&result.row[0].x,bones*3));
}
static bool youngRig(Dev *d,UINT count,int reg,const XMMATRIX &view,Palette &saved,bool &hasArms,EarlyPart part){
  auto m=mesh(d,count);
  if(!m || reg<0 || reg+int(bones*3)>256)return false;
  const bool trousers=part==EarlyPart::Trousers, handsOnly=part==EarlyPart::Hands;
  if(trousers){
    if(!legs(d,count,reg,view,saved,true))return false;
  }else if(FAILED(d->GetVertexShaderConstantF(reg,&saved.row[0].x,bones*3)))return false;
  auto out=saved;
  if(trousers && FAILED(d->GetVertexShaderConstantF(reg,&out.row[0].x,bones*3)))return true;
  auto inv=XMMatrixInverse(nullptr,view);
  for(unsigned i=0;i<bones;i++){
    auto p=m->centre[i];if(!p.w)continue;
    if(trousers && p.z<=.88f)continue;
    // The civilian palm and digit centres are relative to a different origin.
    // Register the middle proximal joint at (+/-.478,-.014,.867).
    if(handsOnly){p.x-=.003f;p.y+=.060f;p.z+=.930f;}
    auto pose=shoulderFrame();
    if(auto joint=transform(p)){pose=*joint;hasArms=true;}
    else if(handsOnly || (fabsf(p.x)>.27f && p.z>.83f)){
      auto &arm=visualArm(p.x>0?0:1);
      if(arm.valid){pose=handsOnly?arm.hand:p.z<1.19f?arm.lower:arm.upper;hasArms=true;}
    }else if(p.z<.88f && fabsf(p.x)>.04f && legTime && GetTickCount64()-legTime<120)
      pose=legPose[p.x>0?0:1][p.z<.485f?0:1];
    if(handsOnly)pose=XMMatrixTranslation(-.003f,.060f,.930f)*pose;
    auto rows=XMMatrixTranspose(pose*inv);
    for(int j=0;j<3;j++)XMStoreFloat4(&out.row[3*i+j],rows.r[j]);
  }
  return SUCCEEDED(d->SetVertexShaderConstantF(reg,&out.row[0].x,bones*3)) || trousers;
}
static bool apply(Dev *d,UINT count,int reg,const XMMATRIX &viewWorld,Palette &saved,int bracerSide,bool &hasArms){

  const BindMesh *m=mesh(d,count);if(!m || reg<0 || reg+int(bones*3)>256)return false;
  if(FAILED(d->GetVertexShaderConstantF(reg,&saved.row[0].x,bones*3)))return false;
  Palette out=saved;bool changed=false;
  auto inv=XMMatrixInverse(nullptr,viewWorld);
  for(unsigned i=0;i<bones;i++){
    auto &p=m->centre[i];
    if(!p.w)continue;
    const XMMATRIX *transformToView=nullptr;
    if(bracerSide>=0 && visualArm(bracerSide).valid)transformToView=&visualArm(bracerSide).rail;
    else if((count==84 && triangleCount==130) || (count==173 && triangleCount==241)){
      const auto &arm=visualArm(count==173?0:1);
      if(arm.valid)transformToView=p.z<1.025f?&arm.hand:p.z<1.17f?&arm.lower:p.z<1.25f?&arm.bend:&arm.upper;
    }else if((count==469 && triangleCount==693) || (count==281 && triangleCount==415)){
      transformToView=transform(p);
#ifdef AC2VR_CONTACT_TRIAL
      if(!transformToView && contactPoseActive() && fabsf(p.x)>.14f){
        const auto &arm=visualArm(p.x>0?0:1);
        if(arm.valid)transformToView=p.z<1.025f?&arm.hand:p.z<1.22f?&arm.lower:&arm.upper;
      }
#endif
    }
    if(!transformToView)continue;
    hasArms=true;
    XMMATRIX rows=XMMatrixTranspose(*transformToView*inv);
    for(int j=0;j<3;j++)XMStoreFloat4(&out.row[i*3+j],rows.r[j]);
    changed=true;
  }
  return changed && SUCCEEDED(d->SetVertexShaderConstantF(reg,&out.row[0].x,bones*3));
}
}
