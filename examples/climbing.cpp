// Development excerpt from navigation.inc. Requires the surrounding AC2 VR runtime.
// As in AC I's climb_drive, measure each pull in head-relative space.
// AC II owns collision, ledge choice, hanging and mantle animations.
struct ClimbGrip {
  bool down=false,armed=false,latched=false;
  float x=0,y=0,yaw=0;
  ULONGLONG until=0,lost=0,last=0;
  XrVector2f direction{};
};
static ClimbGrip supports[2];
static int grabbingHand=-1;
static bool grabTrigger=false;
bool grabbingCharacter(int side){return grabbingHand==side;}
bool climbHeld(int side){return supports[side].latched;}
bool handClimbing(int side){return climbHeld(side) || supports[side].until>GetTickCount64();}
static void resetClimb(){
  for(auto &s:supports){s={};s.down=true;}
}
static bool climbInput(XrVector2f &move,ULONGLONG now){
  if(!firstPersonView() || swordHand>=0 || itemHand>=0 || pistolEquipped ||
     bladeExtension[0]>.1f || bladeExtension[1]>.1f){
    resetClimb();return false;
  }
  const auto &head=eyes[0].pose;
  auto q=head.orientation;
  float yaw=atan2f(2*(q.w*q.y+q.x*q.z),1-2*(q.x*q.x+q.y*q.y));
  bool attached=usingClimbPose();
  for(int i=0;i<2;i++){
    auto &s=supports[i];const auto &h=hands[i];
    float grip=(fistsSelected || swordDropped)?h.trigger:std::max(h.squeeze,h.trigger);
    if(grip<.32f){
      s.down=s.armed=s.latched=false;s.lost=0;
      if(s.until<=now)s={};
      continue;
    }
    if((h.grip.locationFlags&3)!=3){
      if(!s.lost)s.lost=now;
      if(now-s.lost>120){s={};s.down=true;}
      continue;
    }
    if(grabbingCharacter(i) || (touchingCharacter(i) && !attached && !s.latched)){
      s={};s.down=true;continue;
    }
    auto p=h.grip.pose.position;
    float dx=p.x-head.position.x,dz=p.z-head.position.z;
    bool press=!s.down && grip>.68f;
    if(press)s.yaw=yaw;
    float x=p.x*cosf(s.yaw)-p.z*sinf(s.yaw);
    float forward=-dz*cosf(s.yaw)-dx*sinf(s.yaw);
    float reach=p.y-head.position.y;
    // Rebase after a gap. A reacquired pose is never a pull.
    if(s.lost || (s.last && now-s.last>150)){s.x=x;s.y=p.y;s.lost=0;}
    s.last=now;
    if(press){
      s.down=true;s.x=x;s.y=p.y;
      s.latched=s.armed=reach>(attached?-.48f:-.22f) && forward>.12f && forward<.93f;
      if(simulationSession && s.latched)note("climb reach hand=%d attached=%d",i,attached);
    }
    if(!s.armed)continue;
    // Use tracking-space hand displacement. Bobbing the head cannot pull a rung.
    float across=s.x-x,up=s.y-p.y;
    if(up>(attached?.075f:.10f) || (attached && (up<-.15f || fabsf(across)>.14f))){
      bool lateral=attached && fabsf(across)>std::max(.14f,fabsf(up)*1.25f);
      s.direction=lateral?XrVector2f{across>0?1.f:-1.f,0}:XrVector2f{0,up>0?1.f:-1.f};
      // Transfer the drive to the newest grip rather than summing conflicting hands.
      supports[1-i].until=0;
      s.until=now+(attached?510:810);s.armed=false;
      beginClimbPull();
      if(simulationSession)note("parkour pull hand=%d direction=%.0f,%.0f",i,s.direction.x,s.direction.y);
    }
  }
  for(auto &s:supports)if(s.until>now && !s.lost){
    if(attached || (fabsf(move.x)<.2f && fabsf(move.y)<.2f))move=s.direction;
    return true;
  }
  return false;
}
