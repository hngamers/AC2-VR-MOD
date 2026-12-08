#include "guard_collapse.inc"
static float collapseHeight(float ms){
  float t=std::clamp(ms*.015f,0.f,22.f);
  int k=std::min(21,int(t));
  float h=(hipZ[k]+(hipZ[k+1]-hipZ[k])*(t-k))*.001f;
  // The clip ends above the ground. Continue its downward velocity to rest.
  float land=std::clamp((ms-1466.667f)/120.f,0.f,1.f);
  return h-.144f*land*(2.f-land);
}
static float kneeAngle(float ms){
  float h=collapseHeight(ms);
  return .61f*std::clamp((.881f-h)/.19f,0.f,1.f)*std::clamp((h-.14f)/.55f,0.f,1.f);
}
#include "guard_tracks.inc"
#include "guard_recovery.inc"
template<size_t N,size_t M> static constexpr unsigned trackDuration(const XMFLOAT4 (&)[N],const XMFLOAT4 (&)[M]){
  return unsigned(((N+M-1)*1000+14)/15);
}
static unsigned reactionDuration(float strength){
  return strength>.62f?trackDuration(heavyKeys,heavyRecovery):trackDuration(lightKeys,lightRecovery);
}
template<size_t N> static XMVECTOR jointTrack(const XMFLOAT4 (&keys)[N],float phase){
  float k=std::clamp(phase,0.f,1.f)*(N-1);
  unsigned i=std::min<unsigned>(unsigned(k),N-2);
  auto sample=XMQuaternionSlerp(XMLoadFloat4(keys+i),XMLoadFloat4(keys+i+1),k-i);
  auto basis=XMQuaternionNormalize(XMVectorSet(.515899f,.560677f,-.473452f,.441964f));
  auto delta=XMQuaternionMultiply(sample,XMQuaternionInverse(XMLoadFloat4(keys)));
  return XMQuaternionNormalize(XMQuaternionMultiply(XMQuaternionMultiply(XMQuaternionInverse(basis),delta),basis));
}

// Keep the original hit stance as the reference throughout recovery.
template<size_t N,size_t M> static XMVECTOR hurtAndRecover(const XMFLOAT4 (&keys)[N],const XMFLOAT4 (&recovery)[M],float ms){
  float tick=ms*.015f;
  if(tick<=N-1)return jointTrack(keys,tick/(N-1));
  if(tick>=N+M-1)return XMQuaternionIdentity();
  unsigned k=unsigned(tick);
  auto a=k==N-1?keys[N-1]:recovery[k-N];
  XMFLOAT4 span[]={keys[0],a,recovery[k+1-N]};
  return jointTrack(span,(1.f+tick-k)*.5f);
}
struct GuardPose {
  XMFLOAT4 root{0,0,0,1},spine{0,0,0,1},knee{0,0,0,1};
  XMFLOAT3 shift{};
};
static XMFLOAT4 mixGuardRotation(const XMFLOAT4& old,FXMVECTOR target,float blend){
  XMFLOAT4 out;
  XMStoreFloat4(&out,XMQuaternionNormalize(XMQuaternionSlerp(XMLoadFloat4(&old),target,blend)));
  return out;
}
// Sample once per actor per displayed frame, in actor-relative coordinates.
// The outgoing pose includes any interrupted transition from an earlier hit.
template<class Actor> static GuardPose sampleGuard(const Actor& f,float ms){
  auto base=XMLoadFloat3(&f.pos),axis=XMLoadFloat3(&f.axis),up=rig::vec(0,0,1);
  auto away=XMVector3Cross(axis,up);
  auto ease=[](float t){t=std::clamp(t,0.f,1.f);return t*t*(3.f-2.f*t);};
  float kick=ease((ms+20)/108.f)*(1-ease((ms-145.f)/(f.lethal?340.f:525.f)));
  // Fast onset followed by a planted recovery, including at headset frame rates.
  if(f.damaged)kick=ease((ms+28.f)/95.f)*(1-ease((ms-170.f)/(f.lethal?315.f:445.f)));
  if(!f.damaged)kick*=.48f;
  float dip=ease(ms/202.f)*(1-ease((ms-212.f)/460.f));
  float h=f.lethal?collapseHeight(ms):.881f;
  float t=std::clamp((.881f-h)/.741f,0.f,1.f);
  float lean=(f.damaged ? .185f+.105f*f.strength : .075f+.054f*f.strength)*kick-.035f*dip;
  // Resolve the remaining vertical drop as rotation after knee compression.
  float support=f.lethal?.881f-.80f*(1.f-cosf(kneeAngle(ms))):.881f;
  // The initial hip dip and rebound are a step, not a whole-body rotation.
  float fall=f.lethal?acosf(std::clamp((h-.14f)/(support-.14f),0.f,1.f))*ease((ms-380.f)/950.f):0.f;
  // Correct a forward-leaning live stance once the shoulders approach ground.
  // Use the previous frame so every material in both eyes shares one angle.
  lean+=fall+(f.lethal?f.restPitch*ease((ms-1050.f)/530.f):0.f);
  // Follow the live pose for ownership. Settle at one point even when
  // the final step of the native animation still advances the root.
  auto stop=XMVectorLerp(base,XMLoadFloat3(&f.landing),ease(t));
  float lift=f.lethal?h-support*cosf(fall):-.085f*dip;
  auto dst=stop+up*lift+away*((f.damaged?.205f:.115f)*kick-.28f*t);
  auto q=f.lethal?jointTrack(terminalKeys,ms/1466.667f):f.strength>.62f?
      hurtAndRecover(heavyKeys,heavyRecovery,ms):hurtAndRecover(lightKeys,lightRecovery,ms);
  float weight=f.lethal?.83f-.61f*ease((ms-1230.f)/356.f):(f.damaged?1.f:.30f);
  float bend=f.lethal?kneeAngle(ms)+.29f*ease((ms-1110.f)/430.f):
    .18f*ease(ms/170.f)*(1-ease((ms-185.f)/455.f));

  auto basis=XMMatrixRotationZ(atan2f(XMVectorGetY(axis),XMVectorGetX(axis)));
  auto torso=XMMatrixTranspose(basis)*XMMatrixRotationQuaternion(XMQuaternionSlerp(XMQuaternionIdentity(),q,weight))*basis;
  float twist=f.turn*(kick*.66f+(f.lethal?.44f*ease((ms-430.f)/980.f):0.f));
  auto rot=XMMatrixRotationZ(twist)*XMMatrixRotationNormal(axis,lean);
  GuardPose out;
  float w=f.interrupted?ease(ms/60.f):1.f;
  out.root=mixGuardRotation(f.from.root,XMQuaternionRotationMatrix(rot),w);
  out.spine=mixGuardRotation(f.from.spine,XMQuaternionRotationMatrix(torso),w);
  out.knee=mixGuardRotation(f.from.knee,XMQuaternionRotationNormal(axis,bend),w);
  XMStoreFloat3(&out.shift,XMVectorLerp(XMLoadFloat3(&f.from.shift),dst-base,w));
  return out;
}
