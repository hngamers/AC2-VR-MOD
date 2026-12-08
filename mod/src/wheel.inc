// The wheel lives in the desktop region of the larger stereo HUD texture.
// Recover its centre from the white ring, then read the native red selection.
struct WheelMask {
  float x=0,y=0,radius=0;
  ULONGLONG sampled=0;
};
static WheelMask wheelMask;
__declspec(noinline) static void sampleWheel(Dev *d){
  if(!chestWheelOpen()){wheelMask={};return;}
  auto now=GetTickCount64();
  if(now-wheelMask.sampled<70)return;
  wheelMask.sampled=now;
  constexpr int width=hudW/2,height=hudH/2;
  ComPtr<IDirect3DSurface9> crop,read;
  if(FAILED(d->CreateRenderTarget(width,height,D3DFMT_A8R8G8B8,D3DMULTISAMPLE_NONE,0,FALSE,&crop,nullptr)) ||
     FAILED(d->CreateOffscreenPlainSurface(width,height,D3DFMT_A8R8G8B8,D3DPOOL_SYSTEMMEM,&read,nullptr)) ||
     FAILED(d->StretchRect(hudSurface.Get(),nullptr,crop.Get(),nullptr,D3DTEXF_LINEAR)) ||
     FAILED(d->GetRenderTargetData(crop.Get(),read.Get())))return;
  D3DLOCKED_RECT bits{};
  if(FAILED(read->LockRect(&bits,nullptr,D3DLOCK_READONLY)))return;
  int rows[height]{},cols[width]{};
  auto pixel=[&](int x,int y){return static_cast<const BYTE*>(bits.pBits)+bits.Pitch*y+x*4;};
  for(int y=0;y<height;y++)for(int x=0;x<width;x++){
    auto p=pixel(x,y);
    if(p[0]>169 && p[1]>169 && p[2]>169){rows[y]++;cols[x]++;}
  }
  auto extent=[](int *counts,int n,int &lo,int &hi){
    int cutoff=std::max(14,*std::max_element(counts,counts+n)/5);
    lo=0;hi=n-1;
    while(lo<hi && counts[lo]<cutoff)lo++;
    while(hi>lo && counts[hi]<cutoff)hi--;
  };
  int left,right,top,bottom;
  extent(cols,width,left,right);extent(rows,height,top,bottom);
  float cx=(left+right+1)*.5f,cy=(top+bottom+1)*.5f;
  float rx=(right-left+1)*.5f,ry=(bottom-top+1)*.5f;
  if(rx>30 && ry>30 && fabsf(rx-ry)<rx*.14f){
    if(!wheelMask.radius && simulationSession)note("wheel ring %.1f %.1f radii %.1f %.1f",cx,cy,rx,ry);
    wheelMask.x=cx/width;wheelMask.y=cy/height;
    wheelMask.radius=std::min(rx,ry)-1.f;
    int votes[12]{};
    for(int y=top;y<=bottom;y++)for(int x=left;x<=right;x++){
      auto p=pixel(x,y);
      if(p[2]<80 || p[2]<2*p[0]+16 || p[2]<2*p[1]+16)continue;
      float dx=x+.5f-cx,dy=cy-y-.5f;
      float r2=(dx*dx+dy*dy)/(rx*ry);
      if(r2<.23f || r2>.79f)continue;
      int sector=(int(lroundf(atan2f(dx,dy)*6.f/XM_PI))+12)%12;
      votes[sector]++;
    }
    int winner=int(std::max_element(votes,votes+12)-votes);
    if(votes[winner]>=5){
      wheelHighlight(winner);

    }
  }
  read->UnlockRect();
}
static void drawWheel(Dev *d,float half,float centreX){
  if(automaticWheel() || !wheelMask.radius)return;
  HudVertex vertices[18]{};
  float w=half*.70f,h=w*frameH/frameW;
  auto vertex=[&](float dx,float dy){
    float u=wheelMask.x+dx*2/hudW,v=wheelMask.y+dy*2/hudH;
    return HudVertex{centreX+(u-.5f)*w-.5f,frameH*.5f+(v-.5f)*h-.5f,.5f,1,u,v};
  };
  vertices[0]=vertex(0,0);
  for(int i=0;i<=16;i++){
    float a=(i+.5f)*XM_PI/8.f;
    float r=wheelMask.radius/cosf(XM_PI/16.f);
    vertices[i+1]=vertex(cosf(a)*r,sinf(a)*r);
  }
  d->DrawPrimitiveUP(D3DPT_TRIANGLEFAN,16,vertices,sizeof(HudVertex));
}
