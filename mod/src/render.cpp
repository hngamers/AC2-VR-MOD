#include <array>
#include "bridge.h"
#include "gameplay_sword_combat.h"
extern "C" __declspec(dllexport) int __cdecl AC2VR_RegisterNpcHitV1(const npcHit::Provider* p){
  return npcHit::install(p);
}
#include "core/shaderinfo.h"
#include <DirectXMath.h>
#include <DirectXCollision.h>
#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <mutex>
#include <share.h>
#include <unordered_map>
#include <vector>
#include <wrl/client.h>
using namespace DirectX;
using Microsoft::WRL::ComPtr;
static FILE *logFile;
void note(const char *fmt, ...) {
  static std::mutex guard;
  std::lock_guard<std::mutex> lock(guard);
  if (!logFile)
    logFile = _fsopen("AC2 VR/logs/renderer.log", "a", _SH_DENYNO);
  if (!logFile)
    return;
  fprintf(logFile, "%lu pid=%lu ", GetTickCount(), GetCurrentProcessId());
  va_list args;
  va_start(args, fmt);
  vfprintf(logFile, fmt, args);
  va_end(args);
  fputc('\n', logFile);
  fflush(logFile);
}
extern "C" __declspec(dllexport) int __cdecl AC2VR_ReportNpcHitV1(const npcHit::Receipt* r){
  LARGE_INTEGER arrival{};QueryPerformanceCounter(&arrival);
  if(!r || r->size!=sizeof(npcHit::Receipt))return 0;
  const auto report=*r;
  npcHit::ContactStamp stamp{};
  const bool matched=npcHit::ledger.receive(report,&stamp);
  note("VR NPC %s actor=%llu frame=%llu hand=%u before=%d after=%d healthLossConfirmed=%d reacted=%u deathAnimationCompleted=%u ownerAfter=%llu token=%u observedMs=%llu arrivalQpc=%lld",
       matched?"result":"unmatched",report.actor,report.frame,report.hand,report.before,report.after,
       int(matched && report.lostHealth()),report.reacted,report.deathAnimationCompleted,report.ownerAfter,
       stamp.token,stamp.observedMs,arrival.QuadPart);
  return int(matched);
}
static HMODULE system9() {
  static HMODULE dll = []() {
    wchar_t path[MAX_PATH];
    GetSystemDirectoryW(path, MAX_PATH);
    wcscat_s(path, L"\\d3d9.dll");
    return LoadLibraryW(path);
  }();
  return dll;
}
using Dev = IDirect3DDevice9;
using Factory = IDirect3D9;
static Dev *primary;
static bool started, attempted, render;
static unsigned stereoDraws;
static UINT frameW, frameH;
static DWORD worldAnisotropy=1;
static bool extendedDevice=false;
static int displayOption(const wchar_t* name,int def){
  return int(GetPrivateProfileIntW(L"Display",name,def,L".\\AC2 VR\\camera.ini"));
}
static UINT desktopW,desktopH;
static ComPtr<IDirect3DSurface9> desktopBack,largeBack,largeDepth;
static bool onLargeTarget;
static ComPtr<IDirect3DTexture9> hudTexture;
static ComPtr<IDirect3DSurface9> hudSurface;
static bool hudWritten;
static ComPtr<IDirect3DSurface9> litTarget,cleanScene;
static bool litWritten,cleanReady,cleanComposited;
static unsigned litStart,litRank,bestRank;
static void drawBook(Dev*,bool);
namespace whiteRobes { static bool active(); }
static float sceneC=1.00001f,sceneZ=-.04f;
static void storeLitScene(Dev *d){
  if(!litWritten || !litTarget)return;
  litWritten=false;
  unsigned score=litRank+stereoDraws-litStart;
  litRank=0;
  if(simulationSession && stereoDraws>1000){
    static int traced=0;
    if(traced++<32)note("scene pass score=%u draws=%u output=%d",score,stereoDraws-litStart,litTarget.Get()==sceneOutput);
  }
  if(cleanReady && score<bestRank)return;
  if(!calibrating())drawBook(d,true);
  if(!cleanScene){
    D3DSURFACE_DESC desc{};litTarget->GetDesc(&desc);
    if(FAILED(d->CreateRenderTarget(desc.Width,desc.Height,desc.Format,D3DMULTISAMPLE_NONE,0,FALSE,&cleanScene,nullptr)))return;
  }
  cleanReady=SUCCEEDED(d->StretchRect(litTarget.Get(),nullptr,cleanScene.Get(),nullptr,D3DTEXF_NONE));
  if(cleanReady)bestRank=score;
}
static void copyLitScene(Dev *d){
  if(!cleanReady || cleanComposited || !sceneOutput)return;
  if(SUCCEEDED(d->StretchRect(cleanScene.Get(),nullptr,sceneOutput,nullptr,D3DTEXF_NONE))){
    cleanComposited=true;
    static bool seen=false;if(!seen){seen=true;note("clean stereo scene before desktop image effects");}
  }
}
static void freeBook();

static void releaseLargeTargets(){
  freeBook();
  hudSurface.Reset();hudTexture.Reset();hudWritten=false;
  litTarget.Reset();cleanScene.Reset();litWritten=cleanReady=cleanComposited=false;
  sceneOutput=nullptr;onLargeTarget=false;
  desktopBack.Reset();largeBack.Reset();largeDepth.Reset();
}
static bool setupLargeTargets(Dev *d){
  if(FAILED(d->GetBackBuffer(0,0,D3DBACKBUFFER_TYPE_MONO,&desktopBack)))return false;
  D3DSURFACE_DESC back{};desktopBack->GetDesc(&back);
  desktopW=back.Width;desktopH=back.Height;
  frameW=eyeSourceWidth*2;frameH=eyeSourceHeight;
  if(!frameW || !frameH)return false;
  if(FAILED(d->CreateRenderTarget(frameW,frameH,back.Format,back.MultiSampleType,
     back.MultiSampleQuality,FALSE,&largeBack,nullptr)))return false;
  ComPtr<IDirect3DSurface9> depth;
  if(SUCCEEDED(d->GetDepthStencilSurface(&depth)) && depth){
    D3DSURFACE_DESC ds{};depth->GetDesc(&ds);
    if(FAILED(d->CreateDepthStencilSurface(frameW,frameH,ds.Format,ds.MultiSampleType,
       ds.MultiSampleQuality,TRUE,&largeDepth,nullptr)))return false;
    d->SetDepthStencilSurface(largeDepth.Get());
  }
  if(FAILED(d->SetRenderTarget(0,largeBack.Get())))return false;
  sceneOutput=largeBack.Get();onLargeTarget=true;
  note("native packed scene target %ux%u desktop %ux%u",frameW,frameH,desktopW,desktopH);
  return true;
}
static void sceneDimensions(UINT &w,UINT &h){
  if(sceneOutput && w==desktopW && h==desktopH){w=frameW;h=frameH;}
}
static RECT sceneRect(RECT r){
  return {MulDiv(r.left,frameW,desktopW),MulDiv(r.top,frameH,desktopH),
          MulDiv(r.right,frameW,desktopW),MulDiv(r.bottom,frameH,desktopH)};
}
static bool largeSurface(IDirect3DSurface9 *surface){
  D3DSURFACE_DESC desc{};
  return sceneOutput && surface && SUCCEEDED(surface->GetDesc(&desc)) && desc.Width==frameW && desc.Height==frameH;
}
struct Registers {
  int wvp = -1, world = -1, bones = -1;
  bool overlay = false;
  int eye=-1, flattenSky=-1;
};
static std::unordered_map<IDirect3DVertexShader9 *, Registers> shaders;
static Registers active;
struct MaterialView {
  int screenUV=-1, reflection=-1, eye=-1, view=-1, inverse=-1, reverseProjection=-1;
  unsigned viewRows=0,inverseRows=0;
  bool sky=false;
};
static std::unordered_map<IDirect3DPixelShader9*,MaterialView> materials;
static MaterialView material;
static MaterialView materialView(const DWORD *code){
  core::ConstantTable table;
  core::ReadConstantTable(code,table);
  MaterialView m;
  m.reverseProjection=table.Register("g_ReverseProjectionParams",core::RS_FLOAT4);
  m.screenUV=table.Register("g_VPosToUV",core::RS_FLOAT4);
  m.reflection=table.Register("g_ReflectionSampler",core::RS_SAMPLER);
  m.sky=table.Find("SkyDomeColorRampTex_0",core::RS_SAMPLER)!=nullptr;
  for(const auto &v:table.constants){
    if(v.set==core::RS_SAMPLER && (v.name.rfind("SkyDome",0)==0 || v.name.rfind("CloudLayer",0)==0))m.sky=true;
  }
  if(!m.sky && table.Register("g_ReflectionSampler",core::RS_SAMPLER)<0 &&
     table.Register("g_ViewToWorld",core::RS_FLOAT4)<0)return m;
  m.eye=table.Register("g_EyePosition",core::RS_FLOAT4);
  auto field=[&](const char *name,int &reg,unsigned &rows){
    auto v=table.Find(name,core::RS_FLOAT4);
    if(v && (v->count==3 || v->count==4)){reg=v->reg;rows=v->count;}
  };
  field("g_WorldToView",m.view,m.viewRows);
  field("g_ViewToWorld",m.inverse,m.inverseRows);
  return m;
}


template <class F>
static void hook(void *obj, unsigned slot, F &orig, F replacement) {
  auto table = *reinterpret_cast<void ***>(obj);
  DWORD old;
  if (table[slot] == (void *)replacement)
    return;
  if (!VirtualProtect(&table[slot], sizeof(void *), PAGE_READWRITE, &old)) {
    note("slot %u failed %lu", slot, GetLastError());
    return;
  }
  orig = reinterpret_cast<F>(table[slot]);
  InterlockedExchangePointer(&table[slot], (void *)replacement);
  VirtualProtect(&table[slot], sizeof(void *), old, &old);
}
using Create = HRESULT(WINAPI *)(Factory *, UINT, D3DDEVTYPE, HWND, DWORD,
                                 D3DPRESENT_PARAMETERS *, Dev **);
using Present = HRESULT(WINAPI *)(Dev *, const RECT *, const RECT *, HWND,
                                  const RGNDATA *);
using Reset = HRESULT(WINAPI *)(Dev *, D3DPRESENT_PARAMETERS *);
using SetVS = HRESULT(WINAPI *)(Dev *, IDirect3DVertexShader9 *);
using MakeVS = HRESULT(WINAPI *)(Dev *, const DWORD *,
                                 IDirect3DVertexShader9 **);
using Indexed = HRESULT(WINAPI *)(Dev *, D3DPRIMITIVETYPE, INT, UINT, UINT,
                                  UINT, UINT);
using Primitive = HRESULT(WINAPI *)(Dev *, D3DPRIMITIVETYPE, UINT, UINT);
static Create createDevice;
static Present present;
static Reset reset;
static SetVS setVS;
static MakeVS makeVS;
static Indexed indexed;
static Primitive primitive;
static HRESULT WINAPI onMakeVS(Dev *d, const DWORD *code,
                               IDirect3DVertexShader9 **out) {
  static bool seen = false;
  if (!seen) {
    note("shader caller %p", d);
    seen = true;
  }
  auto hr = makeVS(d, code, out);
  if (d == primary && SUCCEEDED(hr) && *out) {
    core::ConstantTable table;
    core::ReadConstantTable(code, table);
    shaders[*out] = {table.Register("g_WorldViewProj", core::RS_FLOAT4, 4),
                     table.Register("g_World", core::RS_FLOAT4, 3),
                     table.Register("g_BoneMatrixArray", core::RS_FLOAT4, 3),
                     table.constants.empty() ||
                         (table.constants.size() == 1 &&
                          table.constants.front().name == "g_WorldViewProj")};
    shaders[*out].flattenSky=table.Register("g_DeconstructionEnabled",core::RS_BOOL);
    shaders[*out].eye=table.Register("g_EyePosition",core::RS_FLOAT4);
    if(shaders[*out].wvp<0)shaders[*out].wvp=table.Register("WorldViewProjMatrix",core::RS_FLOAT4,4);
  }
  return hr;
}
static HRESULT WINAPI onSetVS(Dev *d, IDirect3DVertexShader9 *shader) {
  auto hr = setVS(d, shader);
  if (d == primary && SUCCEEDED(hr)) {
    auto it = shaders.find(shader);
    active = it == shaders.end() ? Registers{} : it->second;
  }
  return hr;
}
#include "grip_travel.inc"
#include "rig.inc"
struct StereoPass {
  XMFLOAT4X4 original, matrix[2];
  D3DVIEWPORT9 vp;
  bool hide = false;

