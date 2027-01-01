namespace whiteRobes {
struct BindVertex { XMFLOAT3 pos; float u,v; BYTE bone[4],weight[4]; };
struct Vertex { XMFLOAT3 pos; DWORD diffuse; float u,v; };
struct Piece {
  ComPtr<IDirect3DTexture9> texture;
  std::vector<BindVertex> bind;
  std::vector<Vertex> posed;
};
static std::vector<Piece> pieces;
static bool tried=false, selected=false;
static unsigned long long poseFrame=~0ULL;
static bool load(Dev* d){
  FILE* raw=nullptr;
  if(fopen_s(&raw,".\\AC2 VR\\config\\avatar\\white-robes.ezm","rb") || !raw)return false;
  struct Close { FILE* f; ~Close(){fclose(f);} } close{raw};
  auto read=[&](void* p,size_t bytes){return fread(p,1,bytes,raw)==bytes;};
  char magic[4];UINT count;
  if(!read(magic,4)||memcmp(magic,"EZM1",4)||!read(&count,4)||!count||count>64)return false;
  std::vector<Piece> result(count);
  for(auto& part:result){
    UINT w,h,n;
    if(!read(&w,4)||!read(&h,4)||!read(&n,4)||!w||!h||w>4096||h>4096||!n||n%3||n>300000)return false;
    if(FAILED(d->CreateTexture(w,h,1,D3DUSAGE_DYNAMIC,D3DFMT_A8R8G8B8,D3DPOOL_DEFAULT,&part.texture,nullptr)))return false;
    D3DLOCKED_RECT lr{};
    if(FAILED(part.texture->LockRect(0,&lr,nullptr,D3DLOCK_DISCARD)))return false;
    bool ok=true;
    for(UINT y=0;y<h&&ok;y++)ok=read((BYTE*)lr.pBits+y*lr.Pitch,w*4);
    part.texture->UnlockRect(0);
    part.bind.resize(n);part.posed.resize(n);
    if(!ok||!read(part.bind.data(),n*sizeof(BindVertex)))return false;
    for(auto& v:part.bind)for(auto id:v.bone)if(id>=43)return false;
  }
  pieces.swap(result);return true;
}
static bool active(){return selected && !pieces.empty() && firstPerson && owner && shiftValid;}
static void prepare(Dev* d){
  if(!selected||tried)return;
  tried=true;bool ok=load(d);note("white robes asset loaded=%d materials=%u",ok,unsigned(pieces.size()));
}
static void reset(){pieces.clear();tried=false;poseFrame=~0ULL;}
static void pose(){
  if(poseFrame==drawFrame)return;
  poseFrame=drawFrame;
  XMMATRIX palette[43];palette[0]=rig::shoulderFrame();
  for(int side=0;side<2;side++){
    auto p=palette+1+side*21;auto& a=rig::visualArm(side);
    p[0]=a.valid?a.upper:palette[0];p[1]=a.valid?a.lower:palette[0];p[2]=a.valid?a.hand:palette[0];
    const bool gait=rig::legTime && GetTickCount64()-rig::legTime<150;
    p[3]=gait?rig::legPose[side][1]:palette[0];p[4]=p[5]=gait?rig::legPose[side][0]:palette[0];
    for(int f=0;f<5;f++)for(int j=0;j<3;j++)p[6+f*3+j]=a.valid?a.finger[f][j]:palette[0];
  }
  for(auto& part:pieces)for(size_t i=0;i<part.bind.size();i++){
    auto& v=part.bind[i];auto& dst=part.posed[i];
    auto src=XMLoadFloat3(&v.pos),sum=XMVectorZero();
    for(int k=0;k<4 && v.weight[k];k++)sum+=XMVector3TransformCoord(src,palette[v.bone[k]])*(v.weight[k]/255.f);
    XMStoreFloat3(&dst.pos,sum);dst.diffuse=0xffffffff;dst.u=v.u;dst.v=v.v;
  }
}
static void draw(Dev* d){
  pose();
  d->SetTextureStageState(0,D3DTSS_COLOROP,D3DTOP_MODULATE);
  d->SetTextureStageState(0,D3DTSS_ALPHAOP,D3DTOP_SELECTARG1);
  d->SetTextureStageState(0,D3DTSS_ALPHAARG1,D3DTA_TEXTURE);
  d->SetRenderState(D3DRS_ALPHATESTENABLE,TRUE);
  d->SetRenderState(D3DRS_ALPHAFUNC,D3DCMP_GREATER);
  d->SetRenderState(D3DRS_ALPHAREF,96);
  d->SetRenderState(D3DRS_CULLMODE,D3DCULL_CW);
  d->SetRenderState(D3DRS_CLIPPLANEENABLE,0);
  for(auto& part:pieces){
    d->SetTexture(0,part.texture.Get());
    d->DrawPrimitiveUP(D3DPT_TRIANGLELIST,UINT(part.posed.size()/3),part.posed.data(),sizeof(Vertex));
  }
  d->SetRenderState(D3DRS_ALPHATESTENABLE,FALSE);
  d->SetRenderState(D3DRS_CULLMODE,D3DCULL_NONE);
}
}
