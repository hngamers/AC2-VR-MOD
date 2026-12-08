// All poses describe the centre of the grip. Apply each mesh offset only at draw time.
static XMMATRIX pickupPose(const XMMATRIX& ground,const XMMATRIX& palm,float amount){
  if(amount<=0)return ground;
  if(amount>=1)return palm;
  float t=amount*amount*(3.f-2.f*amount);
  // Finish rotating before the grip reaches the fingers.
  float u=std::min(1.f,t/.8f);
  auto a=XMQuaternionNormalize(XMQuaternionRotationMatrix(ground));
  auto b=XMQuaternionNormalize(XMQuaternionRotationMatrix(palm));
  auto pose=u>=1.f?palm:XMMatrixRotationQuaternion(XMQuaternionSlerp(a,b,u));
  pose.r[3]=XMVectorLerp(ground.r[3],palm.r[3],t)+XMVectorSet(0,0,.12f*sinf(XM_PI*t),0);
  return pose;
}
static XMMATRIX gripMeshPose(const XMMATRIX& grip,float offset){
  return XMMatrixTranslation(0,0,-offset)*grip;
}
