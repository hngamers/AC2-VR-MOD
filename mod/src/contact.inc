static bool loadSurface(Dev *d,const BindMesh &mesh){
  auto &s=mesh.surface;
  if(!triangleCount || triangleCount>24000 || s.points.empty())return false;
  ComPtr<IDirect3DIndexBuffer9> ib;
  if(FAILED(d->GetIndices(&ib)) || !ib)return false;
  if(s.buffer.Get()==ib.Get() && s.start==indexStart && s.minimum==indexMinimum &&
     s.indices.size()==3*triangleCount)return true;
  D3DINDEXBUFFER_DESC desc{};
  if(FAILED(ib->GetDesc(&desc)) || desc.Format!=D3DFMT_INDEX16 ||
     (uint64_t(indexStart)+3*triangleCount)*2>desc.Size)return false;
  WORD *raw=nullptr;
  if(FAILED(ib->Lock(indexStart*2,triangleCount*6,(void**)&raw,D3DLOCK_READONLY)))return false;
  s.indices.clear();
  for(UINT i=0;i<3*triangleCount;i++){
    if(raw[i]<indexMinimum || raw[i]-indexMinimum>=s.points.size()){
      s.indices.clear();
      break;
    }
    s.indices.push_back(WORD(raw[i]-indexMinimum));
  }
  ib->Unlock();
  s.buffer=ib;s.start=indexStart;s.minimum=indexMinimum;
  return !s.indices.empty();
}
#include "impact.inc"
struct SurfaceHit {bool hand[2]{},sampled[2]{};Impact strike[2]{};};
static Impact pending[2];
static ContactGate gates[2];
static bool enteredFrame[2]{};
static void clearContacts(){
  for(int i=0;i<2;i++){gates[i]={};enteredFrame[i]=false;pending[i]={};fists[i]={};contacts[i]={};}
}
static SurfaceHit sampleSurface(Dev *d,const BindMesh &mesh,const Palette &palette,const XMMATRIX &view){
  SurfaceHit hit{};
  if(!loadSurface(d,mesh))return hit;
  const auto &surface=mesh.surface;
  XMMATRIX transforms[bones];
  for(unsigned i=0;i<bones;i++){
    auto rows=palette.row+3*i;
    transforms[i]=XMMatrixTranspose(XMMATRIX(XMLoadFloat4(rows),XMLoadFloat4(rows+1),
        XMLoadFloat4(rows+2),XMVectorSet(0,0,0,1)))*view;
  }
  static std::vector<XMFLOAT3> posed;
  posed.resize(surface.points.size());
  for(size_t i=0;i<surface.points.size();i++){
    auto &v=surface.points[i];
    auto p=vec(v.p[0],v.p[1],v.p[2])/2048.f;
    auto result=XMVectorZero();
    for(int j=0;j<4;j++)if(v.weight[j]){
      if(v.index[j]>=bones)return hit;
      result+=XMVector3TransformCoord(p,transforms[v.index[j]])*(v.weight[j]/255.f);
    }
    XMStoreFloat3(&posed[i],result);
  }
  for(int side=0;side<2;side++){
    if(!arms[side].valid)continue;
    auto &s=contacts[side];
    bool bare=swordHand!=side && bladeExtension[side]<.1f && itemHand<0 && !pistolAiming();
    if(!bare && !s.count)continue;
    float sign=side==0?1.f:-1.f;
    BoundingSphere palm,tip;
    palm.Radius=.042f;tip.Radius=.022f;
    XMStoreFloat3(&palm.Center,XMVector3TransformCoord(vec(sign*.446f,0,.935f),arms[side].hand));
    XMStoreFloat3(&tip.Center,XMVector3TransformCoord(bindDigit(2,2,sign),arms[side].finger[2][2]));
    auto &best=hit.strike[side];
    auto &f=fists[side];
    hit.sampled[side]=!surface.indices.empty() && (bare ? f.stamp!=0 : s.count>0);
    int steps=f.moving?std::clamp(int(ceilf(length(f.to-f.from)/.035f)),1,14):1;
    for(size_t j=0;j<surface.indices.size();j+=3){
      auto a=XMLoadFloat3(&posed[surface.indices[j]]);
      auto b=XMLoadFloat3(&posed[surface.indices[j+1]]);
      auto c=XMLoadFloat3(&posed[surface.indices[j+2]]);
      if(XMVectorGetX(XMVector3LengthSq(XMVector3Cross(b-a,c-a)))<1e-14f)continue;
      if(bare){
        if(!hit.hand[side] && (palm.Intersects(a,b,c) || tip.Intersects(a,b,c)))
          hit.hand[side]=true;
        if(!f.stamp){if(hit.hand[side])break;continue;}
        // Keep the overlap alive even when a closed fist stops moving.
        for(int k=1;k<=steps && (!best.sample || k<=best.sample);k++){
          auto p=f.moving?XMVectorLerp(f.from,f.to,float(k)/steps):f.to;
          BoundingSphere knuckle;knuckle.Radius=.045f;
          XMStoreFloat3(&knuckle.Center,p);
          if(knuckle.Intersects(a,b,c)){
            auto at=surfacePoint(p,a,b,c);
            best.offer(k,length(at-p),at,unsigned(j/3));
            break;
          }
        }
        continue;
      }
      for(int k=0;k<s.count && (!best.sample || k<best.sample);k++){
        auto &edge=s.samples[k];
        auto axis=edge.end-edge.start;
        float len=length(axis),distance;
        if(!(len>1e-5f))continue;
        auto dir=axis/len;
        if(TriangleTests::Intersects(edge.start,dir,a,b,c,distance) && distance<=len){
          best.offer(k+1,distance,edge.start+dir*distance,unsigned(j/3));
          break;
        }
        if(s.moving){
          const auto& prev=k?s.samples[k-1]:s.previous;
          XMVECTOR point;
          if(sweepCrossing(prev.start,prev.end,edge.start,edge.end,a,b,c,point)){
            best.offer(k+1,length(point-edge.start),point,unsigned(j/3));
            break;
          }
        }
      }
    }
  }
  return hit;
}
