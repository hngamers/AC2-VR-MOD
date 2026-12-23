#include <chrono>
struct WristBlade {
  XrQuaternionf previous{};
  XrTime time=0,lastFlick=0,lastSeen=0;
  int fast=0;
  bool extended=false,triggerHeld=false;
};
static WristBlade wrists[2];
float bladeExtension[2]{};
int swordHand=-1;
static XrTime swordSeen[2];
void swordPresent(bool isShort){swordSeen[isShort]=frame.predictedDisplayTime;}
static bool swordGrip[2]{};
static WORD selectKey=0x03;
static bool selectingNativeBlade=false,nativeAttackDown=false;
void bladePresent(int side){wrists[side].lastSeen=frame.predictedDisplayTime;}
static void bladeMouse(bool pressed){
  if(nativeWeaponButton(pressed || actionHeld[6] || pistolAttackPressed))bladeAttackPressed=nativeAttackDown=pressed;
}
enum class GunPhase {Idle,Aiming,Charging};
static GunPhase gunPhase=GunPhase::Idle;
bool pistolAiming(){return gunPhase!=GunPhase::Idle;}
bool wristPistolEquipped(){return pistolEquipped && swordHand<0;}
static bool previousFire;
static bool pistolReleasePending;
static ULONGLONG pistolChargeStarted;
static bool pistolFrame(bool active){
  const auto &h=hands[0];
  bool fire=h.trigger>(previousFire?.35f:.70f);
  auto now=GetTickCount64();
  if(!fire && pistolAttackPressed)pistolReleasePending=true;
  bool aim=active && pistolEquipped && (fire || h.squeeze>.70f || pistolAttackPressed) &&
           (h.grip.locationFlags&3)==3 && swordHand<0 && !chestWheelOpen();
  // AC II charges its selected weapon while the action is held. Release
  // the game input exactly once, including a lost pose or interrupted draw.
  if(pistolAttackPressed && (!aim || (pistolReleasePending && now-pistolChargeStarted>=850))){
    if(nativeWeaponButton(bladeAttackPressed || actionHeld[6])){
      pistolAttackPressed=false;
      pistolReleasePending=false;
      if(active && aim && !fire)contactPulse(0,.82f,58,"pistol-release");
      if(simulationSession)note("pistol input released, sight overlap=%d",gunTargetInSights());
    }
  }
  if(!aim){
    gunPhase=GunPhase::Idle;
  }else{
    if(!pistolAttackPressed && fire && !previousFire && nativeWeaponButton(true)){
      pistolAttackPressed=true;
      pistolChargeStarted=now;
      if(simulationSession)note("pistol input held");
    }
    gunPhase=pistolAttackPressed?GunPhase::Charging:GunPhase::Aiming;
  }
  previousFire=fire;return aim;
}
#include "held_items.inc"
static ULONGLONG releaseAttackAt=0;
bool requestNativePunch(int side){
  static ULONGLONG nextPunch=0;
  auto now=GetTickCount64();
  if(!fistClosed(side) || !ownedWindow() || nativeAttackDown || now<nextPunch)return false;
  bladeMouse(true);
  if(!nativeAttackDown)return false;
  releaseAttackAt=now+90;
  nextPunch=now+170;
  contactPulse(side,.66f,55,"punch");
  note("native punch hand=%d",side);
  return true;
}
#ifdef AC2VR_CONTACT_TRIAL
static ULONGLONG trackedPoseUntil=0;
bool contactPoseActive(){
  return firstPersonView() && GetTickCount64()<trackedPoseUntil;
}
bool contactYawActive(){return contactPoseActive() && fabsf(turnX)<.2f;}
#endif
void contactPulse(int side,float strength,int ms,const char *reason){
  if(side<0 || side>1 || !ownedWindow() || codexOpen() || chestWheelOpen() ||
     !haptic || !session || (hands[side].grip.locationFlags&3)!=3)return;
  XrHapticActionInfo info{XR_TYPE_HAPTIC_ACTION_INFO};
  info.action=haptic;info.subactionPath=handPaths[side];
  XrHapticVibration v{XR_TYPE_HAPTIC_VIBRATION};
  v.duration=XrDuration(ms)*1000000;v.amplitude=strength;v.frequency=XR_FREQUENCY_UNSPECIFIED;
  XrResult result=pulseHand?pulseHand(session,&info,reinterpret_cast<XrHapticBaseHeader*>(&v)):XR_ERROR_FUNCTION_UNSUPPORTED;
  note("feedback hand=%d source=%s ms=%d result=%d",side,reason,ms,int(result));
}
// Physical melee feedback has no authority to press the native attack button.
void meleeFeedback(int side,bool unarmed){
  if(side<0 || side>1 || !firstPersonView() || shopVisible() || usingClimbPose() ||
     pistolAiming() || itemHand>=0 || (unarmed && !fistClosed(side)))return;
  bool sword=swordHand==side;
  contactPulse(side,unarmed?.66f:sword?.92f:.76f,unarmed?55:sword?72:52,
    unarmed?"fist":sword?(shortSword?"short-sword":"sword"):"hidden-blade");
}
void bladeFrame(bool active,uintptr_t owner){
  if(medicineRelease && (!active || !ownedWindow() || GetTickCount64()>=medicineRelease) &&
     sendScan(0x02,false))medicineRelease=0;
  static uintptr_t previousOwner=0;

  if(selectingNativeBlade && sendScan(selectKey,false))selectingNativeBlade=false;

  if(nativeAttackDown && (!active || owner!=previousOwner || !ownedWindow() ||
     chestWheelOpen() || GetTickCount64()>=releaseAttackAt))bladeMouse(false);
#ifdef AC2VR_CONTACT_TRIAL
  if(!active || owner!=previousOwner || !ownedWindow() || chestWheelOpen()){
    trackedPoseUntil=0;
  }
#endif
  bool aiming=pistolFrame(active && owner==previousOwner && ownedWindow());
  if(!active || owner!=previousOwner || !ownedWindow()){
    if(!firstPersonView() || owner!=previousOwner)fistsSelected=false;
    if((codexOpen() || shopVisible()) && owner==previousOwner && firstPersonView() && ownedWindow()){
      for(int i=0;i<2;i++){wrists[i].time=0;wrists[i].fast=0;swordGrip[i]=hands[i].trigger>.35f;}
      return;
    }
    for(int i=0;i<2;i++){wrists[i]={};bladeExtension[i]=0;}
    if(owner!=previousOwner || !firstPersonView())pistolEquipped=false;
    if(owner!=previousOwner || swordHand>=0)resetSwordProp();
    clearItem();
    swordHand=-1;swordSeen[0]=swordSeen[1]=0;swordGrip[0]=swordGrip[1]=false;
    previousOwner=owner;return;
  }
  if(chestWheelOpen()){
    itemReady=wasItemTrigger=false;
    for(int side=0;side<2;side++){
      wrists[side].time=0;wrists[side].fast=0;wrists[side].triggerHeld=hands[side].trigger>.35f;
      swordGrip[side]=wrists[side].triggerHeld;
    }
    return;
  }
  auto now=frame.predictedDisplayTime;
  // Predicted display times can jump by multiple frames under load.
  const auto sampleTime=std::chrono::duration_cast<std::chrono::nanoseconds>(
      std::chrono::steady_clock::now().time_since_epoch()).count();
  // Resolve melee contacts once at the end of the frame.
  // Trigger input alone must never replay a physical swing.
  bool held=itemHand>=0;
  const int throwHand=heldItem==WheelItem::Knives?itemHand:-1;
  bool equip=false,drawSword=false,attack=held && useHeldItem();
  for(int side=0;side<2;side++){
    auto &blade=wrists[side];
    const auto &h=hands[side];
    if(held || fistClosed(side) || grabbingCharacter(side) || handClimbing(side) || (side==0 && aiming)){
      blade.time=0;blade.fast=0;blade.triggerHeld=h.trigger>.35f;
      swordGrip[side]=blade.triggerHeld;
      if(!blade.extended)bladeExtension[side]=0;
      continue;
    }
    bool squeezed=h.trigger>(swordGrip[side]?.35f:.75f);
    if((h.grip.locationFlags&3)==3){
      int hip=trackedHip(side,swordHand==side);
      bool waist=hip>=0;
      if(swordHand==side && !squeezed && swordGrip[side]){
        bool dropped=hip!=int(shortSword) && dropSword();swordHand=-1;
        if(!dropped){resetSwordProp();selectKey=0x05;selectingNativeBlade=sendScan(selectKey,true);}
        if(simulationSession)note("sword %s hand=%d",dropped?"dropped":"sheathed",side);
      }else if(squeezed && swordHand<0 && (!swordGrip[side] || pickupReserved(side))){
        bool wantShort=swordDropped?shortSword:hip==1;
        bool available=swordDropped || swordSeen[wantShort]!=0;
        bool pickup=swordDropped && (swordWithinReach(side));
        if(available && !swordDropped && waist && wantShort){
          if(selectShortSword(side)){swordGrip[side]=true;return;}
        }else if(available && (pickup || (!swordDropped && waist))){
          shortSword=wantShort;
          resetSwordProp();fistsSelected=false;swordHand=side;drawSword=!shortSword;
          wrists[0].extended=wrists[1].extended=false;
          if(simulationSession)note("sword %s hand=%d",pickup?"picked up":"drawn",side);
        }
      }
    }else if(swordHand==side){continue;}
    swordGrip[side]=squeezed;
    if(!blade.lastSeen || now-blade.lastSeen>2000000000){
      blade.time=0;blade.fast=0;
      bool pressed=h.trigger>(blade.triggerHeld?.45f:.8f);
      
      blade.triggerHeld=pressed;continue;
    }
    XrQuaternionf q{};
    if(h.grip.locationFlags&XR_SPACE_LOCATION_ORIENTATION_TRACKED_BIT)q=h.grip.pose.orientation;
    else if(h.jointsActive && (h.joints[XR_HAND_JOINT_WRIST_EXT].locationFlags&XR_SPACE_LOCATION_ORIENTATION_TRACKED_BIT))
      q=h.joints[XR_HAND_JOINT_WRIST_EXT].pose.orientation;
    else{blade.time=0;blade.fast=0;blade.triggerHeld=true;continue;}
    auto prev=blade.previous;
    float dt=float(sampleTime-blade.time)*1e-9f;
    if(blade.time && dt>=.004f && dt<=.1f){
      float dot=fabsf(q.x*prev.x+q.y*prev.y+q.z*prev.z+q.w*prev.w);
      float rate=2.f*acosf(std::min(1.f,dot))/dt;
      blade.fast=(rate>12.f && rate<60.f && h.squeeze<.4f && swordHand<0)?blade.fast+1:0;
      // A short flick can span a single sample in a busy town.
      bool fastSweep=blade.fast==1 && dt>.045f && rate*dt>1.25f && rate*dt<2.8f;
      if((blade.fast>=2 || fastSweep) && now-blade.lastFlick>1000000000){
        blade.extended=!blade.extended;blade.lastFlick=now;blade.fast=0;
        equip|=blade.extended;if(blade.extended && swordHand>=0){dropSword();swordHand=-1;}
        PlaySoundW(blade.extended?L"AC2 VR\\config\\sounds\\blade_out.wav":L"AC2 VR\\config\\sounds\\blade_in.wav",
                   nullptr,SND_FILENAME|SND_ASYNC|SND_NODEFAULT);
        if(simulationSession)note("native blade hand=%d extended=%d",side,blade.extended);
      }
    }else blade.fast=0;
    bool pressed=h.trigger>(blade.triggerHeld?.45f:.8f);
    if(fistsSelected && blade.extended)fistsSelected=false;
    blade.triggerHeld=pressed;blade.time=sampleTime;blade.previous=q;
    bladeExtension[side]=poseLimits::slide(bladeExtension[side],blade.extended,dt);
    if(fabsf(float(blade.extended)-bladeExtension[side])<.01f)bladeExtension[side]=float(blade.extended);
  }
  if(equip || drawSword){pistolEquipped=false;selectKey=drawSword?0x04:0x03;selectingNativeBlade=sendScan(selectKey,true);}
  if(attack && !nativeAttackDown && !selectingNativeBlade){
    bladeMouse(true);
    releaseAttackAt=GetTickCount64()+(throwHand>=0?65:130);
#ifdef AC2VR_CONTACT_TRIAL
    if(nativeAttackDown && throwHand>=0){
      trackedPoseUntil=GetTickCount64()+1800;
      contactPulse(throwHand,.34f,28,"knife-release");
    }
#endif
    if(simulationSession && nativeAttackDown)note("native weapon attack input sent");
  }
}
