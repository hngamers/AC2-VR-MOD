// AC2 supplies the lower panel already simulated in world space. Keep
// its vertices and the inverse torso transform from the same frame.
struct ClothPose {
  ComPtr<IDirect3DVertexBuffer9> frozen;
  XMMATRIX fromWorld{};
  UINT stride=0;
  bool capture(Dev *d, XMMATRIX inverse){
    ComPtr<IDirect3DVertexBuffer9> source;
    UINT offset=0,size=0;
    if(rig::firstVertex<0 || FAILED(d->GetStreamSource(0,&source,&offset,&size)) ||
       !source || size<12 || size>128)return false;
    D3DVERTEXBUFFER_DESC desc{};
    uint64_t begin=uint64_t(offset)+uint64_t(rig::firstVertex)*size;
    UINT bytes=510*size;
    if(FAILED(source->GetDesc(&desc)) || begin+bytes>desc.Size)return false;
    ComPtr<IDirect3DVertexBuffer9> copy;
    if(FAILED(d->CreateVertexBuffer(bytes,D3DUSAGE_WRITEONLY,0,D3DPOOL_DEFAULT,&copy,nullptr)))return false;
    void *src=nullptr,*dst=nullptr;
    if(FAILED(source->Lock(UINT(begin),bytes,&src,D3DLOCK_READONLY)))return false;
    bool ok=SUCCEEDED(copy->Lock(0,bytes,&dst,0));
    if(ok){memcpy(dst,src,bytes);ok=SUCCEEDED(copy->Unlock());}
    if(FAILED(source->Unlock()) || !ok)return false;
    frozen=copy;stride=size;fromWorld=inverse;
    if(simulationSession)note("cloth captured stride=%u base=%d",size,rig::firstVertex);
    return true;
  }
};
static ClothPose cloth;
static unsigned long long drawFrame=1,torsoFrame=0;
