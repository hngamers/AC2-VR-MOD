static XrActionSet navigation;
static XrAction moveAction, lookAction, toggleAction;
static XrAction eagleAction,walkAction,pushAction,lockAction,strikeAction;
static bool actionHeld[7]{};
static ULONGLONG fullForwardSince,talkUntil,shopCheckUntil;
static ULONGLONG infoUntil;
bool showNativeInfo(){return GetTickCount64()<infoUntil;}
bool shopRequested(){return GetTickCount64()<shopCheckUntil;}
static bool talkBefore,thirdTriggerBefore;
static XrAction gripPose,haptic;
static XrAction triggerAxis, squeezeAxis;
static XrPath handPaths[2];
static XrSpace grips[2];
static bool keyHeld[4]{};
static const WORD movementScans[4] = {0x11, 0x1f, 0x1e, 0x20};
static bool ownedWindow() {
  DWORD pid = 0;
  GetWindowThreadProcessId(GetForegroundWindow(), &pid);
  return pid == GetCurrentProcessId();
}
static bool sendScan(WORD scan, bool down) {
  INPUT in{};
  in.type = INPUT_KEYBOARD;
  in.ki.wScan = scan;
  in.ki.dwFlags = KEYEVENTF_SCANCODE | (down ? 0 : KEYEVENTF_KEYUP);
  return SendInput(1, &in, sizeof(in)) == 1;
}
static void setMovement(const XrVector2f v) {
  float length = sqrtf(v.x * v.x + v.y * v.y);
  float axes[] = {v.y, -v.y, -v.x, v.x};
  for (int i = 0; i < 4; i++) {
    bool wanted = length > (keyHeld[i] ? .10f : .14f) &&
                  axes[i] > length * (keyHeld[i] ? .32f : .40f);
    if (keyHeld[i] != wanted && sendScan(movementScans[i], wanted))
      keyHeld[i] = wanted;
  }
}
static bool bladeAttackPressed,pistolAttackPressed;
static bool thirdSwordOut;
static int swordPhase;
static ULONGLONG swordDeadline;
static WORD swordKey;
static void clearThirdSword(){
  if(swordKey)sendScan(swordKey,false);
  swordKey=0;swordPhase=0;thirdSwordOut=false;thirdTriggerBefore=false;
}
static void thirdSword(bool pressed,ULONGLONG now){
  if(firstPersonView()){clearThirdSword();return;}
  if(!swordPhase && pressed && !thirdTriggerBefore){
    swordKey=thirdSwordOut?0x05:0x04;
    if(sendScan(swordKey,true)){
      swordPhase=thirdSwordOut?3:1;swordDeadline=now+90;
      thirdSwordOut=!thirdSwordOut;
    }else swordKey=0;
  }else if(swordPhase && now>=swordDeadline){
    if(swordPhase==2){
      swordKey=0x04;sendScan(swordKey,true);swordPhase=3;
    }else{
      if(swordKey)sendScan(swordKey,false);swordKey=0;swordPhase=swordPhase==1?2:0;
    }
    swordDeadline=now+110;
  }
  thirdTriggerBefore=pressed;
}
static bool nativeWeaponButton(bool pressed){
  static bool wasPressed;
  if(pressed==wasPressed)return true;
  INPUT in{};in.type=INPUT_MOUSE;in.mi.dwFlags=pressed?MOUSEEVENTF_LEFTDOWN:MOUSEEVENTF_LEFTUP;
  if(SendInput(1,&in,sizeof(in))!=1)return false;
  if(simulationSession)note("native attack edge first=%d down=%d",firstPersonView(),pressed);
  wasPressed=pressed;return true;
}
static void gameButton(int index,bool pressed){
  if(actionHeld[index]==pressed)return;
  static const WORD scans[]={0x12,0x39,0x2a,0,0x04,0x21,0};
  bool sent=false;
  if(index==6)sent=nativeWeaponButton(pressed || bladeAttackPressed || pistolAttackPressed);
  else if(index==3){INPUT in{};in.type=INPUT_MOUSE;in.mi.dwFlags=pressed?MOUSEEVENTF_RIGHTDOWN:MOUSEEVENTF_RIGHTUP;sent=SendInput(1,&in,sizeof(in))==1;}
  else sent=sendScan(scans[index],pressed);
  if(sent){actionHeld[index]=pressed;if(simulationSession)note("game control %d down=%d",index,pressed);}
}
static int wheelHand=-1;
static bool hipSelection=false;
static bool wheelTrigger[2]{},wheelNeedsNeutral,pistolEquipped;
static int highlightedSector=-1;
static ULONGLONG wheelStarted,wheelMoved,highlightTime;
static XrVector2f wheelDirection{};
bool automaticWheel(){return hipSelection;}
bool chestWheelOpen(){return wheelHand>=0;}
void wheelHighlight(int sector){
  if(simulationSession && sector!=highlightedSector)note("wheel sector=%d",sector);
  highlightedSector=sector;
  highlightTime=GetTickCount64();
}
static void closeChestWheel(bool commit){
  if(wheelHand<0)return;
  sendScan(0x10,false);
  static constexpr WheelItem slots[]={
    WheelItem::Blades,WheelItem::Pistol,WheelItem::None,WheelItem::Sword,
    WheelItem::ShortSword,WheelItem::Knives,WheelItem::Fists,WheelItem::Money,
    WheelItem::Smoke,WheelItem::Medicine,WheelItem::None,WheelItem::Poison
  };
  if(commit && highlightedSector>=0 && highlightedSector<12 && GetTickCount64()-highlightTime<260){
    auto item=slots[highlightedSector];
    bool both=hands[1-wheelHand].squeeze>.65f;
    equipWheelItem(item,wheelHand,both);
  }
  if(simulationSession)note("chest wheel closed hand=%d sector=%d pistol=%d",wheelHand,highlightedSector,pistolEquipped);
  hipSelection=false;
  wheelHand=-1;wheelNeedsNeutral=true;
}
static bool selectShortSword(int side){
  if(chestWheelOpen() || !sendScan(0x10,true))return false;
  wheelHand=side;wheelStarted=GetTickCount64();wheelMoved=0;
  highlightedSector=-1;highlightTime=0;
  wheelDirection={.8660254f,-.5f};hipSelection=true;
  return true;
}
static bool updateChestWheel(XrVector2f move,XrVector2f look,ULONGLONG now){
  bool wasOpen=chestWheelOpen();
  for(int i=0;i<2;i++){
    bool down=hands[i].trigger>(wheelTrigger[i]?.35f:.75f);
    if(firstPersonView() && !wasOpen && wheelHand<0 && down && !wheelTrigger[i] && !grabbingCharacter(i) && hands[i].squeeze<.55f && handAtChest(i) && sendScan(0x10,true)){
      wheelHand=i;wheelStarted=now;wheelMoved=0;wheelDirection={};
      highlightedSector=-1;highlightTime=0;
      if(simulationSession)note("chest wheel opened hand=%d",i);
    }
    wheelTrigger[i]=down;
  }
  if(wheelHand<0)return false;
  if(!firstPersonView() || (hands[wheelHand].grip.locationFlags&3)!=3){closeChestWheel(false);return true;}
  auto magnitude=[](XrVector2f v){return sqrtf(v.x*v.x+v.y*v.y);};
  XrVector2f chosen=wheelHand?look:move,other=wheelHand?move:look;
  if(magnitude(chosen)<.36f)chosen=other;
  float size=magnitude(chosen);
  if(!hipSelection && size>.40f)wheelDirection={chosen.x/size,chosen.y/size};
  if(now-wheelStarted>=420 && now-wheelMoved>=100 && (wheelDirection.x || wheelDirection.y)){
    INPUT in{};in.type=INPUT_MOUSE;in.mi.dwFlags=MOUSEEVENTF_MOVE;
    in.mi.dx=LONG(180*wheelDirection.x);in.mi.dy=LONG(-180*wheelDirection.y);
    if(SendInput(1,&in,sizeof(in))==1)wheelMoved=now;
  }
  if(hipSelection){
    if(highlightedSector==4 && now-wheelStarted>=550 && now-highlightTime<260)closeChestWheel(true);
    else if(now-wheelStarted>2800)closeChestWheel(false);
    return true;
  }
  if(!wheelTrigger[wheelHand] && (now-wheelStarted>=710 || (!wheelDirection.x && !wheelDirection.y)))closeChestWheel(true);
  return true;
}
// As in AC I's climb_drive, measure each pull in head-relative space.
// AC II owns collision, ledge choice, hanging and mantle animations.
#include "grip_travel.inc"
struct ClimbGrip {
  GripTravel travel;
  PullReference pull;
  bool down=false,armed=false,latched=false;
  float yaw=0;
  ULONGLONG until=0,lost=0;
  XrVector2f direction{};
};
static ClimbGrip supports[2];
static unsigned supportMask=0;
static ULONGLONG jumpUntil=0,catchUntil=0;
static bool jumpHeld=false;
static int grabbingHand=-1;
static bool grabTrigger=false;
bool grabbingCharacter(int side){return grabbingHand==side;}
bool climbHeld(int side){return supports[side].latched;}
bool handClimbing(int side){return climbHeld(side) || supports[side].until>GetTickCount64();}
static void resetClimb(){
  supportMask=0;catchUntil=0;
  for(auto &s:supports){s={};s.down=true;}
}
static bool fistMode();
static bool climbInput(XrVector2f &move,ULONGLONG now){
  if(!firstPersonView() || swordHand>=0 || itemHand>=0 || pistolEquipped ||
     bladeExtension[0]>.1f || bladeExtension[1]>.1f){
    resetClimb();return false;
  }
  auto head=eyes[0].pose;
  const auto &right=eyes[1].pose.position;
  head.position={(head.position.x+right.x)*.5f,(head.position.y+right.y)*.5f,(head.position.z+right.z)*.5f};
  auto q=head.orientation;
  float hx=2*(q.w*q.y+q.x*q.z),hz=1-2*(q.x*q.x+q.y*q.y);
  static float lastHeading=0;
  if(hx*hx+hz*hz>.02f)lastHeading=atan2f(hx,hz);
  float yaw=lastHeading;
  bool attached=usingClimbPose();
  for(int i=0;i<2;i++){
    auto &s=supports[i];const auto &h=hands[i];
    float grip=(fistMode() || swordDropped)?h.trigger:std::max(h.squeeze,h.trigger);
    if(grip<.32f){
      if(attached)s.until=0;
      s.down=s.armed=s.latched=false;s.lost=0;
      if(s.until<=now)s={};
      continue;
    }
    if((h.grip.locationFlags&3)!=3){
      if(!s.lost)s.lost=now;
      if(now-s.lost>120){s={};s.down=true;}
      continue;
    }
    if(!attached && pickupReserved(i)){s={};s.down=true;continue;}
    if(grabbingCharacter(i) || (touchingCharacter(i) && !attached && !s.latched && now>=catchUntil)){
      s={};s.down=true;continue;
    }
    auto p=h.grip.pose.position;
    float dx=p.x-head.position.x,dz=p.z-head.position.z;
    // A grip held through takeoff may only come into reach during flight.
    bool press=(!s.down || (!s.latched && now<catchUntil)) && grip>.68f;
    if(press)s.yaw=yaw;
    float x=p.x*cosf(s.yaw)-p.z*sinf(s.yaw);
    float forward=-dz*cosf(s.yaw)-dx*sinf(s.yaw);
    float reach=p.y-head.position.y;
    // Rebase after a gap. A reacquired pose is never a pull.
    bool continuous=s.travel.continuous(p.x,p.y,p.z,now);
    if(!continuous || s.lost){s.pull.reset(x,p.y,now);s.lost=0;s.until=0;}
    if(press){
      s.down=true;s.pull.reset(x,p.y,now);
      s.latched=s.armed=reach>(attached?-.50f:-.26f) && forward>.12f && forward<1.03f;
      if(s.latched && !attached && now<catchUntil){
        s.direction={0,1};s.until=now+540;
        catchUntil=0;
        if(simulationSession)note("parkour jump reach hand=%d",i);
      }
      if(s.latched && attached){
        // Transfer support without carrying the preceding pull into the new hold.
        supports[1-i].until=0;
        s.until=0;
      }
      if(simulationSession && s.latched)note("climb reach hand=%d attached=%d",i,attached);
    }
  }
  unsigned mask=0;
  for(int i=0;i<2;i++)if(supports[i].latched && !supports[i].lost)mask|=1u<<i;
  bool changed=mask!=supportMask;supportMask=mask;
  for(int i=0;i<2;i++){
    auto &s=supports[i];
    if(!(mask&(1u<<i)))continue;
    auto p=hands[i].grip.pose.position;
    float x=p.x*cosf(s.yaw)-p.z*sinf(s.yaw);
    // Do not rearm a stroke already driving AC2 when the resting hand opens.
    if(changed){s.pull.reset(x,p.y,now);s.armed=s.armed || now>=s.until;continue;}
    s.pull.sample(x,p.y,now);
    if(!s.armed)continue;
    int drive=i;
    float across=s.pull.across(),up=s.pull.up();
    if(mask==3 && supports[1-i].armed){
      // Both hands can support the same stroke, never sum two impulses.
      auto &other=supports[1-i].pull;
      if(i==0)continue;
      float weight=rightPullWeight(other.across(),other.up(),across,up);
      drive=weight<.5f?0:1;
      across=other.across()+(across-other.across())*weight;
      up=other.up()+(up-other.up())*weight;
      if(simulationSession && (fabsf(up)>.075f || fabsf(across)>.14f))
        note("parkour support right=%.3f across=%.3f up=%.3f",weight,across,up);
    }
    if(up>(attached?.075f:.10f) || (attached && (up<-.15f || fabsf(across)>.14f))){
      bool lateral=attached && fabsf(across)>std::max(.14f,fabsf(up)*1.25f);
      auto &moving=supports[drive];
      moving.direction=lateral?XrVector2f{across>0?1.f:-1.f,0}:XrVector2f{0,up>0?1.f:-1.f};
      if(attached && !lateral && up>.075f && fabsf(across)>.065f)
        moving.direction.x=std::clamp(across/up,-.85f,.85f);
      // Releasing the stationary support must not cancel the pulling hand.
      supports[1-drive].until=0;
      moving.until=now+(attached?420:880);moving.armed=false;
      if(mask==3)supports[1-drive].armed=false;
      beginClimbPull();
      if(simulationSession)note("parkour pull hand=%d direction=%.0f,%.0f",drive,moving.direction.x,moving.direction.y);
    }
  }
  for(auto &s:supports)if(s.until>now && !s.lost){
    if(attached || (fabsf(move.x)<.2f && fabsf(move.y)<.2f))move=s.direction;
    return true;
  }
  return false;
}
static bool guarding;
static ULONGLONG grabAt,ignorePushUntil;
static bool waitForGrabRelease[2]{};
static XrVector3f grabStart{};
static XrVector2f throwDirection{};
static ULONGLONG throwUntil,throwRelease,throwPress;
static bool releaseFistsKey=false;
static void releaseFistsShortcut(){
  if(releaseFistsKey && sendScan(0x05,false))releaseFistsKey=false;
}
static void clearGameButtons(){
  releaseFistsShortcut();
  guarding=false;grabbingHand=-1;jumpUntil=0;jumpHeld=false;
  resetClimb();
  closeChestWheel(false);wheelTrigger[0]=wheelTrigger[1]=true;
  clearThirdSword();for(int i=0;i<7;i++)gameButton(i,false);
  fullForwardSince=talkUntil=0;talkBefore=thirdTriggerBefore=false;
}
static bool setupNavigation() {
  XrActionSetCreateInfo ac{XR_TYPE_ACTION_SET_CREATE_INFO};
  strcpy_s(ac.actionSetName, "navigation");
  strcpy_s(ac.localizedActionSetName, "AC2 navigation");
  TRY(xrCreateActionSet(instance, &ac, &navigation));
  auto action = [](const char *name, XrActionType type, XrAction &result) {
    XrActionCreateInfo ci{XR_TYPE_ACTION_CREATE_INFO};
    ci.actionType = type;
    strcpy_s(ci.actionName, name);
    strcpy_s(ci.localizedActionName, name);
    return check(xrCreateAction(navigation, &ci, &result), name);
  };
  if (!action("move", XR_ACTION_TYPE_VECTOR2F_INPUT, moveAction) ||
      !action("look", XR_ACTION_TYPE_VECTOR2F_INPUT, lookAction) ||
      !action("lock_target",XR_ACTION_TYPE_BOOLEAN_INPUT,lockAction) ||
      !action("strike",XR_ACTION_TYPE_BOOLEAN_INPUT,strikeAction) ||
      !action("eagle",XR_ACTION_TYPE_BOOLEAN_INPUT,eagleAction) ||
      !action("fast_walk",XR_ACTION_TYPE_BOOLEAN_INPUT,walkAction) ||
      !action("gentle_push",XR_ACTION_TYPE_BOOLEAN_INPUT,pushAction) ||
      !action("camera", XR_ACTION_TYPE_BOOLEAN_INPUT, toggleAction))
    return false;
  TRY(xrStringToPath(instance, "/user/hand/left", &handPaths[0]));
  TRY(xrStringToPath(instance, "/user/hand/right", &handPaths[1]));
  XrActionCreateInfo ci{XR_TYPE_ACTION_CREATE_INFO};
  strcpy_s(ci.actionName, "grip_pose");
  strcpy_s(ci.localizedActionName, "Controller grip pose");
  ci.actionType = XR_ACTION_TYPE_POSE_INPUT;
  ci.countSubactionPaths = 2;
  ci.subactionPaths = handPaths;
  TRY(xrCreateAction(navigation, &ci, &gripPose));
  ci.actionType=XR_ACTION_TYPE_FLOAT_INPUT;
  strcpy_s(ci.actionName,"finger_trigger"); strcpy_s(ci.localizedActionName,"Index curl");
  TRY(xrCreateAction(navigation,&ci,&triggerAxis));
  strcpy_s(ci.actionName,"finger_squeeze"); strcpy_s(ci.localizedActionName,"Grip curl");
  TRY(xrCreateAction(navigation,&ci,&squeezeAxis));
  ci.actionType=XR_ACTION_TYPE_VIBRATION_OUTPUT;
  strcpy_s(ci.actionName,"contact_pulse");strcpy_s(ci.localizedActionName,"Hand contact");
  TRY(xrCreateAction(navigation,&ci,&haptic));
  XrActionSuggestedBinding binds[16] = {
      {moveAction}, {lookAction}, {toggleAction}, {gripPose}, {gripPose},
      {triggerAxis},{triggerAxis},{squeezeAxis},{squeezeAxis},{eagleAction},{walkAction},{pushAction},{lockAction},{strikeAction},{haptic},{haptic}};
  const char *paths[] = {
      "/user/hand/left/input/thumbstick", "/user/hand/right/input/thumbstick",
      "/user/hand/left/input/thumbstick/click",
      "/user/hand/left/input/grip/pose", "/user/hand/right/input/grip/pose",
      "/user/hand/left/input/trigger/value","/user/hand/right/input/trigger/value",
      "/user/hand/left/input/squeeze/value","/user/hand/right/input/squeeze/value","/user/hand/left/input/y/click","/user/hand/right/input/a/click","/user/hand/right/input/b/click","/user/hand/left/input/x/click","/user/hand/right/input/thumbstick/click","/user/hand/left/output/haptic","/user/hand/right/output/haptic"};
  for (int i = 0; i < 16; i++) {
    TRY(xrStringToPath(instance, paths[i], &binds[i].binding));
  }
  for (auto profile : {"/interaction_profiles/oculus/touch_controller",
                       "/interaction_profiles/valve/index_controller"}) {
    XrInteractionProfileSuggestedBinding b{
        XR_TYPE_INTERACTION_PROFILE_SUGGESTED_BINDING};
    if(strstr(profile,"valve"))TRY(xrStringToPath(instance,"/user/hand/left/input/a/click",&binds[12].binding));
    if(strstr(profile,"valve"))TRY(xrStringToPath(instance,"/user/hand/left/input/b/click",&binds[9].binding));
    b.countSuggestedBindings = 16;
    b.suggestedBindings = binds;
    if (XR_SUCCEEDED(xrStringToPath(instance, profile, &b.interactionProfile)))
      check(xrSuggestInteractionProfileBindings(instance, &b),"controller bindings");
  }
  XrSessionActionSetsAttachInfo attach{XR_TYPE_SESSION_ACTION_SETS_ATTACH_INFO};
  attach.countActionSets = 1;
  attach.actionSets = &navigation;
  TRY(xrAttachSessionActionSets(session, &attach));
  for (int i = 0; i < 2; i++) {
    XrActionSpaceCreateInfo sp{XR_TYPE_ACTION_SPACE_CREATE_INFO};
    sp.action = gripPose;
    sp.subactionPath = handPaths[i];
    sp.poseInActionSpace.orientation.w = 1;
    TRY(xrCreateActionSpace(session, &sp, &grips[i]));
  }
  return true;
}
bool crouchHeld=false, fistsSelected=false;
static bool temporaryFists=false;
static bool fistMode(){return fistsSelected || temporaryFists;}
bool fistClosed(int i){
  return fistMode() && firstPersonView() && swordHand<0 && itemHand<0 &&
    !pistolEquipped && hands[i].squeeze>.65f && !grabbingCharacter(i);
}
static bool turnPending,combatTurn;
static float turnX;
static int turnSpeed=100;
static double turnDt;
static void applyCameraTurn(){
  if(!turnPending)return;
  double dt=turnDt;
  static double remainderX = 0;
  if(usingClimbPose())turnX=0;
  float length = fabsf(turnX);
  float follow=followYaw(length>.13f || grabbingHand>=0 || usingClimbPose() || pistolAiming());
  if (length > .13f || follow!=0) {
    float gain = length>.13f?(std::min(1.f, length) - .13f) / (.87f * length):0;
    remainderX+=dt*follow;
    remainderX += turnX * gain * dt * 1020 * turnSpeed / 100. * poseLimits::turnScale(firstPersonView(),combatTurn,length);
    INPUT in{};
    in.type = INPUT_MOUSE;
    in.mi.dwFlags = MOUSEEVENTF_MOVE;
    in.mi.dx = LONG(remainderX);
    remainderX -= in.mi.dx;
    SendInput(1, &in, sizeof(in));
  } else
    remainderX = 0;
}
static void updateNavigation() {
  releaseFistsShortcut();
  if(!firstPersonView() || chestWheelOpen() || codexOpen())temporaryFists=false;
  turnPending=false;crouchHeld=false;
  static ULONGLONG prev = 0;
  auto now = GetTickCount64();
  double dt = std::min(0.05, (now - prev) * .001);
  prev = now;
  XrActiveActionSet active{navigation, XR_NULL_PATH};
  XrActionsSyncInfo sync{XR_TYPE_ACTIONS_SYNC_INFO};
  sync.countActiveActionSets = 1;
  sync.activeActionSets = &active;
  if (!navigation || !ownedWindow() ||
      xrSyncActions(session, &sync) != XR_SUCCESS) {
    updateInteractionView(false,false,now);clearGameButtons();setMovement({});
    return;
  }
  auto axis = [](XrAction a) {
    XrActionStateGetInfo gi{XR_TYPE_ACTION_STATE_GET_INFO};
    gi.action = a;
    XrActionStateVector2f v{XR_TYPE_ACTION_STATE_VECTOR2F};
    return XR_SUCCEEDED(xrGetActionStateVector2f(session, &gi, &v)) &&
                   v.isActive
               ? v.currentState
               : XrVector2f{};
  };
  auto movement=axis(moveAction),look=axis(lookAction);
  for(int i=0;i<2;i++){
    auto scalar=[&](XrAction act){XrActionStateGetInfo gi{XR_TYPE_ACTION_STATE_GET_INFO};gi.action=act;gi.subactionPath=handPaths[i];
      XrActionStateFloat s{XR_TYPE_ACTION_STATE_FLOAT};return XR_SUCCEEDED(scalarState(session,&gi,&s)) && s.isActive ? std::clamp(s.currentState,0.f,1.f):0.f;};
    hands[i].trigger=scalar(triggerAxis);hands[i].squeeze=scalar(squeezeAxis);
    if(hands[i].trigger<.35f && hands[i].squeeze<.35f)waitForGrabRelease[i]=false;
  }
  XrActionStateGetInfo bookInfo{XR_TYPE_ACTION_STATE_GET_INFO};bookInfo.action=strikeAction;
  XrActionStateBoolean bookClick{XR_TYPE_ACTION_STATE_BOOLEAN};
  if(XR_SUCCEEDED(xrGetActionStateBoolean(session,&bookInfo,&bookClick))&&bookClick.isActive&&bookClick.changedSinceLastSync&&bookClick.currentState)codexToggle();
  if(codexOpen()){
    updateInteractionView(false,false,now);
    jumpUntil=0;throwUntil=0;resetClimb();grabbingHand=-1;
    setMovement({});for(int j=0;j<7;j++)gameButton(j,false);
    codexControls(movement,hands[0].trigger<.3f&&hands[1].trigger<.3f&&fabsf(movement.x)<.3f&&fabsf(movement.y)<.3f&&fabsf(look.x)<.3f&&fabsf(look.y)<.3f);
    return;
  }
  if(!chestWheelOpen()){
    XrActionStateGetInfo gi{XR_TYPE_ACTION_STATE_GET_INFO};
    gi.action = toggleAction;
    XrActionStateBoolean click{XR_TYPE_ACTION_STATE_BOOLEAN};
    if (XR_SUCCEEDED(xrGetActionStateBoolean(session, &gi, &click)) &&
        click.isActive && click.changedSinceLastSync && click.currentState)
      toggleCamera();
  }
  // A held trigger belongs to the perspective where the press began.
  // Flush native input before evaluating any new actions in the new view.
  static bool previousFirst=firstPersonView(),neutralRequired[2]{};
  if(previousFirst!=firstPersonView()){
    previousFirst=firstPersonView();
    clearGameButtons();
    neutralRequired[0]=neutralRequired[1]=true;
    throwUntil=throwPress=0;
  }
  for(int i=0;i<2;i++)if(neutralRequired[i]){
    if(hands[i].trigger<.35f)neutralRequired[i]=false;
    hands[i].trigger=0;
  }
  if(updateChestWheel(movement,look,now)){
    updateInteractionView(false,false,now);
    jumpUntil=0;resetClimb();grabbingHand=-1;
    setMovement({});for(int i=0;i<7;i++)gameButton(i,false);
    fullForwardSince=talkUntil=0;talkBefore=hands[1].squeeze>.75f;
    return;
  }
  if(wheelNeedsNeutral){
    wheelNeedsNeutral=fabsf(movement.x)>.2f || fabsf(movement.y)>.2f || fabsf(look.x)>.2f || fabsf(look.y)>.2f;
    movement={};look={};
  }
  // Before the inventory unlocks, closing both empty hands enters a temporary
  // boxing stance. Release both to restore the usual talk and walk controls.
  bool wasBoxing=temporaryFists;
  if(!firstPersonView() || swordHand>=0 || itemHand>=0 || pistolEquipped ||
     bladeExtension[0]>.1f || bladeExtension[1]>.1f || grabbingHand>=0 ||
     usingClimbPose() || shopVisible() || swordDropped ||
     (hands[0].squeeze<.35f && hands[1].squeeze<.35f))temporaryFists=false;
  else if(hands[0].squeeze>.65f && hands[1].squeeze>.65f &&

          (hands[0].grip.locationFlags&3)==3 && (hands[1].grip.locationFlags&3)==3)
    temporaryFists=true;

  if(temporaryFists && !wasBoxing && !fistsSelected && !releaseFistsKey)
    releaseFistsKey=sendScan(0x05,true);
  // Gameplay never copies left-stick strafing into camera yaw.
  crouchHeld=firstPersonView() && look.y<-.66f && fabsf(look.x)<.58f && !usingClimbPose();
  bool pulling=climbInput(movement,now);
  auto button=[](XrAction action){
    XrActionStateGetInfo gi{XR_TYPE_ACTION_STATE_GET_INFO};gi.action=action;
    XrActionStateBoolean value{XR_TYPE_ACTION_STATE_BOOLEAN};
    return XR_SUCCEEDED(xrGetActionStateBoolean(session,&gi,&value)) && value.isActive && value.currentState;
  };
  bool walk=button(walkAction),push=button(pushAction);
  bool freeHands=firstPersonView() && !pulling && !supportMask && now>=catchUntil && !usingClimbPose() &&
                 itemHand<0 && !pistolEquipped && bladeExtension[0]<.1f && bladeExtension[1]<.1f;
  if(grabbingHand>=0){
    const auto &hand=hands[grabbingHand];
    if(!freeHands || swordHand==grabbingHand || (grabTrigger?hand.trigger:hand.squeeze)<.35f || (hand.grip.locationFlags&3)!=3){
      note("grab released hand=%d",grabbingHand);grabbingHand=-1;ignorePushUntil=now+450;
    }
  }
  if(freeHands && grabbingHand<0 && now>=ignorePushUntil){
    for(int i=0;i<2;i++)if(!waitForGrabRelease[i] && !pickupReserved(i) && touchingCharacter(i) && swordHand!=i && !fistClosed(i)){
      if((hands[i].grip.locationFlags&3)==3 && (hands[i].squeeze>.72f || hands[i].trigger>.72f)){
        grabbingHand=i;grabAt=now;grabStart=hands[i].grip.pose.position;grabTrigger=hands[i].trigger>.72f;
        note("native grab requested hand=%d trigger=%d",i,grabTrigger);
        break;
      }
      if(now>=ignorePushUntil && hands[i].trigger<.35f && hands[i].squeeze<.38f)push=true;
    }
  }
  if(grabbingHand>=0)push=true;
  // B repeats the native grab action while the stick chooses a throw direction.
  static bool throwBefore=false;
  bool toss=button(pushAction);
  if(grabbingHand>=0 && now-grabAt>180){
    auto p=hands[grabbingHand].grip.pose.position;
    float dx=p.x-grabStart.x,dz=p.z-grabStart.z;
    float yaw=originYaw;
    float side=dx*cosf(yaw)-dz*sinf(yaw),ahead=-dz*cosf(yaw)-dx*sinf(yaw);
    if(side*side+ahead*ahead>.24f*.24f){
      throwDirection=fabsf(side)>fabsf(ahead)?XrVector2f{side>0?1.f:-1.f,0}:XrVector2f{0,ahead>0?1.f:-1.f};
      throwUntil=now+220;toss=true;
    }
  }
  if(now<throwUntil && firstPersonView())movement=throwDirection;
  // A plus travel requests a native parkour jump. On a hang A alone mantles.
  bool jump=firstPersonView() && walk && grabbingHand<0 && !shopVisible() &&
            (usingClimbPose() || movement.y>.35f);
  if(jump && !jumpHeld){
    jumpUntil=now+380;
    if(!usingClimbPose())catchUntil=now+1050;
    beginClimbPull();
    if(simulationSession)note("parkour jump attached=%d",usingClimbPose());
  }
  jumpHeld=jump;
  bool jumping=firstPersonView() && now<jumpUntil && !shopVisible();
  if(usingClimbPose())catchUntil=0;
  if(jumping && fabsf(movement.x)<.2f && fabsf(movement.y)<.2f)movement.y=1.f;
  setMovement(movement);
  if(grabbingHand>=0 && toss && !throwBefore && now-grabAt>180){
    waitForGrabRelease[grabbingHand]=true;
    throwRelease=now+65;throwPress=now+180;grabbingHand=-1;ignorePushUntil=now+480;
  }
  throwBefore=toss;
  if(firstPersonView() && now<throwPress)push=now>=throwRelease;

  if(movement.y>(actionHeld[3]?.80f:.95f) && !walk && !push){
    if(!fullForwardSince)fullForwardSince=now;
  }else fullForwardSince=0;
  static int autoRun=1;static ULONGLONG readAt;
  if(now>=readAt){readAt=now+1500;autoRun=GetPrivateProfileIntW(L"Movement",L"AutoRun",1,L".\\AC2 VR\\camera.ini");turnSpeed=std::clamp(int(GetPrivateProfileIntW(L"Movement",L"TurnSpeed",100,L".\\AC2 VR\\camera.ini")),30,150);}
  bool run=autoRun && fullForwardSince && now-fullForwardSince>=300;
  const bool bladeOut=bladeExtension[0]>.8f || bladeExtension[1]>.8f;
  const bool drawn=firstPersonView()?(swordHand>=0 || bladeOut || heldItem==WheelItem::Knives):thirdSwordOut;
  bool guardGrip=false;
  for(int i=0;i<2;i++)if(hands[i].squeeze>.7f &&
      (!firstPersonView() || (hands[i].grip.locationFlags&3)==3))guardGrip=true;
  const bool block=(drawn && (guardGrip || swordAcrossChest())) || (fistClosed(0) && fistClosed(1) && hands[0].grip.pose.position.y>eyes[0].pose.position.y-.24f && hands[1].grip.pose.position.y>eyes[0].pose.position.y-.24f);
  if(block!=guarding && simulationSession)note("sword guard=%d sword=%d short=%d blade=%d knives=%d",block,swordHand,shortSword,bladeOut,heldItem==WheelItem::Knives);
  guarding=block;
  bool talk=hands[1].squeeze>.75f && !drawn && (!firstPersonView() || !fistMode());
  if(handClimbing(1) || pulling || grabbingHand>=0 || swordDropped)talkBefore=true;
  if(talk && !talkBefore){talkUntil=now+120;shopCheckUntil=now+4500;}
  talkBefore=talk;
  const bool eagle=button(eagleAction);
  if(eagle && firstPersonView())infoUntil=now+3500;
  gameButton(0,eagle || now<talkUntil);
  static bool aimLockSent;
  static ULONGLONG lockUntil;
  bool manualLock=button(lockAction);
  if(!pistolAiming()){aimLockSent=false;lockUntil=0;}
  else if(manualLock)aimLockSent=true;
  else if(!aimLockSent && gunTargetInSights()){aimLockSent=true;lockUntil=now+110;}
  gameButton(5,manualLock || now<lockUntil);
  // Native attack works even when AC2 draws the sword during a transition.
  bool attackWasDown=actionHeld[6];
  gameButton(6,!firstPersonView() && hands[1].trigger>(attackWasDown?.35f:.72f));
  if(!attackWasDown && actionHeld[6])contactPulse(1,.78f,54,"third-attack");
  gameButton(1,walk || jumping || (pulling && !usingClimbPose()));
  // Only a deliberate low-profile empty-hand hold gets the native animation
  // camera. Contact-generated shoves and combat inputs use the tracked view.
  const bool keyboardHold=!actionHeld[2] && (GetAsyncKeyState(VK_SHIFT)&0x8000);
  const bool stationary=fabsf(movement.x)<.18f && fabsf(movement.y)<.18f &&
      !(GetAsyncKeyState('W')&0x8000) && !(GetAsyncKeyState('A')&0x8000) &&
      !(GetAsyncKeyState('S')&0x8000) && !(GetAsyncKeyState('D')&0x8000);
  updateInteractionView(stationary && !drawn && !block && !pulling && !usingClimbPose() &&
      grabbingHand<0 && !jumping && !shopVisible() && !pistolAiming() &&
      hands[0].squeeze<.65f && !(GetAsyncKeyState(VK_RBUTTON)&0x8000),
      toss || keyboardHold,now);
  gameButton(2,push);
  bool highProfile=run || !handClimbing(0) && (!firstPersonView() || !fistMode()) && hands[0].squeeze>.75f && (!pistolEquipped || !firstPersonView());
  gameButton(3,jumping || grabbingHand>=0 || (firstPersonView() && now<throwPress) || guarding || (!usingClimbPose() && (pulling || highProfile)));
  bool thirdTrigger=!firstPersonView() && hands[0].trigger>(thirdTriggerBefore?.35f:.75f);
  thirdSword(thirdTrigger,now);
  // Keep both axes for menus. Gameplay turns only around the vertical axis.
  combatTurn=(drawn || fistClosed(0) || fistClosed(1)) && !pistolAiming() && !usingClimbPose();
  turnPending=true;turnX=look.x;turnDt=dt;
  if(simulationSession){
    static ULONGLONG report=0;
    if(now>=report && (fabsf(turnX)>.13f || fabsf(movement.x)>.14f || crouchHeld)){
      report=now+200;
      note("stick view=%d movement=%.2f,%.2f yaw=%.2f crouch=%d",firstPersonView()?1:3,movement.x,movement.y,turnX,crouchHeld);
    }
  }

}