  bool playerSkin = false;
  bool trackedSkin = false;
  bool frozenPanel=false;
  bool movedProp=false;
  unsigned responseRows=0;
  rig::Palette responsePose;
  XMFLOAT4X4 savedProp{},posedProp{};
  int bracerSide=-1;
  bool hasArms=false;
  rig::Palette saved;
  bool useVertexEye=false,useDepth=false;
  XMFLOAT4 savedDepth{},eyeDepth{};
  XMFLOAT4 vertexEye{};
  XMFLOAT4 originalEye{}, eyePosition[2]{};
  XMFLOAT4X4 originalView{},originalInverse{},pixelView[2]{},pixelInverse[2]{};
  bool useEye=false,useView=false,useInverse=false;
  XMFLOAT4 neckClip[2]{};
};
void resetBodyPose(){rig::bodyReady=false;}
static bool firstPerson = false, resetFollow=false;
static XMFLOAT3 anchor{}, shift{}, nextShift{};
static bool interactionView=false, awaitingFirstRobes=false;
static ULONGLONG civilianSeen=0, firstRobesSeen=0;
static ULONGLONG interactionSince=0, interactionLastHeld=0;
void updateInteractionView(bool eligible,bool held,ULONGLONG now){
  if(!firstPerson && !interactionView)return;
  if(eligible && held){
    if(!interactionSince)interactionSince=now;
    interactionLastHeld=now;
    if(!interactionView && now-interactionSince>=320){
      // This story chest continues the wardrobe sequence after button release.
      float dx=anchor.x+23.35f,dy=anchor.y-49.36f;
      awaitingFirstRobes=civilianSeen && now-civilianSeen<350 &&
          dx*dx+dy*dy<2.25f && fabsf(anchor.z-1.61f)<.75f;
      firstRobesSeen=0;
      firstPerson=false;interactionView=true;
      resetBodyPose();resetFollow=true;
      if(simulationSession)note("stationary interaction: native camera, wardrobe=%d",awaitingFirstRobes);
    }
  }else{
    const bool changing=awaitingFirstRobes && eligible && interactionSince &&
        now-interactionSince<30000 &&
        !(firstRobesSeen && now-firstRobesSeen<350 && now-civilianSeen>450);
    if(changing)return;
    awaitingFirstRobes=false;
    interactionSince=0;
    if(interactionView && (!eligible || now-interactionLastHeld>=650)){
      firstPerson=true;interactionView=false;
      resetBodyPose();resetFollow=true;
      if(simulationSession)note("stationary interaction: tracked camera");
    }
  }
}
void toggleCamera() {
  if(interactionView){firstPerson=true;interactionView=false;}
  awaitingFirstRobes=false;
  interactionSince=interactionLastHeld=0;
  rig::havePalms=false;
  firstPerson = !firstPerson;
  resetBodyPose();resetFollow=true;
  recenterOnNextPose();
  note("camera requested %s", firstPerson ? "first" : "third");
}
static uintptr_t owner;
bool firstPersonView(){return firstPerson || interactionView;}
static float playerGround,dropGround;
static float pullGround;
static bool showFirstPersonTorso=true;
static float playerPitch;
static XMVECTOR actorForward;
static ULONGLONG pullCheckUntil,climbPoseUntil;
static bool climbPose;
static ULONGLONG climbGuardUntil=0;
static bool climbingView(){return firstPerson && (climbPose || GetTickCount64()<climbGuardUntil);}
bool usingClimbPose(){return climbPose;}
void beginClimbPull(){
  if(GetTickCount64()>=pullCheckUntil || climbPose)pullGround=playerGround;
  pullCheckUntil=GetTickCount64()+1800;climbGuardUntil=GetTickCount64()+900;
}
static void updateClimbPose(bool available){
  auto now=GetTickCount64();
  if(!available || codexOpen() || swordHand>=0 || pistolAiming()){
    pullCheckUntil=climbPoseUntil=climbGuardUntil=0;

  }
  // On a settled wall hang the actor stays pitched even when the hands
  // are below eye level. A mantle returns the root to upright.
  // Tuscany's low stone lip settles at -0.0049. Only retain that small
  // pitch after an ascent and while a controller is still supporting it.
  float holdPitch=(climbHeld(0)||climbHeld(1))?.0035f:.006f;
  if(available && (climbPose || now<climbPoseUntil) && fabsf(playerPitch)>holdPitch && !codexOpen() && swordHand<0 && !pistolAiming())
    climbPoseUntil=now+400;
  // AC2 can mount a ladder simply by walking into it. Recognise a sustained
  // pitch during the reach, before the first full pull completes.
  if(available && (handClimbing(0) || handClimbing(1)) && fabsf(playerPitch)>.018f &&
     !codexOpen() && swordHand<0 && !pistolAiming())climbPoseUntil=now+400;
  if(now<pullCheckUntil && (playerGround-pullGround>.20f || (climbPose && playerGround-pullGround<-.12f)))
    climbPoseUntil=now+500;
  bool next=now<climbPoseUntil;
  if(simulationSession && available){
    static ULONGLONG nextReport;
    if(now>=nextReport){
      nextReport=now+160;
      const float trackedY=.5f*(eyes[0].pose.position.y+eyes[1].pose.position.y)-origin.y;
      note("parkour sample root=%.3f pitch=%.4f active=%d held=%d%d eye=%.3f tracked=%.3f",playerGround,playerPitch,next,climbHeld(0),climbHeld(1),anchor.z-playerGround+trackedY,trackedY);
    }
  }
  static bool confirmed[2]{};
  for(int i=0;i<2;i++){
    bool held=next && climbHeld(i);
    if(held && !confirmed[i])contactPulse(i,.24f,24,"climb");
    if(!held)rig::supportDepth[i]={};
    confirmed[i]=held;
  }

  if(next!=climbPose && simulationSession)note("native climb arms=%d height=%.2f",next,playerGround);
  climbPose=next;
  if(next)climbGuardUntil=now+310;

}
#include "pickup_pose.inc"
bool swordDropped=false;
static bool swordPoseValid=false;
static XMMATRIX swordWorld,worldToGripView;
static ULONGLONG dropStarted,hoverTick;
static float hoverAmount;
static int hoverHand=-1;
void resetSwordProp(){swordDropped=false;swordPoseValid=false;hoverHand=-1;hoverAmount=0;}
bool dropSword(){
  if(!swordPoseValid)return false;
  dropGround=playerGround+.035f;
  dropStarted=hoverTick=GetTickCount64();hoverAmount=0;hoverHand=-1;swordDropped=true;return true;
}
static XMMATRIX fallingSword(){
  float t=float(GetTickCount64()-dropStarted)*.001f;
  float z=std::max(dropGround,XMVectorGetZ(swordWorld.r[3])-4.905f*t*t);
  auto pose=swordWorld;
  if(z==dropGround){
    auto dir=XMVectorSetZ(pose.r[2],0);
    if(rig::length(dir)<.001f)dir=rig::vec(1,0,0);
    pose.r[2]=XMVector3Normalize(dir);pose.r[1]=rig::vec(0,0,1);
    pose.r[0]=XMVector3Cross(pose.r[1],pose.r[2]);
  }
  pose.r[3]=XMVectorSetZ(swordWorld.r[3],z);
  if(hoverHand>=0 && hoverAmount>0){
    auto target=rig::arms[hoverHand].weapon*XMMatrixInverse(nullptr,worldToGripView);
    return pickupPose(pose,target,hoverAmount);
  }
  return pose;
}
static void updateHover(){
  if(!swordDropped || !swordPoseValid || !firstPerson)return;
  auto now=GetTickCount64();float dt=std::min(.05f,float(now-hoverTick)*.001f);hoverTick=now;
  auto ground=XMVector3TransformCoord(XMVectorSetZ(swordWorld.r[3],dropGround),worldToGripView);
  int candidate=-1;
  for(int i=0;i<2;i++)if(rig::arms[i].valid && hands[i].squeeze>.7f && !codexOpen() && !chestWheelOpen() &&
       rig::length(ground-rig::arms[i].weapon.r[3])<2.6f && (hoverHand<0 || i==hoverHand)){candidate=i;break;}
  if(candidate>=0)hoverHand=candidate;
  if(hoverHand>=0 && !rig::arms[hoverHand].valid){hoverHand=-1;hoverAmount=0;}
  float before=hoverAmount;
  hoverAmount=std::clamp(hoverAmount+(candidate>=0?3.6f:-3.f)*dt,0.f,1.f);
  if(hoverAmount==0)hoverHand=-1;
  if(simulationSession && before!=hoverAmount && (hoverAmount==1 || hoverAmount==0))note("prop hover %.1f hand=%d",hoverAmount,hoverHand);
}
bool pickupReserved(int side){
  return swordDropped && swordPoseValid &&
    (hoverHand==side || (hands[side].trigger>.68f && swordWithinReach(side)));
}
bool swordWithinReach(int side){
  if(!swordDropped || !swordPoseValid || !rig::arms[side].valid || (hoverHand>=0 && hoverHand!=side))return false;
  auto hilt=XMVector3TransformCoord(fallingSword().r[3],worldToGripView);
  auto palm=rig::arms[side].weapon.r[3];
  if(simulationSession && rig::length(hilt-palm)<.19f)note("pickup reach hand=%d hilt=%.2f,%.2f,%.2f distance=%.2f",side,XMVectorGetX(hilt),XMVectorGetY(hilt),XMVectorGetZ(hilt),rig::length(hilt-palm));
  return rig::length(hilt-palm)<.19f;
}
static bool shiftValid, haveNext;
static ULONGLONG touchUntil[2]{},weaponTouchUntil,gunSightUntil;
static float gunSightDistance=18.f;
bool gunTargetInSights(){return gunSightUntil && GetTickCount64()<gunSightUntil;}
bool touchingWeaponTarget(){return weaponTouchUntil && GetTickCount64()<weaponTouchUntil;}
#include "blade_guard.inc"
bool touchingCharacter(int side){return GetTickCount64()<touchUntil[side];}
int trackedHip(int side,bool releasing){
  if(!owner || !shiftValid || !firstPerson || (hands[side].grip.locationFlags&3)!=3)return -1;
  auto p=XMVector3TransformNormal(rig::point(hands[side].grip.pose.position)-rig::point(origin),XMMatrixRotationY(-originYaw));
  p=XMVector3TransformNormal(p-rig::lean,XMMatrixTranspose(rig::bodyTurn));
  float x=XMVectorGetX(p),y=XMVectorGetY(p),z=XMVectorGetZ(p);
  // A stricter stow zone keeps a release out in front distinct from sheathing.
  if(y<-.99f || y>(releasing?-.43f:-.34f) || fabsf(x)<.065f || fabsf(x)>.53f ||
     z>(releasing?.24f:.32f) || z<(releasing?-.21f:-.34f))return -1;
  return x>0?1:0;
}
bool handAtChest(int side){
  if(!owner || !shiftValid || !firstPerson || (hands[side].grip.locationFlags&3)!=3)return false;
  auto p=XMVector3TransformNormal(rig::point(hands[side].grip.pose.position)-rig::point(origin),XMMatrixRotationY(-originYaw));
  p=XMVector3TransformNormal(p-rig::lean,XMMatrixTranspose(rig::bodyTurn));
  float x=XMVectorGetX(p)/.17f,y=(XMVectorGetY(p)+.28f)/.15f,z=(XMVectorGetZ(p)+.015f)/.16f;
  return x*x+y*y+z*z<=1.f;
}
static UINT meshVertices, meshTriangles;
static bool usingBladeStream;
static bool localSkinBatch;
static bool playerEye(XMFLOAT3 &eye, uintptr_t &entity) {
  uintptr_t address =
      reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr)) + 0x1e134b4;
  for (unsigned offset : {0x20u, 0x18u, 0u, 8u, 0x10u}) {
    uintptr_t ptr = 0;
    if (!ReadProcessMemory(GetCurrentProcess(),
                           reinterpret_cast<void *>(address), &ptr, sizeof(ptr),
                           nullptr) ||
        ptr < 0x10000)
      return false;
    entity = ptr;
    address = ptr + offset;
  }
  XMFLOAT4X4 m;
  if (!ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<void *>(address),
                         &m, sizeof(m), nullptr))
    return false;
  if (!(fabsf(m._44 - 1) < .01f && fabsf(m._41) < 100000 &&
        fabsf(m._42) < 100000 && fabsf(m._43) < 100000))
    return false;
  static float height = poseLimits::defaultEyeCm*.01f;
  static ULONGLONG nextRead = 0;
  if (GetTickCount64() >= nextRead) {
    nextRead = GetTickCount64() + 2000;
    showFirstPersonTorso=GetPrivateProfileIntW(L"Camera",L"ShowTorso",1,L".\\AC2 VR\\camera.ini")!=0;
    height =
        std::clamp(int(GetPrivateProfileIntW(L"Camera", L"EyeHeightCm", poseLimits::defaultEyeCm,
                                             L".\\AC2 VR\\camera.ini")),
                   90, 190) *
        .01f;
  }
  static float duck=0;static ULONGLONG last=0;
  auto now=GetTickCount64();
  float step=std::min(.05f,float(now-last)*.001f);last=now;
  float physical=std::max(0.f,origin.y-(eyes[0].pose.position.y+eyes[1].pose.position.y)*.5f);
  float target=poseLimits::crouchOffset(physical,firstPerson && crouchHeld,usingClimbPose());
  duck=firstPerson?duck+(target-duck)*(1-expf(-step*14.f)):0;
  if(duck<.001f)duck=0;
  playerGround=m._43;
  playerPitch=m._23;
  actorForward=XMVectorSet(m._21,m._22,0,0);
  eye = {m._41 + .10f * m._21, m._42 + .10f * m._22, m._43 + height-duck};
  return true;
}
// Steer the normal game view toward the headset so terrain streaming and
// character visibility use the same heading. Cancel only measured automatic
// motion in the stereo view. Stick rotation stays under the player's control.
static bool yawSampled=false,haveYaw=false,correctThisFrame=false;
static bool rightHandDrawn=false;
static float lastYaw=0,compensation=0;
static XMMATRIX torsoFromWorld;
#include "cloth.inc"
#include "waist.inc"
#include "moving_npc.inc"
#include "npc_reaction.inc"
static ULONGLONG autoUntil=0;
static float wrapYaw(float a){return remainderf(a,XM_2PI);}
float followYaw(bool manual){
  if(!firstPerson || manual || shopVisible() || !yawSampled || !haveYaw || !owner || !shiftValid || codexOpen() || chestWheelOpen()){
    autoUntil=0;return 0;
  }
  auto q=eyes[0].pose.orientation;
  const float hx=2*(q.w*q.y+q.x*q.z), hz=1-2*(q.x*q.x+q.y*q.y);
  // Looking almost straight up or down makes horizontal heading unstable.
  if(!(hx*hx+hz*hz>.012f))return 0;
  float heading=atan2f(hx,hz);
  float error=wrapYaw(heading-originYaw+compensation);
  if(fabsf(error)<.045f)return 0;
  // Keep the direction continuous when turning across the +/- pi seam.
  if(fabsf(error)>3.05f && autoUntil>GetTickCount64() && fabsf(compensation)>.05f)
    error=copysignf(fabsf(error),-compensation);
  autoUntil=GetTickCount64()+130;
  // Catch up quickly on large turns, retaining the fine response near centre.
  float rate=2350.f*fabsf(error)+230.f+3500.f*std::max(0.f,fabsf(error)-.24f)
             +3200.f*std::max(0.f,fabsf(error)-1.05f);
  return -copysignf(std::min(rate,8600.f),error);
}
static void sampleYaw(float current){
  if(yawSampled)return;
  auto now=GetTickCount64();
  compensation=poseLimits::correctedYaw(compensation,lastYaw,current,haveYaw && correctThisFrame);
  lastYaw=current;haveYaw=yawSampled=true;
  static ULONGLONG report;
  if(simulationSession && now>report){
    report=now+350;note("camera heading %.3f compensation %.3f auto=%d",lastYaw,compensation,now<autoUntil);
  }
}
static ComPtr<IDirect3DBaseTexture9> reflectionTexture;
static ComPtr<IDirect3DSurface9> reflectionSurface;
static UINT reflectionWidth,reflectionHeight;
static XMFLOAT3 mainCamera;
static bool knownMainCamera;
struct SwordPart {
  UINT vertices, triangles;
  uint64_t signature[2];
  bool isShortPart;
  float tip,grip;
  ComPtr<IDirect3DVertexBuffer9> buffer;
  UINT start;
  bool match;
};
static SwordPart swordParts[]={
#include "sword_catalog.inc"
};
__declspec(noinline) static bool equippedSwordMesh(Dev *dev,bool &shortPart,float &grip,bool publish=true){
  if(rig::firstVertex<0)return false;
  for(auto &part:swordParts){
    if(meshVertices!=part.vertices || meshTriangles!=part.triangles)continue;
    ComPtr<IDirect3DVertexBuffer9> vb;
    UINT offset=0,stride=0;
    if(FAILED(dev->GetStreamSource(0,&vb,&offset,&stride)) || !vb || stride!=20)return false;
    UINT start=offset+stride*rig::firstVertex;
    if(part.buffer.Get()!=vb.Get() || part.start!=start){
      BYTE *v=nullptr;
      if(FAILED(vb->Lock(start,sizeof(part.signature),(void**)&v,D3DLOCK_READONLY)))return false;
      part.match=memcmp(v,part.signature,sizeof(part.signature))==0;
      vb->Unlock();
      part.buffer=vb;
      part.start=start;
    }
    if(!part.match)continue;
    shortPart=part.isShortPart;grip=part.grip;
    if(!publish)return true;
    swordPresent(shortPart);
    if(shortPart==shortSword)rig::swordTip=part.tip-grip;
    return true;
  }
  return false;
}
static XMMATRIX eyeInverse[2],skyInverse[2];
static XMFLOAT4 eyeFov[2];
static void cacheEyeTransforms(){
  for(int i=0;i<2;i++){
    const auto &e=eyes[i];auto q=e.pose.orientation;auto t=e.pose.position;
    auto rotation=XMMatrixTranspose(XMMatrixRotationQuaternion(XMVectorSet(q.x,q.y,q.z,q.w)));
    auto level=XMMatrixRotationY(originYaw);
    // In follow mode keep the pivot fixed, preserving rotation and IPD.
    auto pivot=origin;
    if(!firstPerson && owner && shiftValid){
      auto a=eyes[0].pose.position,b=eyes[1].pose.position;
      pivot={(a.x+b.x)*.5f,(a.y+b.y)*.5f,(a.z+b.z)*.5f};
    }
    eyeInverse[i]=level*XMMatrixTranslation(pivot.x-t.x,pivot.y-t.y,pivot.z-t.z)*rotation;
    skyInverse[i]=level*rotation;
    eyeFov[i]={tanf(e.fov.angleLeft),tanf(e.fov.angleRight),tanf(e.fov.angleDown),tanf(e.fov.angleUp)};
  }
}
// Reject only distant characters outside BOTH headset views. Allow ample
// space for the whole pose, even if the first palette bone is a wrist.
static bool outsideEyes(XMVECTOR point){
  for(int i=0;i<2;i++){
    auto p=XMVector3TransformCoord(point,eyeInverse[i]);
    auto f=eyeFov[i];float x=XMVectorGetX(p),y=XMVectorGetY(p),depth=-XMVectorGetZ(p);
    if(!(depth < -5.f || x<depth*f.x-9.f || x>depth*f.y+9.f ||
         y<depth*f.z-9.f || y>depth*f.w+9.f))return false;
  }
  return true;
}
// Tuscany outfit and bracer draws, always gated by proximity to the player.
static bool ezioPart(){
  if(rig::bootBatch(meshVertices,meshTriangles))return true;
  if(meshVertices>65535 || meshTriangles>65535)return false;
  switch((meshVertices<<16)|meshTriangles){
    case (132u<<16)|204:
    case (857u<<16)|1434:
    case (263u<<16)|435:
    case (972u<<16)|838:
    case (943u<<16)|772:
    case (81u<<16)|119:
    case (194u<<16)|290:
    case (143u<<16)|100:
    case (413u<<16)|280:
    case (63u<<16)|82:
    case (485u<<16)|489:
    case (469u<<16)|693:
    case (84u<<16)|130:
    case (583u<<16)|661:
    case (64u<<16)|60:
    case (281u<<16)|415:
    case (173u<<16)|241:
    case (448u<<16)|382:
    case (576u<<16)|667:
    case (452u<<16)|428:
    case (1422u<<16)|1518:
    case (630u<<16)|836:
    case (573u<<16)|752:
    case (270u<<16)|138:
    case (136u<<16)|96:
    case (263u<<16)|390:
    case (126u<<16)|90:
    case (1651u<<16)|1699:
    case (266u<<16)|136:
    case (379u<<16)|552:
    case (486u<<16)|652:
    case (404u<<16)|624:
    case (88u<<16)|44:
      return true;
    default:return false;
  }
}
__declspec(noinline) static bool plan(Dev *dev, StereoPass &pass) {
  if (!render || dev != primary || active.wvp < 0)
    return false;
  if(FAILED(dev->GetViewport(&pass.vp)))return false;
  bool reflected=false;
  if(pass.vp.Width!=frameW || pass.vp.Height!=frameH){
    if(!reflectionSurface || pass.vp.Width!=reflectionWidth || pass.vp.Height!=reflectionHeight)return false;
    ComPtr<IDirect3DSurface9> target;
    if(FAILED(dev->GetRenderTarget(0,&target)) || target.Get()!=reflectionSurface.Get())return false;
    reflected=true;
  }
  if(!reflected && (material.reflection>=0 || material.sky || (active.bones>=0 && !litWritten))){
    ComPtr<IDirect3DSurface9> target;
    if(SUCCEEDED(dev->GetRenderTarget(0,&target)) && target && target.Get()!=desktopBack.Get()){
      if(!litWritten)litStart=stereoDraws;
      // Secondary masks may redraw characters on black after the main pass.
      if(material.sky || material.reflection>=0)litRank=100000;
      litTarget=target;litWritten=true;
    }
  }
  if(material.reflection>=0 && !reflected){
    ComPtr<IDirect3DBaseTexture9> source;
    if(SUCCEEDED(dev->GetTexture(material.reflection,&source)) && source && source->GetType()==D3DRTYPE_TEXTURE && source.Get()!=reflectionTexture.Get()){
      auto t=static_cast<IDirect3DTexture9*>(source.Get());
      D3DSURFACE_DESC desc{};
      if(SUCCEEDED(t->GetLevelDesc(0,&desc)) && (desc.Usage&D3DUSAGE_RENDERTARGET)){
        reflectionSurface.Reset();
        if(SUCCEEDED(t->GetSurfaceLevel(0,&reflectionSurface))){
          reflectionTexture=source;reflectionWidth=desc.Width;reflectionHeight=desc.Height;
          note("water reads planar reflection target %ux%u",desc.Width,desc.Height);
        }
      }
    }
  }
  XMFLOAT4X4 worldCols;
  XMStoreFloat4x4(&worldCols,XMMatrixIdentity());
  if (FAILED(
          dev->GetVertexShaderConstantF(active.wvp, &pass.original._11, 4)) ||
      (active.world>=0 && FAILED(dev->GetVertexShaderConstantF(active.world, &worldCols._11, 3))))
    return false;
  worldCols._44 = 1;
  const XMMATRIX world = XMMatrixTranspose(XMLoadFloat4x4(&worldCols)),
                 wvp = XMMatrixTranspose(XMLoadFloat4x4(&pass.original));
  XMVECTOR det;
  const XMMATRIX vp = XMMatrixInverse(&det, world) * wvp;
  if (fabsf(XMVectorGetX(det)) < 1e-8f)
    return false;
  auto columns = XMMatrixTranspose(vp);
  auto len = [](XMVECTOR v) { return XMVectorGetX(XMVector3Length(v)); };
  float a = len(columns.r[0]), b = len(columns.r[1]),
        forward = len(columns.r[3]);
  if (!(forward > .95f && forward < 1.05f && a > .1f && b > .1f && a < 10 &&
        b < 10))
    return false;
  float c = XMVectorGetX(XMVector3Dot(columns.r[2], columns.r[3])) /
            (forward * forward);
  float z = XMVectorGetW(columns.r[2]) - c * XMVectorGetW(columns.r[3]);
  if (!std::isfinite(z) || (!material.sky && fabsf(z) < .00001f))
    return false;
  if(material.sky && fabsf(z)<.00001f){c=1.00001f;z=-.04f;}
  XMMATRIX p(a, 0, 0, 0, 0, b, 0, 0, 0, 0, -c, -1, 0, 0, z, 0);
  const auto inverseProjection=XMMatrixInverse(nullptr,p);
  const auto nativeView=vp*inverseProjection;
  XMMATRIX viewWorld = wvp * inverseProjection;
  if(material.sky)viewWorld.r[3]=XMVectorSet(0,0,0,1);
  XMVECTOR skinRoot=XMVectorZero();bool hasSkinRoot=false;
  int waist=-1;
  auto early=rig::EarlyPart::None;
  auto robe=rig::FirstRobe::None;
  localSkinBatch=false;
  if (!reflected && owner && active.bones >= 0) {
    int locationBone=0;
    if(firstPerson && ezioPart())pass.bracerSide=rig::bracer(dev,meshVertices,locationBone);
    XMFLOAT4 bone[3];
    if (SUCCEEDED(dev->GetVertexShaderConstantF(active.bones+3*locationBone, &bone[0].x, 3))) {
      XMFLOAT3 at;
      XMStoreFloat3(
          &at, XMVector3TransformCoord(
                   XMVectorSet(bone[0].w, bone[1].w, bone[2].w, 1), world));
      skinRoot=rig::vec(bone[0].w,bone[1].w,bone[2].w);hasSkinRoot=true;
      float dx = at.x - anchor.x, dy = at.y - anchor.y;
      // A palette translation is not the actor origin. In Tuscany the hand
      // and shoulder palettes travel well outside the torso radius.
      float radius2=dx*dx+dy*dy;
      if(radius2<.35f && fabsf(at.z-playerGround)<1.1f){
        if(meshVertices==1298 && meshTriangles==1576)civilianSeen=GetTickCount64();
        if(awaitingFirstRobes && meshVertices==1018 && meshTriangles==1496 &&
           rig::firstRobe(dev,meshVertices,meshTriangles)==rig::FirstRobe::Torso)
          firstRobesSeen=GetTickCount64();
      }
      // The first palette entry is a bind transform, not the actor position.
      // A rotated hang can move that translation well outside the standing radius.
      if(firstPerson && shiftValid && radius2<10.24f && fabsf(at.z-anchor.z)<3.65f)
        waist=waistSection(dev,meshVertices,meshTriangles);
      if(firstPerson && radius2<2.25f && fabsf(at.z-playerGround)<2.5f){
        const auto part=rig::earlyPart(meshVertices,meshTriangles);
        // Young Ezio's hair uses a head-relative palette. Its first translation
        // can swing below neck height or behind the eyes when he turns.
        // Match only the known head draws within the civilian rig envelope.
        if(part==rig::EarlyPart::Face){
          if(shiftValid){
            if(simulationSession){
              static bool logged[4]{};
              const int slot=meshVertices==49?0:meshVertices==54?1:meshVertices==828?2:3;
              if(!logged[slot]){
                logged[slot]=true;
                note("civilian head hidden %u/%u radius2=%.3f height=%.3f",meshVertices,meshTriangles,radius2,at.z-playerGround);
              }
            }
            pass.hide=true;return true;
          }
        }else early=part;
      }
      if(firstPerson && shiftValid && radius2<10.24f && fabsf(at.z-anchor.z)<3.65f)
        robe=rig::firstRobe(dev,meshVertices,meshTriangles);
      const bool robeArm=robe==rig::FirstRobe::LeftArm || robe==rig::FirstRobe::RightArm;
      const bool outfit=robe!=rig::FirstRobe::None || waist>=0 || ezioPart() || early!=rig::EarlyPart::None;
      bool nearby=radius2<1.44f && fabsf(at.z-anchor.z)<2.25f;
      // The Rome pistol animation draws a second armored hand and cuff.
      // The first-person white-robed avatar already supplies both pieces.
      if(firstPerson && shiftValid && whiteRobes::active() && wristPistolEquipped() &&
         active.bones==120 && radius2<10.24f && fabsf(at.z-anchor.z)<3.65f &&
         ((meshVertices==313 && meshTriangles==302) ||
          (meshVertices==448 && meshTriangles==428) ||
          (meshVertices==937 && meshTriangles==1165) ||
          (meshVertices==480 && meshTriangles==603) ||
          (meshVertices==424 && meshTriangles==519))){
        pass.hide=true;return true;
      }
      // This Rome outfit panel crosses the first-person eye line. Match the
      // skinned draw identified in the eye captures and its local player.
      if(whiteRobes::active() && meshVertices==543 && meshTriangles==711 &&
         active.bones==120 && nearby){
        if(simulationSession){static bool once=false;if(!once){once=true;note("white robes replaced Rome collar");}}
        pass.hide=true;return true;
      }
      if(firstPerson && outfit && radius2<10.24f && fabsf(at.z-anchor.z)<3.65f){
        auto part=rig::mesh(dev,meshVertices);
        // The separate native poison insert follows the animated wrist even
        // while closed. The tracked bracer already supplies the VR insert.
        if(part && meshVertices==63 && meshTriangles==82 &&
           part->signature[0]==0x7fff0d4502760449ULL && part->signature[1]==0x00b9e249006b4c0cULL){
          if(simulationSession){static bool once=false;if(!once){note("separate wrist insert suppressed");once=true;}}
          pass.hide=true;return true;
        }
        if(part && part->headOnly){pass.hide=true;return true;}
        // Animated palette roots can move outside the ordinary proximity test.
        nearby=true;
      }
      if(firstPerson && shiftValid && nearby && (ezioPart() || radius2<.075f || (radius2<.30f && meshVertices<450))){
        auto part=rig::mesh(dev,meshVertices);
        if(part && part->headOnly){pass.hide=true;return true;}
      }
      // A passing civilian can put a single palette root inside Ezio's
      // radius. Never assign that panel to the player's tracked skeleton.
      const bool closePanel=nearby && radius2<.049f;
      const auto *panel=closePanel && !outfit ? rig::mesh(dev,meshVertices):nullptr;
      localSkinBatch=nearby && (outfit || pass.bracerSide>=0 ||
          (panel && panel->legPanel && radius2<.0121f));
      const bool cameraCandidate=localSkinBatch || closePanel;
      if (cameraCandidate) {
        if (!haveNext) {
          XMStoreFloat3(&mainCamera,XMMatrixInverse(nullptr,nativeView).r[3]);knownMainCamera=true;
          XMStoreFloat3(&nextShift, XMVector3TransformCoord(
                                        XMLoadFloat3(&anchor),
                                        nativeView));
          haveNext = fabsf(nextShift.x) < 10 && fabsf(nextShift.y) < 10 &&
                     fabsf(nextShift.z) < 15;
        }
        if (firstPerson && shiftValid && localSkinBatch) {
          // 263/435 includes the native skirt. The bind-height test above
          // already rejects head-only meshes independently of outfit.
          if(simulationSession && meshVertices==263 && meshTriangles==435){
            static bool once=false;if(!once){note("lower outfit 263/435 visible");once=true;}
          }
          // Only the hand, sleeve and bracer batches may follow the hanging
          // animation. The rest would put AC2's chase-camera body in the eyes.
          bool armMesh=robeArm || early==rig::EarlyPart::Hands || early==rig::EarlyPart::Doublet || pass.bracerSide>=0 || rig::sleeveDraw(meshVertices) ||
            (meshVertices==469 && meshTriangles==693) || (meshVertices==281 && meshTriangles==415);
          if((!showFirstPersonTorso || climbingView()) && !armMesh && (outfit || climbingView())){pass.hide=true;return true;}
          if(simulationSession){
            static std::map<unsigned,bool> observed;
            unsigned id=(meshVertices<<16)|meshTriangles;
            auto part=rig::mesh(dev,meshVertices);
            if(part && !observed[id]){
              observed[id]=true;
              float low=5,high=-5,maxX=0;
              for(auto &v:part->surface.points){
                low=std::min(low,v.p[2]/2048.f);high=std::max(high,v.p[2]/2048.f);
                maxX=std::max(maxX,fabsf(v.p[0]/2048.f));
              }
              note("player panel %u/%u range=%.3f..%.3f x=%.3f",meshVertices,meshTriangles,low,high,maxX);
            }
          }
          pass.playerSkin = true;
        }
      }
    }
  }
  if (firstPerson && shiftValid && !material.sky) {
    // CPU-simulated cape vertices arrive in world space, outside the bone
    // palette.
    if (!reflected && active.bones < 0 && meshVertices == 205 &&
        meshTriangles == 357 &&
        XMVectorGetX(XMVector3LengthSq(world.r[3])) < .0001f) {
      pass.hide=true;return true;
    }
    XMFLOAT3 currentShift;
    auto eyeAnchor=anchor;
    if(reflected && knownMainCamera){
      auto reflectedCamera=XMMatrixInverse(nullptr,nativeView).r[3];
      eyeAnchor.z=mainCamera.z+XMVectorGetZ(reflectedCamera)-anchor.z;
    }
    XMStoreFloat3(&currentShift, XMVector3TransformCoord(XMLoadFloat3(&eyeAnchor),
                              nativeView));
    if(std::isfinite(currentShift.x) && std::isfinite(currentShift.y) && std::isfinite(currentShift.z) &&
       (reflected || rig::length(XMLoadFloat3(&currentShift))<25.f))
      viewWorld *= XMMatrixTranslation(-currentShift.x,-currentShift.y,-currentShift.z);
    else
      viewWorld *= XMMatrixTranslation(-shift.x,-shift.y,-shift.z);
    // Use the same close near plane on the outfit and environment. A large
    // near plane slices the chest and wrists open when the wearer looks down.
    // Reconstructing the projection through inverse(world) introduces small
    // per-object differences. At street distances these can put a facade
    // behind its own depth pass. Share the first matching main projection.
    if (!reflected && c>.99999f && c<1.02f && z<-.02f && z>-1.2f) {
      struct FrameDepth { unsigned long long frame; float a,b,c,z,depth; };
      static FrameDepth mainDepth{};
      if(!mainDepth.depth || mainDepth.frame!=drawFrame){
        const float ratio=std::max(0.f,c-1.f)/(-z);
        mainDepth={drawFrame,a,b,c,z,1.f/(1.f-.04f*ratio)};
      }
      if(fabsf(a-mainDepth.a)<.001f && fabsf(b-mainDepth.b)<.001f &&
         fabsf(z-mainDepth.z)<.003f && fabsf(c-mainDepth.c)<.00002f){
        c=mainDepth.depth;
        z=-.04f*c;
      }else if(c>=1.f){
        c=1.f/(1.f-.04f*(c-1.f)/(-z));
        z=-.04f*c;
      }
    }else if (c >= 1.f && z < 0.f) {
      float farDistance = c > 1.f ? -z / (c - 1.f) : 0.f;
      if (farDistance > .1f)
        c = farDistance / (farDistance - .04f);
      z = -.04f * c;
    }
  }
  // AC2 uses Z-up. Remove the chase camera's pitch/roll before OpenXR
  // applies the tracked head rotation, so yaw stays about world vertical.

  auto gameUp=nativeView.r[2];
  float upLength=len(gameUp);
  if(reflected)gameUp=-gameUp;
  // Retain authored shot pitch and roll until a gameplay body has been located.
  // Head rotation and eye separation are applied downstream in both modes.
  const bool directed = !owner || !shiftValid;
  if(!directed && upLength>.98f && upLength<1.02f && XMVectorGetY(gameUp)>.25f){
    auto level=rig::swing(gameUp,XMVectorSet(0,1,0,0));
    viewWorld*=level;
    // Some Florence buildings have a zero origin but a rotated local basis.
    // Only use the player rig for the interaction camera.
    if(firstPerson && pass.playerSkin && !reflected){
      static unsigned long long reportedFrame=~0ULL;
      if(reportedFrame!=drawFrame){
        reportedFrame=drawFrame;
        movingNpc::listeners::incoming::camera(nativeView*level*XMMatrixRotationY(-compensation));
      }
    }
  }
  if(!reflected && pass.playerSkin && c>=1 && z<0){sceneC=c;sceneZ=z;}
  if(compensation!=0)viewWorld*=XMMatrixRotationY(-compensation);
  if(firstPerson && shiftValid && !material.sky)
  {
    float clearance=0;
    if(climbingView()){
      // The stereo eye separation stays intact. Limit only excess lean into the wall.
      float forward=-XMVectorGetZ(rig::lean);
      clearance=std::max(0.f,forward-.045f);
    }
    // Keep the same eye offset through approach, attachment and mantle.
    // Pushing the camera 22 cm ahead on foot could put it inside a wall.
    viewWorld*=XMMatrixTranslation(0,0,-.025f-clearance);
  }
  // Tuscany has a second CPU cloth panel below the belt. It bypasses
  // the skin palette, so carry it with the same torso transform.
  if(firstPerson && !reflected && shiftValid && active.bones<0 &&
     meshVertices==510 && meshTriangles==595 && rig::length(world.r[3])<.001f){
    if(!showFirstPersonTorso || climbingView()){pass.hide=true;return true;}
    if(!cloth.frozen && torsoFrame==drawFrame)cloth.capture(dev,torsoFromWorld);
    if(cloth.frozen){
      pass.frozenPanel=true;
      viewWorld=cloth.fromWorld*rig::shoulderFrame();
    }else if(torsoFrame==drawFrame)viewWorld=torsoFromWorld*rig::shoulderFrame();
    else {pass.hide=true;return true;}
  }
  bool shortPart=false;float gripOffset=0;
  XMMATRIX propCamera=XMMatrixIdentity();
  // Additional rigid guard attachments observed at the hip in Tuscany.
  const bool guardPart=(meshVertices==374 && meshTriangles==424) ||
      (meshVertices==121 && meshTriangles==64) || (meshVertices==263 && meshTriangles==340) ||
      (meshVertices==288 && meshTriangles==208);
  bool npcGear=firstPerson && !reflected && active.bones<0 && owner && !recoil::responses.empty() &&
     (guardPart || equippedSwordMesh(dev,shortPart,gripOffset,false)) && recoil::equipment(world,viewWorld,guardPart);
  if(!npcGear && firstPerson && !reflected && active.bones<0 && owner &&
     rig::length(world.r[3]-XMLoadFloat3(&anchor))<1.4f && equippedSwordMesh(dev,shortPart,gripOffset)){
    if(climbingView() && !swordDropped){pass.hide=true;return true;}
    auto worldToView=XMMatrixInverse(nullptr,world)*viewWorld;
    bool selected=shortPart==shortSword;
    if(selected)worldToGripView=worldToView;
    if(selected && swordHand>=0 && codexOpen()){pass.hide=true;return true;}
    if(selected && swordDropped)viewWorld=gripMeshPose(fallingSword()*worldToView,gripOffset);
    else if(selected && swordHand>=0 && rig::arms[swordHand].valid){
      viewWorld=gripMeshPose(rig::arms[swordHand].weapon,gripOffset);
      swordWorld=rig::arms[swordHand].weapon*XMMatrixInverse(nullptr,worldToView);
      swordPoseValid=true;
    }else if(!climbPose && shiftValid){
      // Both native hilts use the same hip on this save. Anchor the two
      // meshes separately in the same space used by trackedHip().
      viewWorld=XMMatrixRotationX(1.05f)*XMMatrixTranslation(shortPart?.200f:-.200f,-.53f,.043f+rig::neckClearance)
                *rig::bodyTurn*XMMatrixTranslationFromVector(rig::lean);
    }
    if(active.world>=0 && active.world!=active.wvp && !climbPose && shiftValid){
      // Keep the original mesh and material. Preserve the length and width
      // while adding relief across the thinnest local axis of the metal.
      auto posedWorld=viewWorld*XMMatrixInverse(nullptr,worldToView);
      pass.savedProp=worldCols;pass.movedProp=true;propCamera=worldToView;
      XMStoreFloat4x4(&pass.posedProp,XMMatrixTranspose(posedWorld));
      if(meshVertices==107 || meshVertices==128 || meshVertices==347)
        viewWorld=XMMatrixScaling(shortPart?1.65f:1.5f,1,1)*viewWorld;
      if(simulationSession){
        static unsigned shown=0;
        unsigned bit=1u<<(meshVertices%29);
        if(!(shown&bit)){shown|=bit;note("native relief draw %u world=%d",meshVertices,active.world);}
      }
    }
  }
  if(firstPerson && !reflected && !localSkinBatch && active.bones>=0 && owner && !recoil::responses.empty()){
    recoil::impactCamera=XMMatrixInverse(nullptr,world)*viewWorld;
    recoil::cameraFrame=drawFrame;
  }
  auto reactionView=viewWorld;
  bool falling=firstPerson && shiftValid && !reflected && !localSkinBatch && !pass.playerSkin && owner && !ezioPart() &&
      recoil::reactionDraw(dev,active.bones,world,reactionView,meshVertices,pass);
  if(!falling && firstPerson && shiftValid && !reflected && !localSkinBatch && active.bones>=0 && owner){
    // Check nearby animated body batches against the tracked open palms.
    if(hasSkinRoot){
      auto root=XMVector3TransformCoord(skinRoot,world);
      if(climbingView() && !ezioPart() && rig::length(root-XMLoadFloat3(&anchor))<3.6f){
        // Also catch split face/cloth batches whose root is not a pelvis.
        // Check occupied skin centres in the displayed view, not the chase view.
        auto skin=rig::mesh(dev,meshVertices);
        if(skin && active.bones+int(rig::bones*3)<=256){
          rig::Palette posed;
          if(SUCCEEDED(dev->GetVertexShaderConstantF(active.bones,&posed.row[0].x,rig::bones*3))){
            for(unsigned k=0;k<rig::bones;k++){
              auto &p=skin->centre[k];if(!p.w)continue;
              auto r=posed.row+3*k;
              auto bone=XMMatrixTranspose(XMMATRIX(XMLoadFloat4(r),XMLoadFloat4(r+1),XMLoadFloat4(r+2),XMVectorSet(0,0,0,1)));
              auto at=XMVector3TransformCoord(rig::vec(p.x,p.y,p.z),bone*viewWorld);
              if(rig::length(at-rig::lean)<.245f){pass.hide=true;return true;}
            }
          }
        }
      }
      if(rig::length(root-XMLoadFloat3(&anchor))>6.f && outsideEyes(XMVector3TransformCoord(skinRoot,viewWorld))){
        pass.hide=true;return true;
      }
      bool checkingGun=pistolAiming() && rig::arms[0].valid;
      const float surfaceDistance=rig::length(root-XMLoadFloat3(&anchor));
      // Establish co-motion before the guard reaches the hand. Never
      // increase the reach of the actual triangle sweep.
      bool pretrack=rig::trackingMelee() && !checkingGun && !codexOpen() && !chestWheelOpen() &&
          !climbPose && !pass.playerSkin && !ezioPart() && movingNpc::enabled();
      if(surfaceDistance<(checkingGun?18.f:(pretrack?3.65f:2.4f))){
        const auto *mesh=rig::mesh(dev,meshVertices);
        rig::Palette palette;
        if(mesh && active.bones+int(rig::bones*3)<=256 && SUCCEEDED(dev->GetVertexShaderConstantF(active.bones,&palette.row[0].x,rig::bones*3))){
          if(pretrack && surfaceDistance>=2.25f)
            movingNpc::associate(*mesh,palette,world,viewWorld);
          if(!checkingGun && !codexOpen() && !chestWheelOpen() && !climbPose && surfaceDistance<2.25f){
            auto token=movingNpc::enabled()?movingNpc::associate(*mesh,palette,world,viewWorld):0u;
            // Test the same recoil pose that is submitted to both eyes.
            // Keep association and camera inversion in unmodified world space.
            const auto& visibleBones=pass.responseRows ? pass.responsePose : palette;
            auto hit=rig::sampleSurface(dev,*mesh,visibleBones,reactionView);
            XMFLOAT3 torso{};
            bool body=!pass.playerSkin && !ezioPart() && rig::trackingMelee() &&
              recoil::locate(*mesh,palette,world,torso);

            if(token){
              auto actor=movingNpc::surface(token,hit);
              if(firstPerson && body && actor && actor->combatObserved && !swordAcrossChest()){
                auto gauge=movingNpc::listeners::gaugeOf(*actor);
                if(gauge && int(movingNpc::field(gauge,8))>0)
                  bladeGuard::observe(actor->pos,XMMatrixInverse(nullptr,world)*viewWorld);
              }
              if(firstPerson && rig::trackingMelee() && !pass.playerSkin && !ezioPart())
                movingNpc::skin.observe(token,*mesh,palette,world);
            }
            for(int side=0;side<2;side++){
              if(hit.hand[side]){
                if(simulationSession && !touchingCharacter(side))note("palm surface contact hand=%d",side);
                touchUntil[side]=GetTickCount64()+130;
              }
              if(hit.strike[side].sample && !pass.playerSkin && !ezioPart()){
                auto toWorld=XMMatrixInverse(nullptr,viewWorld)*world;
                auto candidate=hit.strike[side];
                candidate.motionToken=token;
                const auto& sweep=rig::contacts[side];
                if(sweep.moving && sweep.count && candidate.sample<=sweep.count){
                  const auto& edge=sweep.samples[candidate.sample-1];
                  auto line=edge.end-edge.start;
                  float u=std::clamp(rig::dot3(XMLoadFloat3(&candidate.point)-edge.start,line)/
                    std::max(1.e-6f,rig::dot3(line,line)),0.f,1.f);
                  auto delta=XMVectorLerp(sweep.samples[sweep.count-1].start-sweep.previous.start,
                                          sweep.samples[sweep.count-1].end-sweep.previous.end,u);
                  XMStoreFloat3(&candidate.travel,XMVector3TransformNormal(delta,toWorld));
                }
                if(!sweep.count && rig::fists[side].moving){
                  const auto &f=rig::fists[side];
                  XMStoreFloat3(&candidate.travel,XMVector3TransformNormal(f.to-f.from,toWorld));
                }
                candidate.hasTorso=body;
                candidate.torso=torso;
                candidate.meshKey=recoil::key(*mesh);
                candidate.observedFrame=drawFrame;
                candidate.observedMs=GetTickCount64();
                XMStoreFloat3(&candidate.drawOrigin,world.r[3]);
                XMStoreFloat3(&candidate.paletteOrigin,root);
                if(body && firstPerson && rig::strikingHand(side) &&
                   (sweep.count?sweep.kind==rig::meleeKind(side):fistClosed(side))){
                  XMFLOAT3 point;
                  XMStoreFloat3(&point,XMVector3TransformCoord(XMLoadFloat3(&candidate.point),toWorld));
                  candidate.actorKey=npcHit::resolveTarget(candidate,drawFrame,point.x,point.y,point.z);
                }
                if(rig::pending[side].earlier(candidate.sample,candidate.gap)){
                  movingNpc::skin.pending[side].clear();
                  if(!token && firstPerson && rig::strikingHand(side) && !pass.playerSkin && !ezioPart())
                    movingNpc::skin.observe(0,*mesh,palette,world,side);
                }
                rig::pending[side].merge(candidate,toWorld,meshVertices);
                // A buzz needs only a geometric crossing. Keep merging all
                // draws for identity checks, without replaying the feedback.
                auto &stroke=rig::contacts[side];
                bool moving=stroke.count?stroke.moving:rig::fists[side].moving;
                if(rig::pending[side].sample && !rig::enteredFrame[side] &&
                   rig::gates[side].update(true,moving,candidate.observedMs)){
                  rig::enteredFrame[side]=true;
                  if(stroke.count)weaponTouchUntil=candidate.observedMs+110;
                  meleeFeedback(side,!stroke.count);
                  if(simulationSession)note("melee crossing frame=%llu hand=%d kind=%d",
                    drawFrame,side,stroke.count?stroke.kind:0);
                }
              }
            }
          }
          if(checkingGun)for(unsigned k=0;k<rig::bones;k++){
            const auto &p=mesh->centre[k];
            if(!p.w || p.z<.74f || p.z>1.78f || fabsf(p.x)>.64f || fabsf(p.y)>.35f)continue;
            auto native=XMMatrixTranspose(XMMATRIX(XMLoadFloat4(&palette.row[k*3]),XMLoadFloat4(&palette.row[k*3+1]),XMLoadFloat4(&palette.row[k*3+2]),XMVectorSet(0,0,0,1)));
            auto at=XMVector3TransformCoord(rig::vec(p.x,p.y,p.z),native*viewWorld);
            if(checkingGun){
              auto sight=rig::leftGunSight();
              auto dir=rig::unit(sight.end-sight.start);
              float along=rig::dot3(at-sight.start,dir);
              if(along>.30f && along<gunSightDistance && rig::length(at-sight.start-dir*along)<.16f){
                gunSightDistance=along;
                gunSightUntil=GetTickCount64()+100;
              }
            }

          }
        }
      }
    }
  }
  if(!pass.playerSkin)viewWorld=reactionView;
  if(pass.playerSkin && early!=rig::EarlyPart::None){
    pass.trackedSkin=rig::youngRig(dev,meshVertices,active.bones,viewWorld,pass.saved,pass.hasArms,early);
  }else if(pass.playerSkin && climbPose){
    auto levelView=nativeView*rig::swing(gameUp,XMVectorSet(0,1,0,0))*XMMatrixRotationY(-compensation);
    auto forwardInView=XMVector3TransformNormal(actorForward,levelView);
    // A raised native wrist renews the hold after vertical motion stops.
    auto m=rig::mesh(dev,meshVertices);
    pass.hasArms=pass.bracerSide>=0;
    if(m && active.bones+int(rig::bones*3)<=256){
      rig::Palette nativePose;
      bool sampled=false;
      for(unsigned i=0;i<rig::bones;i++){
        const auto &centre=m->centre[i];
        if(!rig::transform(centre))continue;
        pass.hasArms=true;
        if(centre.z>=.98f || fabsf(centre.x)<.38f)continue;
        // The bracer hangs well below the hand on a low ledge. Check
        // the native finger position against the unshifted eye instead.
        if(!sampled && FAILED(dev->GetVertexShaderConstantF(active.bones,&nativePose.row[0].x,rig::bones*3)))break;
        sampled=true;
        auto rows=nativePose.row+3*i;
        auto bone=XMMatrixTranspose(XMMATRIX(XMLoadFloat4(rows),XMLoadFloat4(rows+1),
            XMLoadFloat4(rows+2),XMVectorSet(0,0,0,1)));
        auto finger=XMVector3TransformCoord(rig::vec(centre.x,centre.y,centre.z),bone*viewWorld);
        float forward=-XMVectorGetZ(finger);
        int side=centre.x>0?0:1;
        if(climbHeld(side) && XMVectorGetY(finger)>-.48f)
          rig::supportDepth[side].observe(forward+XMVectorGetZ(rig::lean),GetTickCount64());
        if(XMVectorGetY(finger)>-.48f && forward>.14f && forward<1.f)
          climbPoseUntil=GetTickCount64()+400;
      }
    }
    if(!pass.hasArms && (rig::sleeveDraw(meshVertices) || meshVertices==469 || meshVertices==281))pass.hasArms=true;
    if(!pass.hasArms){pass.hide=true;return true;}
    if(m && pass.hasArms)pass.trackedSkin=rig::adjustLedgeGrip(dev,*m,active.bones,viewWorld,pass.saved,pass.bracerSide,forwardInView);
  }else if(pass.playerSkin){
    // The tunic and shoulder pieces share the same native palette frame.
    // Move each complete panel as a unit, retaining its original skin weights.
    bool torso=meshVertices==126 || meshVertices==1651 || meshVertices==266 ||
      meshVertices==379 || meshVertices==486 || meshVertices==1422 || meshVertices==630 || meshVertices==573 ||
      meshVertices==270 || meshVertices==136 || meshVertices==263 || meshVertices==857 ||
      meshVertices==132 || meshVertices==130 || meshVertices==972 || meshVertices==943 || meshVertices==81;
    if((robe==rig::FirstRobe::LeftArm && meshVertices==290) ||
       (meshVertices==281 && meshTriangles==415)){
      pass.hasArms=pass.trackedSkin=rig::fitRobeHand(dev,meshVertices,active.bones,viewWorld,pass.saved,meshVertices==290?0:1);
    }else if(robe==rig::FirstRobe::LeftArm || robe==rig::FirstRobe::RightArm){
      // These sleeves and bare hands share full-height model bind space.
      // youngRig's doublet path retains native weights and solves each joint.
      pass.trackedSkin=rig::youngRig(dev,meshVertices,active.bones,viewWorld,pass.saved,pass.hasArms,rig::EarlyPart::Doublet);
    }else if(waist>=0){
      if(!fitBelt(dev,waist,active.bones,pass,viewWorld)){pass.hide=true;return true;}
    }else if(rig::bootBatch(meshVertices,meshTriangles)){
      pass.trackedSkin=rig::legs(dev,meshVertices,active.bones,viewWorld,pass.saved);
    }else if(rig::fitUpperLegs(dev,meshVertices,active.bones,viewWorld,pass.saved)){
      pass.trackedSkin=true;
    }else if((robe==rig::FirstRobe::Torso || (torso && ezioPart())) && hasSkinRoot){
      XMFLOAT4 base[3];
      if(SUCCEEDED(dev->GetVertexShaderConstantF(active.bones,&base[0].x,3))){
        auto bind=XMMatrixTranspose(XMMATRIX(XMLoadFloat4(base),XMLoadFloat4(base+1),XMLoadFloat4(base+2),XMVectorSet(0,0,0,1)));
        float determinant=XMVectorGetX(XMMatrixDeterminant(bind));
        if(determinant>.85f && determinant<1.15f){
          auto inverseBind=XMMatrixInverse(nullptr,bind);
          if(meshVertices==1422 || meshVertices==630 || meshVertices==1651 || meshVertices==486){
            torsoFromWorld=inverseBind;torsoFrame=drawFrame;
          }
          viewWorld=inverseBind*rig::shoulderFrame();
          // Keep the local clothing rigid in bind space. Native animation
          // otherwise moves each weighted panel a second time after a swing.
          if(active.bones+int(rig::bones*3)<=256 &&
             SUCCEEDED(dev->GetVertexShaderConstantF(active.bones,&pass.saved.row[0].x,rig::bones*3))){
            rig::Palette fixed{};
            for(unsigned k=0;k<rig::bones;k++)for(unsigned j=0;j<3;j++)fixed.row[3*k+j]=base[j];
            pass.trackedSkin=SUCCEEDED(dev->SetVertexShaderConstantF(active.bones,&fixed.row[0].x,rig::bones*3));
          }
        }
      }
    }else viewWorld*=rig::bodyTurn*XMMatrixTranslationFromVector(rig::lean);
    if(!pass.trackedSkin)pass.trackedSkin=rig::apply(dev,meshVertices,active.bones,viewWorld,pass.saved,pass.bracerSide,pass.hasArms);
#ifdef AC2VR_CONTACT_TRIAL
    // The normal tracked rig and rigid torso remain visible. Do not draw an
    // untracked native arm over the controller pose during a reaction.
    if(contactPoseActive() && !pass.trackedSkin && (pass.bracerSide>=0 ||
       rig::sleeveDraw(meshVertices) || meshVertices==469 || meshVertices==281)){
      pass.hide=true;return true;
    }
#endif
  }
  pass.useView=material.view>=0 && SUCCEEDED(dev->GetPixelShaderConstantF(material.view,&pass.originalView._11,material.viewRows));
  pass.useInverse=material.inverse>=0 && SUCCEEDED(dev->GetPixelShaderConstantF(material.inverse,&pass.originalInverse._11,material.inverseRows));
  pass.useEye=material.eye>=0 && SUCCEEDED(dev->GetPixelShaderConstantF(material.eye,&pass.originalEye.x,1));
  pass.useDepth=material.reflection>=0 && material.reverseProjection>=0 && SUCCEEDED(dev->GetPixelShaderConstantF(material.reverseProjection,&pass.savedDepth.x,1));
  if(pass.useDepth){pass.eyeDepth=pass.savedDepth;pass.eyeDepth.z=-c;pass.eyeDepth.w=-z;}
  pass.useVertexEye=material.reflection>=0 && active.eye>=0 && SUCCEEDED(dev->GetVertexShaderConstantF(active.eye,&pass.vertexEye.x,1));
  static bool sawWater=false,sawSky=false;
  if(!sawWater && pass.useEye && pass.useView){sawWater=true;note("per-eye reflection view and eye position active");}
  if(!sawSky && material.sky){sawSky=true;note("world-oriented stereo sky dome active");}
  XMMATRIX worldView=XMMatrixIdentity();
  if(pass.useView || pass.useInverse || pass.useEye || pass.useVertexEye)
    worldView=pass.movedProp?propCamera:XMMatrixInverse(nullptr,world)*viewWorld;
  for (int i = 0; i < 2; i++) {
    XMMATRIX invEye=material.sky?skyInverse[i]:eyeInverse[i];
    auto f=eyeFov[i];
    float l=f.x,r=f.y,down=f.z,up=f.w;
    XMMATRIX proj(2 / (r - l), 0, 0, 0, 0, 2 / (up - down), 0, 0,
                  (r + l) / (r - l), (up + down) / (up - down), -c, -1, 0, 0, z,
                  0);
    if(reflected){
      auto mirror=XMMatrixScaling(1,-1,1);
      invEye=mirror*invEye*mirror;
      static bool reported=false;if(!reported){note("water reflection geometry submitted separately for both eyes");reported=true;}
    }
    auto mvp = viewWorld * invEye * proj;
    if(pass.useEye || pass.useView || pass.useInverse){
      auto view=worldView*invEye;
      auto inverse=XMMatrixInverse(nullptr,view);
      XMStoreFloat4x4(&pass.pixelView[i],XMMatrixTranspose(view));
      XMStoreFloat4x4(&pass.pixelInverse[i],XMMatrixTranspose(inverse));
      XMStoreFloat4(&pass.eyePosition[i],inverse.r[3]);
      pass.eyePosition[i].w=pass.originalEye.w;
    }
    XMStoreFloat4x4(&pass.matrix[i], XMMatrixTranspose(mvp));
    if (pass.playerSkin) {
      // Clip non-arm skin below the tracked eye line, including on a mantle.
      auto plane=XMVectorSet(0,-1,0,XMVectorGetY(rig::lean)-.18f);
      auto invViewProj=XMMatrixInverse(nullptr,invEye*proj);
      if(pass.hasArms){
        // Mixed hand/face palettes bypass the neck cut. Remove just the
        // near-eye sliver in each eye's own space, preserving visible hands.
        plane=XMVectorSet(0,0,-1,climbingView()?-.115f:-.075f);
        invViewProj=XMMatrixInverse(nullptr,proj);
      }
      XMStoreFloat4(&pass.neckClip[i],
                    XMPlaneTransform(plane, XMMatrixTranspose(invViewProj)));
    }
  }
  return true;
}
#include <string>
#include "codex.inc"
#include "wrist_hud.inc"
template <class Draw> static HRESULT drawOverlay(Dev *d, Draw draw) {
  if (!render || !stereoDraws || d != primary)
    return draw();
  DWORD alpha = 0, z = 0;
  d->GetRenderState(D3DRS_ALPHABLENDENABLE, &alpha);
  d->GetRenderState(D3DRS_ZENABLE, &z);
  if (!alpha || !active.overlay)
    return draw();
  // Preserve native assembly of notification textures and masks off screen.
  ComPtr<IDirect3DSurface9> target;
  if(FAILED(d->GetRenderTarget(0,&target)) || target.Get()!=sceneOutput)return draw();
  ComPtr<IDirect3DBaseTexture9> tex;
  d->GetTexture(0, &tex);
  if (tex && tex->GetType() == D3DRTYPE_TEXTURE) {
    D3DSURFACE_DESC desc{};
    static_cast<IDirect3DTexture9 *>(tex.Get())->GetLevelDesc(0, &desc);
    if (desc.Usage & D3DUSAGE_RENDERTARGET)
      return draw();
  }
  if(cleanReady && !cleanComposited){
    ComPtr<IDirect3DSurface9> target;d->GetRenderTarget(0,&target);
    if(target.Get()==sceneOutput)copyLitScene(d);
  }
  D3DVIEWPORT9 old{};
  if (FAILED(d->GetViewport(&old)) || old.Width != frameW ||
      old.Height != frameH)
    return draw();
  HRESULT captured=S_OK;
  if((firstPerson || (owner && shiftValid)) && captureHud(d,draw,old,captured))return captured;
  RECT clip{};
  DWORD clipped = 0;
  d->GetRenderState(D3DRS_SCISSORTESTENABLE, &clipped);
  if (clipped)
    d->GetScissorRect(&clip);
  HRESULT result = S_OK;
  for (int eye = 0; eye < 2; eye++) {
    D3DVIEWPORT9 v = old;
    float left = tanf(eyes[eye].fov.angleLeft),
          right = tanf(eyes[eye].fov.angleRight);
    const float half = frameW * .5f;
    // Keep the full menu inside each asymmetric eye frustum. Centre on
    // the optical axis, including runtimes with uneven vertical FoV.
    const float cx=std::clamp(-left/(right-left),.01f,.99f);
    const float up=tanf(eyes[eye].fov.angleUp), down=tanf(eyes[eye].fov.angleDown);
    const float cy=std::clamp(up/(up-down),.01f,.99f);
    // The title artwork sits left of centre within its source canvas.
    // Fit the same canvas width into both eyes to avoid a size disparity.
    const float ax=owner?.50f:poseLimits::titleAnchor(desktopW,frameW,.497f);
    const float ay=owner?.50f:poseLimits::titleAnchor(desktopH,frameH,.456f);
    float span=owner?.70f:.79f;
    for(int n=0;n<2;n++){
      const float l=tanf(eyes[n].fov.angleLeft),r=tanf(eyes[n].fov.angleRight);
      float centre=std::clamp(-l/(r-l),.01f,.99f);
      span=std::min(span,std::min(centre/ax,(1.f-centre)/(1.f-ax)));
    }
    v.Width = DWORD(half * span);
    v.Height = DWORD(v.Width * (float)frameH / frameW);
    v.X = DWORD(eye * half + std::clamp(half * cx - ax*v.Width,0.f,half-v.Width));
    v.Y = DWORD(std::clamp(frameH*cy-ay*v.Height,0.f,float(frameH-v.Height)));
    if (clipped) {
      RECT rect{LONG(v.X + clip.left * v.Width / (float)frameW),
                LONG(v.Y + clip.top * v.Height / (float)frameH),
                LONG(v.X + clip.right * v.Width / (float)frameW),
                LONG(v.Y + clip.bottom * v.Height / (float)frameH)};
      d->SetScissorRect(&rect);
    }
    d->SetViewport(&v);
    result = draw();
    if (FAILED(result))
      break;
  }
  if (clipped)
    d->SetScissorRect(&clip);
  d->SetViewport(&old);
  return result;
}
struct SamplingCoordinates {
  Dev *dev;int reg=-1;XMFLOAT4 original{};
  explicit SamplingCoordinates(Dev* d):dev(d){
    if(material.screenUV<0 || !sceneOutput || !onLargeTarget)return;
    if(FAILED(dev->GetPixelShaderConstantF(material.screenUV,&original.x,1)))return;
    XMFLOAT4 scaled=original;
    if(fabsf(fabsf(scaled.x)*desktopW-1.f)<.01f)scaled.x*=float(desktopW)/frameW;
    if(fabsf(fabsf(scaled.y)*desktopH-1.f)<.01f)scaled.y*=float(desktopH)/frameH;
    if(memcmp(&scaled,&original,sizeof(scaled)) && SUCCEEDED(dev->SetPixelShaderConstantF(material.screenUV,&scaled.x,1)))reg=material.screenUV;
  }
  ~SamplingCoordinates(){if(reg>=0)dev->SetPixelShaderConstantF(reg,&original.x,1);}
};
template <class Draw> static HRESULT drawBoth(Dev *d, Draw draw) {
  SamplingCoordinates sampling(d);
  StereoPass pass;
  if (!plan(d, pass))
    return drawOverlay(d, draw);
  if (pass.hide)
    return S_OK;
  ComPtr<IDirect3DVertexBuffer9> originalStream;
  UINT originalOffset=0,originalStride=0;
  if(pass.frozenPanel){
    if(FAILED(d->GetStreamSource(0,&originalStream,&originalOffset,&originalStride)) ||
       originalStride!=cloth.stride || FAILED(d->SetStreamSource(0,cloth.frozen.Get(),0,cloth.stride)))return S_OK;
    usingBladeStream=true;
  }else if(pass.trackedSkin && pass.bracerSide>=0)
    usingBladeStream=rig::bindBlade(d,meshVertices,pass.bracerSide,originalStream,originalOffset,originalStride);
  else if(pass.trackedSkin && !climbPose && rig::sleeveDraw(meshVertices))
    usingBladeStream=rig::bindSleeve(d,meshVertices,active.bones,originalStream,originalOffset,originalStride);
  HRESULT hr = S_OK;
  if(pass.responseRows && !pass.trackedSkin)d->SetVertexShaderConstantF(active.bones,&pass.responsePose.row[0].x,pass.responseRows);
  if(pass.movedProp)d->SetVertexShaderConstantF(active.world,&pass.posedProp._11,3);
  BOOL nativeSkyFlatten=FALSE;
  bool keepSkyDome=material.sky && active.flattenSky>=0 &&
    SUCCEEDED(d->GetVertexShaderConstantB(active.flattenSky,&nativeSkyFlatten,1)) && nativeSkyFlatten;
  if(keepSkyDome){
    BOOL disabled=FALSE;d->SetVertexShaderConstantB(active.flattenSky,&disabled,1);
    static bool logged=false;if(!logged){logged=true;note("preserving sky dome during Animus transition");}
  }
  DWORD clipMask = 0;
  float savedPlane[4]{};
  bool clip = pass.playerSkin &&
              SUCCEEDED(d->GetRenderState(D3DRS_CLIPPLANEENABLE, &clipMask)) &&
              SUCCEEDED(d->GetClipPlane(0, savedPlane));
  for (int i = 0; i < 2; i++) {
    auto vp = pass.vp;
    vp.Width /= 2;
    vp.X += i * vp.Width;
    if (clip) {
      d->SetClipPlane(0, &pass.neckClip[i].x);
      d->SetRenderState(D3DRS_CLIPPLANEENABLE, clipMask | 1);
    }
    if(pass.useDepth)d->SetPixelShaderConstantF(material.reverseProjection,&pass.eyeDepth.x,1);
    if(pass.useVertexEye){auto eye=pass.eyePosition[i];eye.w=pass.vertexEye.w;d->SetVertexShaderConstantF(active.eye,&eye.x,1);}
    if(pass.useEye)d->SetPixelShaderConstantF(material.eye,&pass.eyePosition[i].x,1);
    if(pass.useView)d->SetPixelShaderConstantF(material.view,&pass.pixelView[i]._11,material.viewRows);
    if(pass.useInverse)d->SetPixelShaderConstantF(material.inverse,&pass.pixelInverse[i]._11,material.inverseRows);
    if (FAILED(hr = d->SetViewport(&vp)) ||
        FAILED(hr = d->SetVertexShaderConstantF(active.wvp, &pass.matrix[i]._11,
                                                4)) ||
        FAILED(hr = (whiteRobes::active() && pass.playerSkin && pass.bracerSide<0 ? S_OK : draw())))
      break;
    if(i==1 && pass.trackedSkin && meshVertices==84 && rig::triangleCount==130 && !climbPose)
      rightHandDrawn=true;
  }
  if(pass.responseRows && !pass.trackedSkin)d->SetVertexShaderConstantF(active.bones,&pass.saved.row[0].x,pass.responseRows);
  if(pass.movedProp)d->SetVertexShaderConstantF(active.world,&pass.savedProp._11,3);
  if(keepSkyDome)d->SetVertexShaderConstantB(active.flattenSky,&nativeSkyFlatten,1);
  if(usingBladeStream){d->SetStreamSource(0,originalStream.Get(),originalOffset,originalStride);usingBladeStream=false;}
  if(pass.useDepth)d->SetPixelShaderConstantF(material.reverseProjection,&pass.savedDepth.x,1);
  if(pass.useVertexEye)d->SetVertexShaderConstantF(active.eye,&pass.vertexEye.x,1);
  if(pass.useEye)d->SetPixelShaderConstantF(material.eye,&pass.originalEye.x,1);
  if(pass.useView)d->SetPixelShaderConstantF(material.view,&pass.originalView._11,material.viewRows);
  if(pass.useInverse)d->SetPixelShaderConstantF(material.inverse,&pass.originalInverse._11,material.inverseRows);
  d->SetVertexShaderConstantF(active.wvp, &pass.original._11, 4);
  if(pass.trackedSkin)d->SetVertexShaderConstantF(active.bones,&pass.saved.row[0].x,rig::bones*3);
  d->SetViewport(&pass.vp);
  if (clip) {
    d->SetClipPlane(0, savedPlane);
    d->SetRenderState(D3DRS_CLIPPLANEENABLE, clipMask);
  }
  if (SUCCEEDED(hr))
    ++stereoDraws;
  return hr;
}
static HRESULT WINAPI onIndexed(Dev *d, D3DPRIMITIVETYPE t, INT base, UINT min,
                                UINT vertices, UINT start, UINT count) {
  meshVertices = vertices;
  rig::firstVertex=base+int(min);
  meshTriangles = count;
  rig::indexStart=start;rig::indexMinimum=min;
  rig::triangleCount=t==D3DPT_TRIANGLELIST?count:0;
  static bool seen = false;
  if (!seen) {
    note("indexed caller %p", d);
    seen = true;
  }
  return drawBoth(
      d, [&] { return indexed(d,t,usingBladeStream?-INT(min):base,min,vertices,start,count); });
}
static HRESULT WINAPI onPrimitive(Dev *d, D3DPRIMITIVETYPE t, UINT start,
                                  UINT count) {
  meshVertices = meshTriangles = rig::triangleCount = 0;
  return drawBoth(d, [&] { return primitive(d, t, start, count); });
}
// Consume the winning surface once, before changing either controller pose.
static void finishContacts(){
  auto now=GetTickCount64();
  for(int i=0;i<2;i++){
    auto hit=rig::pending[i];rig::pending[i]={};
    auto &s=rig::contacts[i];
    bool unarmed=!s.count;
    bool moving=unarmed?rig::fists[i].moving:s.moving;
    bool pulse=rig::enteredFrame[i];rig::enteredFrame[i]=false;
    if(!hit.sample)rig::gates[i].update(false,false,now);
    const bool tracking=movingNpc::enabled();
    const bool melee=firstPerson && (unarmed ? fistClosed(i) && rig::fists[i].stamp :
        s.kind && s.kind==rig::meleeKind(i));
    const float speed=unarmed?rig::fists[i].speed:s.speed;
    if(tracking && melee && moving)
      movingNpc::skin.resolve(hit,i);
    const unsigned entry=tracking?movingNpc::processContact(hit,i,unarmed?0:s.kind,
        speed,moving,pulse):0;
    // A scenery pulse may consume the general haptic gate just before the
    // character entry. The actor gate already requires separation to rearm.
    const bool actorEntry=entry && melee && hit.motionToken==entry && !hit.ambiguous &&
        std::isfinite(speed) && speed>0 && movingNpc::listeners::active();
    if((pulse || actorEntry) && moving && melee)
    {
      if(unarmed){
        if(actorEntry)meleeFeedback(i,true);
        continue;
      }
      static npcHit::Delivery delivery;
      LARGE_INTEGER attempt{};QueryPerformanceCounter(&attempt);
      bool submitted=npcHit::contactReady(tracking,pulse,hit.motionToken,entry)
          && delivery.send(hit,drawFrame,now,i,speed);
      bool lethal=false,damaged=false,gameOwned=false;
      const bool direct=!submitted && !npcHit::provider.load() && tracking &&
          actorEntry && movingNpc::listeners::strike(entry,lethal,damaged,gameOwned);
      if(direct && gameOwned){
        // The game will animate this recipient on its next update. Clear any
        // interrupted additive recoil from an earlier fallback contact.
        auto& poses=recoil::responses;
        poses.erase(std::remove_if(poses.begin(),poses.end(),[entry](const auto& f){
          return f.world==movingNpc::world && f.token==entry && !f.lethal;
        }),poses.end());
      }else if(direct)recoil::beginReaction(entry,lethal,damaged,hit,speed);
      if(unarmed && simulationSession)note("VR fist hand=%d token=%u speed=%.2f direct=%d native=%d damaged=%d",i,entry,speed,direct,gameOwned,damaged);
      if(simulationSession)
        note("VR sword provider=%d owner=%llu submitted=%d trackedEntry=%u frame=%llu hand=%d observedMs=%llu attemptQpc=%lld first=%d direct=%d",npcHit::provider.load()!=nullptr,hit.actorKey,submitted,entry,hit.observedFrame,i,hit.observedMs,attempt.QuadPart,firstPerson,direct);
    }
    if(!pulse)continue;

    if(simulationSession)note("VR impact hand=%d kind=%d sample=%d world=%.3f,%.3f,%.3f vertices=%u tri=%u tracked=%u owner=%llu",
      i,unarmed?0:s.kind,hit.sample,hit.point.x,hit.point.y,hit.point.z,hit.vertices,hit.triangle,entry,hit.actorKey);
  }
}
static void installStereoVisibility();
template <class Submit> static HRESULT framePresent(Dev *d, Submit submit) {
  static bool seen = false;
  if (!seen) {
    note("present caller %p primary %p", d, primary);
    seen = true;
  }
  if (d != primary)
    return submit();
  if (!attempted || headsetRetryDue()) {
    ComPtr<IDirect3DSurface9> back;
    if (SUCCEEDED(d->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &back))) {
      D3DSURFACE_DESC desc{};
      back->GetDesc(&desc);
      frameW = desc.Width;
      frameH = desc.Height;
      if (!attempted)
        note("game buffer %ux%u format=%u", frameW, frameH, desc.Format);
      attempted = true;
      started = startXR(frameW, frameH);
      if(started)installStereoVisibility();
      if(started && !setupLargeTargets(d)){releaseLargeTargets();frameW=desc.Width;frameH=desc.Height;}
    }
  }
  // Resolve the completed scene before the potentially blocking XR copy.
  // Keep the current view's anchor valid until both eyes have been submitted.
  ++drawFrame;
  uintptr_t nextOwner = 0;
  XMFLOAT3 nextAnchor{};
  bool validOwner = playerEye(nextAnchor, nextOwner);
  if(!validOwner || nextOwner!=owner)updateInteractionView(false,false,GetTickCount64());
  if(movingNpc::enabled())movingNpc::update(validOwner ? nextOwner : 0);
  if(validOwner && owner==nextOwner && firstPerson && !shopVisible() && !climbPose && !codexOpen() &&
     !chestWheelOpen() && !pistolAiming() && itemHand<0)finishContacts();
  else {rig::clearContacts();}
  recoil::updateReactions();

  if(started){
    if(stereoDraws){storeLitScene(d);copyLitScene(d);}
    finishXR(d,stereoDraws);
  }
  if(validOwner)anchor=nextAnchor;
  hudWritten=false;
  cleanReady=cleanComposited=litWritten=false;
  litStart=litRank=bestRank=0;
  if (!validOwner || owner != nextOwner) {
    resetBelt();cloth.frozen.Reset();torsoFrame=0;shiftValid = false;touchUntil[0]=touchUntil[1]=weaponTouchUntil=gunSightUntil=0;
    rig::havePalms=false;
    rig::legTime=0;if(owner)rig::meshes.clear();
    resetBodyPose();
  }
  else if (haveNext) {
    shift = nextShift;
    shiftValid = true;
  }
  owner = validOwner ? nextOwner : 0;
  haveNext = false;
  localSkinBatch = false;
  static bool keyBefore = false;
  bool keyNow = (GetAsyncKeyState(VK_F2) & 0x8000) != 0;
  if (keyNow && !keyBefore)
    toggleCamera();
  keyBefore = keyNow;
  auto hr = submit();
  // The Animus can submit 3D draws before the player exists. Keep the
  // follow view available while gameplay tracking waits for a valid actor.
  render = started && SUCCEEDED(hr) && beginXR();
  if(render)cacheEyeTransforms();
  updateClimbPose(render && firstPerson && shiftValid && validOwner);
  // A sparse view or a missed XR frame is not a camera-mode change.
  if(!firstPerson || resetFollow || !shiftValid || !validOwner){
    resetFollow=false;
    haveYaw=false;compensation=0;autoUntil=0;
  }
  correctThisFrame=firstPerson && (GetTickCount64()<autoUntil || climbingView());
