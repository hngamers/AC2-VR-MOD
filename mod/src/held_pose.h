#pragma once
#include <DirectXMath.h>
#include <algorithm>
#include <cmath>
namespace heldPose {
// Quaternions q and -q encode the same pose. Use the shorter arc and
// pass purposeful rotation through unchanged, even on the first frame.
inline DirectX::XMVECTOR steady(DirectX::XMVECTOR prior,DirectX::XMVECTOR current){
  using namespace DirectX;
  float dot=XMVectorGetX(XMQuaternionDot(prior,current));
  if(dot<0)current=XMVectorNegate(current);
  float chord=XMVectorGetX(XMVector4Length(XMVectorSubtract(current,prior)));
  // Quaternion chord is approximately half the angle in radians.
  constexpr float dead=.00175f,free=.014f;
  if(chord<=dead)return prior;
  if(chord>=free)return current;
  return XMQuaternionNormalize(XMVectorLerp(prior,current,(chord-dead)/(free-dead)));
}
}
