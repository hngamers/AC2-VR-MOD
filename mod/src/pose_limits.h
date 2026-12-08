#pragma once
#include <algorithm>
#include <cmath>
namespace poseLimits {
// Bind shoulder at 1.46 m and shoulderFrame places it 16 cm below the eyes.
constexpr int defaultEyeCm=162;
inline float crouchOffset(float physical,bool pressed,bool climbing){
  return pressed && !climbing ? std::max(0.f,.53f-std::max(0.f,physical)) : 0.f;
}
// Visual response only. No counter, health estimate or lethal threshold.
inline float reactionEnvelope(unsigned long long elapsed){
  if(elapsed>=480)return 0;
  // Quick kick, a brief check at peak, then a slower return to idle.
  float t=elapsed<60?float(elapsed)/60.f:elapsed<=105?1.f:float(480-elapsed)/375.f;
  return t*t*(3-2*t);
}
inline float reactionRadians(unsigned long long elapsed){
  return .31415927f*reactionEnvelope(elapsed);
}
// AC1's work curve, using measured sweep speed and its projection onto
// the contact direction. This drives only the additional shoulder motion.
inline float reactionStrength(float speed,float approach){
  if(!std::isfinite(speed) || !std::isfinite(approach) || speed<=0 || approach<=0)return 0;
  return std::clamp((std::sqrt(.5f*speed*approach)-std::sqrt(.35f))/
                    (std::sqrt(10.f)-std::sqrt(.35f)),0.f,1.f);
}
inline float shoulderTurn(unsigned long long ms,float turn){
  if(ms>=480)return 0;
  // The shoulders turn into the contact, check back, then settle.
  float t=ms<85?ms/85.f:ms<305?(ms-85)/220.f:(ms-305)/175.f;
  float s=t*t*(3.f-2.f*t);
  return turn*(ms<85?s:ms<305?1.f-1.14f*s:.14f*(s-1.f));
}
inline float reactionWeight(float height){
  float t=std::clamp((height-.78f)/.48f,0.f,1.f);
  return t*t*(3-2*t);
}
inline float gripWeight(float bindHeight,bool bracer){
  return bracer?1.f:std::clamp((1.22f-bindHeight)/.20f,0.f,1.f);
}
inline float turnScale(bool first,bool combat,float amount){
  // Preserve the centre dead zone and precision movement.
  return first && combat ? 1.f+.18f*std::clamp((amount-.25f)/.65f,0.f,1.f) : 1.f;
}
inline float stillGain(float distance){
  return std::clamp((distance-.0008f)/.0032f,0.f,1.f);
}
inline float titleAnchor(unsigned desktop,unsigned packed,float ratio){
  return packed && desktop ? ratio*std::min(1.f,float(desktop)/packed) : .5f;
}
inline float correctedYaw(float prior,float previous,float current,bool compensate){
  return compensate?std::remainder(prior+std::remainder(current-previous,6.28318530718f),6.28318530718f):prior;
}
inline float hudSpan(float left,float right,float up,float down){
  return .92f*std::max(0.f,std::min({.74f,-left,right,up*1.77778f,-down*1.77778f}));
}
inline float slide(float value,bool extended,float dt){
  if(!std::isfinite(dt) || dt<=0)return value;
  return extended?std::min(1.f,value+dt/.155f):std::max(0.f,value-dt/.135f);
}
struct SupportPlane {
  float depth=0;
  unsigned long long stamp=0;
  void observe(float d,unsigned long long now){
    if(!(d>.14f && d<.88f))return;
    depth=(!stamp || now-stamp>100)?d:std::min(d,depth+.002f*float(now-stamp));
    stamp=now;
  }
  float limit(unsigned long long now,float projected)const{
    if(!stamp || now-stamp>100)return .39f;
    return std::clamp(depth-.012f-std::max(0.f,projected),.08f,.66f);
  }
};
}