#ifdef AC2VR_CONTACT_TRIAL
  correctThisFrame=correctThisFrame || (firstPerson && contactYawActive());
#endif
  yawSampled=false;rightHandDrawn=false;
  if((!render || !owner) && bookOpen)codexToggle();
  bladeFrame(render && firstPerson && shiftValid && !codexOpen() && !shopVisible(),owner);
  if(!validOwner || !firstPerson)resetBodyPose();
  if(render && owner && firstPerson){
    rig::frame(playerGround-anchor.z);
    rig::finishVisualFrame();
  }
  else rig::havePalms=false;
  bladeGuard::publish(render && owner && firstPerson && shiftValid && !climbingView() &&
     !shopVisible() && !codexOpen() && !chestWheelOpen() && !pistolAiming());
  movingNpc::listeners::incoming::publish();
  for(int i=0;i<2;i++)rig::sampleContact(i,render && owner && firstPerson && !climbPose && !codexOpen() && !chestWheelOpen());
  if(simulationSession && render && owner && firstPerson && rig::arms[0].valid && rig::arms[1].valid){
    static ULONGLONG reportPose;
    if(GetTickCount64()>=reportPose){
      reportPose=GetTickCount64()+250;
      auto a=rig::arms[0].weapon.r[3],b=rig::arms[1].weapon.r[3];
      note("rig sample palms=%.5f,%.5f,%.5f,%.5f,%.5f,%.5f",XMVectorGetX(a),XMVectorGetY(a),XMVectorGetZ(a),XMVectorGetX(b),XMVectorGetY(b),XMVectorGetZ(b));
    }
  }
  if(render && owner){updateHover();codexPose();}
  gunSightDistance=18.f;
  if(!pistolAiming())gunSightUntil=0;
  stereoDraws = 0;
  return hr;
}
using ChainPresent = HRESULT(WINAPI *)(IDirect3DSwapChain9 *, const RECT *,
                                       const RECT *, HWND, const RGNDATA *,
                                       DWORD);
