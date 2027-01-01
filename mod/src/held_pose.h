#pragma once
#include <DirectXMath.h>
#include <algorithm>
#include <cmath>

namespace heldPose {
// Pose samples arrive at the game's variable frame rate. Keep a quiet band
// around the displayed pose; gradually shorten the response time outside it.
inline float weight(float displacement, float quiet, float immediate, float seconds) {
  if(displacement<=quiet)return 0.f;
  if(displacement>=immediate)return 1.f;
  float t=(displacement-quiet)/(immediate-quiet);
  float gain=-std::expm1(-seconds*(18.f+72.f*t));
  return gain*(displacement-quiet)/displacement+t*t*(1.f-gain*(displacement-quiet)/displacement);
}
inline DirectX::XMVECTOR position(DirectX::XMVECTOR prior,DirectX::XMVECTOR current,
                                   float quiet,float immediate,float seconds) {
  using namespace DirectX;
  float distance=XMVectorGetX(XMVector3Length(XMVectorSubtract(current,prior)));
  return XMVectorLerp(prior,current,weight(distance,quiet,immediate,seconds));
}
inline DirectX::XMVECTOR steady(DirectX::XMVECTOR prior,DirectX::XMVECTOR current,float seconds){
  using namespace DirectX;
  if(XMVectorGetX(XMQuaternionDot(prior,current))<0)current=XMVectorNegate(current);
  float chord=XMVectorGetX(XMVector4Length(XMVectorSubtract(current,prior)));
  return XMQuaternionNormalize(XMVectorLerp(prior,current,weight(chord,.0052f,.032f,seconds)));
}
}
