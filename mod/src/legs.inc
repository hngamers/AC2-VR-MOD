// AC2's boots are native skinned meshes. Follow the animated gait while
// fitting each knee between a tracked hip and the game's planted foot.
static bool bootBatch(UINT n,UINT tris){
  return (n==932&&tris==1064)||(n==1101&&tris==1220)||(n==1165&&tris==1392)||
         ((n==1260||n==1269)&&tris==1336);
}
static float floorY=-1.51f;
static XMMATRIX legPose[2][2];
static ULONGLONG legTime;
static bool fitUpperLegs(Dev* d,UINT n,int reg,const XMMATRIX& view,Palette& saved){
  auto m=mesh(d,n);
  if(!m || !m->legPanel || reg<0 || reg+int(bones*3)>256 ||
     FAILED(d->GetVertexShaderConstantF(reg,&saved.row[0].x,bones*3)))return false;
  auto inv=XMMatrixInverse(nullptr,view);
  auto out=saved;
  bool recent=legTime && GetTickCount64()-legTime<100;
  for(unsigned i=0;i<bones;i++){
    auto p=m->centre[i];if(!p.w)continue;
    XMMATRIX pose=shoulderFrame();
    if(recent && fabsf(p.x)>.04f && p.z<.94f)pose=legPose[p.x>0?0:1][p.z<.485f?0:1];
    auto rows=XMMatrixTranspose(pose*inv);
    for(int j=0;j<3;j++)XMStoreFloat4(&out.row[i*3+j],rows.r[j]);
  }
  bool ok=SUCCEEDED(d->SetVertexShaderConstantF(reg,&out.row[0].x,bones*3));
  if(ok && simulationSession){static bool once=false;if(!once){once=true;note("upper leg panel %u",n);}}
  return ok;
}
static bool legs(Dev *d,UINT n,int reg,const XMMATRIX &view,Palette &saved,bool mixed=false){
  auto *m=mesh(d,n);
  if(!m || reg<0 || reg+int(bones*3)>256 ||
     FAILED(d->GetVertexShaderConstantF(reg,&saved.row[0].x,bones*3)))return false;
  int ankleBone[2]={-1,-1};float nearest[2]={1,1};
  for(unsigned i=0;i<bones;i++){
    auto &v=m->centre[i];if(!v.w)continue;
    if(mixed && v.z>.42f)continue;
    if(v.z<-.05f || v.z>.68f || fabsf(v.x)>.41f)return false;
    int side=v.x>0?0:1;
    float delta=fabsf(v.z-.075f)+fabsf(v.y-.044f);
    if(delta<nearest[side]){nearest[side]=delta;ankleBone[side]=i;}
  }
  if(ankleBone[0]<0 || ankleBone[1]<0)return false;
  XMMATRIX feet[2],shins[2],thighs[2];
  const auto inv=XMMatrixInverse(nullptr,view);
  for(int side=0;side<2;side++){
    float sign=side?-1.f:1.f;
    auto hip=vec(sign*.115f,.045f,.975f);
    auto knee=vec(sign*.158f,.036f,.521f);
    auto ankle=vec(sign*.227f,.043f,.082f);
    auto *r=saved.row+ankleBone[side]*3;
    auto bone=XMMatrixTranspose(XMMATRIX(XMLoadFloat4(r),XMLoadFloat4(r+1),XMLoadFloat4(r+2),XMVectorSet(0,0,0,1)));
    auto native=XMVector3TransformCoord(ankle,bone*view);
    if(XMVector3IsNaN(native)||XMVector3IsInfinite(native))return false;
    auto hipAt=XMVectorSetW(XMVector3TransformCoord(hip,shoulderFrame()),0);
    auto bodyLocal=XMVector3TransformNormal(native,XMMatrixTranspose(bodyTurn));
    float step=std::clamp(XMVectorGetZ(bodyLocal)+.10f,-.16f,.16f);
    float lift=std::clamp(XMVectorGetY(native)-floorY-.082f,0.f,.14f);
    auto foot=XMVector3TransformNormal(vec(-sign*.155f,floorY+.082f+lift,.055f+neckClearance+step),bodyTurn);
    foot+=XMVectorSetY(lean,0);
    float upper=length(knee-hip),lower=length(ankle-knee);
    auto direction=unit(foot-hipAt);
    float span=std::clamp(length(foot-hipAt),.10f,upper+lower-.001f);
    float along=(upper*upper-lower*lower+span*span)/(2*span);
    auto ahead=XMVector3TransformNormal(vec(-sign*.16f,0,-1),bodyTurn);
    auto pole=unit(ahead-direction*XMVectorGetX(XMVector3Dot(ahead,direction)));
    auto k=hipAt+direction*along+pole*sqrtf(std::max(0.f,upper*upper-along*along));
    auto rest=restFrame();
    feet[side]=around(ankle,foot,rest);
    shins[side]=around(ankle,foot,rest*swing(XMVector3TransformNormal(knee-ankle,rest),k-foot));
    thighs[side]=around(knee,k,rest*swing(XMVector3TransformNormal(hip-knee,rest),hipAt-k));
  }
  for(int i=0;i<2;i++){legPose[i][0]=shins[i];legPose[i][1]=thighs[i];}
  legTime=GetTickCount64();
  Palette out=saved;
  for(unsigned i=0;i<bones;i++){
    auto &v=m->centre[i];if(!v.w)continue;
    int side=v.x>0?0:1;
    auto pose=v.z<.16f?feet[side]:v.z<.485f?shins[side]:thighs[side];
    if(mixed && v.z>.88f)pose=shoulderFrame();
    auto rows=XMMatrixTranspose(pose*inv);
    for(int j=0;j<3;j++)XMStoreFloat4(&out.row[3*i+j],rows.r[j]);
  }
  bool ok=SUCCEEDED(d->SetVertexShaderConstantF(reg,&out.row[0].x,bones*3));
  if(ok && simulationSession){static bool shown=false;if(!shown){note("body IK boots=%u anchors=%d,%d floor=%.3f",n,ankleBone[0],ankleBone[1],floorY);shown=true;}}
  return ok;
}