static ChainPresent chainPresent;
static thread_local bool inPresent = false;
static HRESULT WINAPI onChainPresent(IDirect3DSwapChain9 *sc, const RECT *a,
                                     const RECT *b, HWND w, const RGNDATA *r,
                                     DWORD flags) {
  auto submit = [&] { return chainPresent(sc, a, b, w, r, flags); };
  if (inPresent)
    return submit();
  ComPtr<Dev> d;
  if (FAILED(sc->GetDevice(&d)))
    return submit();
  inPresent = true;
  auto hr = framePresent(d.Get(), submit);
  inPresent = false;
  return hr;
}
static HRESULT WINAPI onPresent(Dev *d, const RECT *a, const RECT *b, HWND w,
                                const RGNDATA *r) {
  auto submit = [&] { return present(d, a, b, w, r); };
  if (inPresent)
    return submit();
  inPresent = true;
  auto hr = framePresent(d, submit);
  inPresent = false;
  return hr;
}
static HRESULT WINAPI onReset(Dev *d, D3DPRESENT_PARAMETERS *pp) {
  if (d == primary) {
    if (started)
      finishXR(d, 0);
    render = false;
    rig::havePalms=false;
    resetBelt();cloth.frozen.Reset();torsoFrame=0;
    rig::meshes.clear();
    reflectionTexture.Reset();reflectionSurface.Reset();knownMainCamera=false;
    for(auto &part:swordParts)part.buffer.Reset();
    releaseLargeTargets();
    releaseCapture();
  }
  auto hr = reset(d, pp);
  if (d == primary && SUCCEEDED(hr)) {
    frameW = pp->BackBufferWidth;
    frameH = pp->BackBufferHeight;
    if(started && !setupLargeTargets(d)){releaseLargeTargets();frameW=pp->BackBufferWidth;frameH=pp->BackBufferHeight;}
  }
  return hr;
}
#include "device.inc"
static WNDPROC gameWindowProc;
static LRESULT CALLBACK onWindowMessage(HWND window, UINT msg, WPARAM w,
                                        LPARAM l) {
  if (msg == WM_DESTROY) {
    haveYaw=false;compensation=0;autoUntil=0;
    closeXR();
  }
  return CallWindowProcW(gameWindowProc, window, msg, w, l);
}
// Steam AC2 A4BA454B...  Main view preparation, immediately before the
// engine copies its six outward-facing planes into the visibility list.
// Keep projection and clipping intact. Only extend the local visibility
// volume, including behind the directed camera for nearby head turns.
using PrepareView = void (__thiscall *)(void *);
static PrepareView nativePrepare;
static void __fastcall prepareStereoView(void *view, void *) {
  nativePrepare(view);
  if (!render) return;
  auto data = static_cast<unsigned char *>(view);
  const auto &p = *reinterpret_cast<const XMFLOAT4X4 *>(data + 0xe0);
  if (!(p._11 > .1f && p._22 > .1f && p._34 == -1.f &&
        p._44 == 0.f && p._33 < -1.f && p._33 > -1.02f &&
        p._43 < -.03f && p._43 > -1.1f &&
        fabsf(p._22 / p._11 - 16.f/9.f) < .02f)) return;
  auto planes = reinterpret_cast<XMFLOAT4 *>(data + 0x180);
  for (int i=0; i<6; ++i) {
    auto &v=planes[i];
    if (!(fabsf(v.x*v.x+v.y*v.y+v.z*v.z-1.f)<.002f && std::isfinite(v.w))) return;
  }
  // Native dialogue varies the near clip from 10 cm to 1 m. Check
  // the camera against its original near plane to avoid cumulative expansion.
  auto &eye = *reinterpret_cast<XMFLOAT4 *>(data + 0x30);
  auto &n = planes[0];
  float distance = eye.x*n.x + eye.y*n.y + eye.z*n.z + n.w;
  if (!(fabsf(distance - p._43 / p._33) < .02f)) return;
  // The chase camera can face away from a whole street during head turns.
  // Keep a neighbourhood around the player in the visibility list, even
  // on the first frame after switching. Leave the far plane untouched.
  const bool immersive=firstPerson && owner && shiftValid;
  // The near plane faces back along the camera's Z axis in world space.
  // Derive yaw before drawing either eye, independent of draw order.
  if(immersive && !yawSampled && n.x*n.x+n.y*n.y>.012f){
    const float dx=eye.x-anchor.x,dy=eye.y-anchor.y,dz=eye.z-anchor.z;
    if(dx*dx+dy*dy+dz*dz<144.f)sampleYaw(atan2f(-n.x,-n.y));
  }
  // Use the original neighbourhood when the game camera follows the HMD.
  // Expand immediately for a turn, then ease back once the camera catches
  // up. Evaluate once per frame so both eyes and all passes agree.
  static float extra=0.f;
  static ULONGLONG stamp=0;
  static unsigned long long evaluated=~0ULL;
  if(!immersive){extra=0.f;stamp=0;evaluated=~0ULL;}
  else if(evaluated!=drawFrame){
    const auto now=GetTickCount64();
    const auto q=eyes[0].pose.orientation;
    const float hx=2*(q.w*q.y+q.x*q.z),hz=1-2*(q.x*q.x+q.y*q.y);
    const float yaw=fabsf(wrapYaw(atan2f(hx,hz)-originYaw+compensation));
    const float pitch=fabsf(2*(q.y*q.z-q.w*q.x));
    const float target=38.f*std::clamp((std::max(yaw,pitch)-.10f)/.65f,0.f,1.f);
    const float decay=stamp ? .045f*float(std::min<ULONGLONG>(now-stamp,80)) : 0.f;
    extra=std::max(target,extra-decay);
    stamp=now;evaluated=drawFrame;
  }
  const float margin=18.f+extra;
  for (int i=0; i<5; ++i) planes[i].w -= margin;
  if(simulationSession && immersive){
    static ULONGLONG nextReport=0;
    if(GetTickCount64()>=nextReport){
      note("first-person visibility margin=%.0f anchor=%.2f,%.2f,%.2f",margin,anchor.x,anchor.y,anchor.z);
      nextReport=GetTickCount64()+1000;
    }
  }
  static bool reported=false;
  if(!reported){reported=true;note("XR visibility volume extended");}
}
static void installStereoVisibility() {
  auto base = reinterpret_cast<unsigned char *>(GetModuleHandleW(nullptr));
  auto nt = reinterpret_cast<IMAGE_NT_HEADERS *>(base + reinterpret_cast<IMAGE_DOS_HEADER *>(base)->e_lfanew);
  if(nt->OptionalHeader.SizeOfImage < 0x11ee420) return;
  auto site = base + 0x11ee403;
  const unsigned char signature[]={0xe8,0x18,0x9a,0xf9,0xff,0x0f,0x28,0x86,0x80,1,0,0,0x0f,0x29,0x87,0xc0,0,0,0};
  if(memcmp(site,signature,sizeof signature))return;
  nativePrepare = reinterpret_cast<PrepareView>(base + 0x1187e20);
  DWORD prev;
  if(!VirtualProtect(site+1,4,PAGE_EXECUTE_READWRITE,&prev))return;
  auto displacement = reinterpret_cast<uintptr_t>(&prepareStereoView)-reinterpret_cast<uintptr_t>(site+5);
  memcpy(site+1,&displacement,4);
  FlushInstructionCache(GetCurrentProcess(),site,5);
  VirtualProtect(site+1,4,prev,&prev);
}
static HRESULT WINAPI onCreate(Factory *f, UINT adapter, D3DDEVTYPE type,
                               HWND hwnd, DWORD flags,
                               D3DPRESENT_PARAMETERS *pp, Dev **out) {
  // Device getters are required for the exact viewport and matrix active at
  // each draw.
  auto settings = *pp;
  settings.PresentationInterval = D3DPRESENT_INTERVAL_IMMEDIATE;
  HRESULT hr=E_FAIL;
  if(!started && displayOption(L"SharedGPU",1)){
    auto makeEx=reinterpret_cast<decltype(&Direct3DCreate9Ex)>(
        GetProcAddress(system9(),"Direct3DCreate9Ex"));
    ComPtr<IDirect3D9Ex> factory;
    if(makeEx && SUCCEEDED(makeEx(D3D_SDK_VERSION,&factory))){
      D3DDISPLAYMODEEX mode{sizeof(D3DDISPLAYMODEEX),settings.BackBufferWidth,
          settings.BackBufferHeight,settings.FullScreen_RefreshRateInHz,
          settings.BackBufferFormat,D3DSCANLINEORDERING_PROGRESSIVE};
      IDirect3DDevice9Ex* ex=nullptr;
      auto trial=settings;
      hr=factory->CreateDeviceEx(adapter,type,hwnd,flags & ~D3DCREATE_PUREDEVICE,
          &trial,trial.Windowed?nullptr:&mode,&ex);
      if(SUCCEEDED(hr)){
        settings=trial;
        *out=ex;
        extendedDevice=true;
        note("D3D9Ex queue limit 1 result=%lx",ex->SetMaximumFrameLatency(1));
      }else note("D3D9Ex unavailable %lx, using D3D9",hr);
    }
  }
  if(FAILED(hr)) hr = createDevice(f, adapter, type, hwnd, flags & ~D3DCREATE_PUREDEVICE,
                         &settings, out);
  if (FAILED(hr)) {
    note("immediate creation failed %lx; retrying original", hr);
    hr = createDevice(f, adapter, type, hwnd, flags, pp, out);
    if (FAILED(hr))
      return hr;
    settings = *pp;
  }
  *pp = settings;
  note("device %p requested %ux%u type=%u", *out, pp->BackBufferWidth,
       pp->BackBufferHeight, type);
  if (!started) {
    primary = *out;
    D3DCAPS9 caps{};
    if(SUCCEEDED(primary->GetDeviceCaps(&caps)) && (caps.TextureFilterCaps&D3DPTFILTERCAPS_MINFANISOTROPIC))
      worldAnisotropy=std::min<DWORD>(std::clamp(displayOption(L"Anisotropy",16),1,16),caps.MaxAnisotropy);
    attempted=true;
    started=startXR(pp->BackBufferWidth,pp->BackBufferHeight);
    if(started)installStereoVisibility();
    if(!started || !setupLargeTargets(primary)){
      releaseLargeTargets();frameW=pp->BackBufferWidth;frameH=pp->BackBufferHeight;
    }
    auto table = *reinterpret_cast<void ***>(primary);
    reset = (Reset)table[16];
    present = (Present)table[17];
    primitive = (Primitive)table[81];
    indexed = (Indexed)table[82];
    makeVS = (MakeVS)table[91];
    setVS = (SetVS)table[92];
    ComPtr<IDirect3DSwapChain9> chain;
    if (SUCCEEDED(primary->GetSwapChain(0, &chain)))
      hook(chain.Get(), 3, chainPresent, onChainPresent);
    *out = new GameDevice(primary);
    HWND window = settings.hDeviceWindow ? settings.hDeviceWindow : hwnd;
    if (window && !gameWindowProc)
      gameWindowProc = reinterpret_cast<WNDPROC>(SetWindowLongPtrW(
          window, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(onWindowMessage)));
    note("game device adapter installed");
  }
  return hr;
}
extern "C" Factory *WINAPI proxyCreate(UINT sdk) {
  auto fn =
      (decltype(&Direct3DCreate9))GetProcAddress(system9(), "Direct3DCreate9");
  if (!fn)
    return nullptr;
  auto f = fn(sdk);
  if (f)
    hook(f, 16, createDevice, onCreate);
  return f;
}
