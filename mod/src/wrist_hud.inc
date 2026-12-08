// Capture the native HUD with its original draw order and premultiplied alpha.
static constexpr UINT hudW=1024,hudH=576;
template<class Draw> static bool captureHud(Dev *d,Draw draw,const D3DVIEWPORT9 &vp,HRESULT &result){
  ComPtr<IDirect3DSurface9> old;
  if(FAILED(d->GetRenderTarget(0,&old)) || old.Get()!=sceneOutput)return false;
  if(codexOpen()){hudWritten=false;result=S_OK;return true;}
  if(!hudTexture){
    if(FAILED(d->CreateTexture(hudW,hudH,1,D3DUSAGE_RENDERTARGET,D3DFMT_A8R8G8B8,D3DPOOL_DEFAULT,&hudTexture,nullptr)))return false;
    if(FAILED(hudTexture->GetSurfaceLevel(0,&hudSurface))){hudTexture.Reset();return false;}
  }
  RECT scissor{};d->GetScissorRect(&scissor);
  if(FAILED(d->SetRenderTarget(0,hudSurface.Get())))return false;
  if(!hudWritten)d->Clear(0,nullptr,D3DCLEAR_TARGET,0,1,0);
  D3DVIEWPORT9 hv{0,0,hudW,hudH,0,1};d->SetViewport(&hv);
  RECT scaled{MulDiv(scissor.left,hudW,vp.Width),MulDiv(scissor.top,hudH,vp.Height),
              MulDiv(scissor.right,hudW,vp.Width),MulDiv(scissor.bottom,hudH,vp.Height)};
  d->SetScissorRect(&scaled);
  D3DRENDERSTATETYPE states[]={D3DRS_SEPARATEALPHABLENDENABLE,D3DRS_SRCBLENDALPHA,D3DRS_DESTBLENDALPHA,D3DRS_BLENDOPALPHA,D3DRS_COLORWRITEENABLE,D3DRS_ZENABLE,D3DRS_ZWRITEENABLE};
  DWORD saved[7]{},values[]={TRUE,D3DBLEND_ONE,D3DBLEND_INVSRCALPHA,D3DBLENDOP_ADD,15,FALSE,FALSE};
  for(int j=0;j<7;j++){d->GetRenderState(states[j],&saved[j]);d->SetRenderState(states[j],values[j]);}
  result=draw();
  for(int j=0;j<7;j++)d->SetRenderState(states[j],saved[j]);
  d->SetRenderTarget(0,old.Get());d->SetViewport(&vp);d->SetScissorRect(&scissor);
  hudWritten=true;return true;
}
struct HudRect{float l,t,r,b;};
struct HudVertex{float x,y,z,rhw,u,v;};
#include "wheel.inc"
static ULONGLONG shopUntil,pauseUntil;
bool shopVisible(){return firstPerson && owner && GetTickCount64()<shopUntil;}
static void inspectShop(Dev* d,float nativeW,float nativeH){
  static ULONGLONG next=0;
  auto now=GetTickCount64();
  if(chestWheelOpen() || !owner || !firstPerson){shopUntil=0;return;}
  // Ordinary gameplay HUDs also satisfy the menu pixel thresholds.
  // Only probe after an interaction. Pause uses a display-only path.
  const bool request=shopRequested();
  const bool pause=now<pauseUntil;
  if((!request && !shopVisible() && !pause) || now<next)return;
  next=now+150;
  ComPtr<IDirect3DSurface9> tiny,read;
  RECT crop{0,0,LONG(hudW*nativeW),LONG(hudH*nativeH)};
  if(FAILED(d->CreateRenderTarget(96,54,D3DFMT_A8R8G8B8,D3DMULTISAMPLE_NONE,0,FALSE,&tiny,nullptr)) ||
     FAILED(d->CreateOffscreenPlainSurface(96,54,D3DFMT_A8R8G8B8,D3DPOOL_SYSTEMMEM,&read,nullptr)) ||
     FAILED(d->StretchRect(hudSurface.Get(),&crop,tiny.Get(),nullptr,D3DTEXF_LINEAR)) ||
     FAILED(d->GetRenderTargetData(tiny.Get(),read.Get())))return;
  D3DLOCKED_RECT bits{};
  if(FAILED(read->LockRect(&bits,nullptr,D3DLOCK_READONLY)))return;
  int rows=0,footer=0,centralRows=0;
  for(int y=9;y<53;y++){
    auto row=(const DWORD*)((const BYTE*)bits.pBits+y*bits.Pitch);
    int ink=0,central=0;
    for(int x=5;x<91;x++)if((row[x]>>24)>36){
      if(x<43 && y<41)++ink;
      if(x>=26 && x<68 && y>=12 && y<40)++central;
      if(y>=45 && x>40)++footer;
    }
    if(ink>=3)++rows;
    if(central>=4)++centralRows;
  }
  read->UnlockRect();
  if(simulationSession)note("shop probe rows=%d footer=%d",rows,footer);
  if(pause){
    if(centralRows>=8 && footer>=9)pauseUntil=now+450;
    return;
  }
  if((rows>=7 && footer>=9) || (centralRows>=8 && footer>=5) ||
     (request && rows>=6 && centralRows>=3)){
    if(!shopVisible())note("shop panel detected rows=%d footer=%d",rows,footer);
    shopUntil=now+440;
  }
}
static void hoodRim(Dev* d,float left,float width,float height,float axis){
  struct V{float x,y,z,rhw;DWORD color;};
  V band[258];
  d->SetTexture(0,nullptr);d->SetFVF(D3DFVF_XYZRHW|D3DFVF_DIFFUSE);
  d->SetTextureStageState(0,D3DTSS_COLORARG1,D3DTA_DIFFUSE);
  d->SetTextureStageState(0,D3DTSS_ALPHAARG1,D3DTA_DIFFUSE);
  d->SetRenderState(D3DRS_SRCBLEND,D3DBLEND_SRCALPHA);
  DWORD tones[]={0xff998675,0xffdfd2ba,0xffaa9983,0xfff3e7d2,0xbbad9a84,0x00776658};
  float stops[]={0,.72f,.79f,.86f,1.f,1.15f};
  for(int k=0;k<5;k++){
    for(int j=0;j<=128;j++){
      float x=j/128.f,t=fabsf(x-axis)/(x<axis?axis:1.f-axis);
      float edge=.014f+.029f*expf(-t*16.f)+.034f*powf(t,5.f)+.26f*powf(t,38.f);
      for(int v=0;v<2;v++)band[2*j+v]={left+x*width,edge*height*stops[k+v],.5f,1.f,tones[k+v]};
    }
    d->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP,256,band,sizeof(V));
  }
  d->SetRenderState(D3DRS_SRCBLEND,D3DBLEND_ONE);
  d->SetFVF(D3DFVF_XYZRHW|D3DFVF_TEX1);d->SetTexture(0,hudTexture.Get());
  d->SetTextureStageState(0,D3DTSS_COLORARG1,D3DTA_TEXTURE);
  d->SetTextureStageState(0,D3DTSS_ALPHAARG1,D3DTA_TEXTURE);
}
// Brief world-space contact particles. Both projections use the same origin
// and seed. No game input, second damage call or screen-space splatter.
static void drawImpact(Dev* d,int eye,float half,float left){
  if(recoil::cameraFrame!=drawFrame || recoil::responses.empty())return;
  struct V{float x,y,z,w;DWORD color;};
  V verts[6*42];auto fov=eyeFov[eye];
  auto camera=recoil::impactCamera*eyeInverse[eye];
  bool bound=false;
  for(auto& f:recoil::responses){
    float t=float(recoil::clockMs-f.start)*.001f;
    if(!f.damaged || t>.34f || t<0)continue;
    auto at=XMLoadFloat3(&f.impact),axis=XMLoadFloat3(&f.axis),up=rig::vec(0,0,1);
    auto forward=XMVector3Cross(axis,up);
    unsigned seed=f.token*2654435761u+unsigned(f.start);
    auto rnd=[&](){seed=1664525u*seed+1013904223u;return float(seed>>8)/16777216.f;};
    int n=0;
    for(int k=0;k<42;k++){
      float side=(rnd()-.5f)*2.5f,back=.12f+rnd()*.66f,rise=(rnd()-.32f)*2.2f;
      auto velocity=axis*(side+f.turn*1.5f)-forward*back+up*rise;
      float size=.002f+.006f*rnd(),life=.11f+.23f*rnd();
      if(t>=life)continue;
      float a=t+.016f;
      auto point=at+velocity*a-up*(4.9f*a*a);
      auto p=XMVector3TransformCoord(point,camera);
      auto v=XMVector3TransformNormal(velocity-up*(9.8f*a),camera);
      float depth=-XMVectorGetZ(p);
      if(!(depth>.27f && depth<3.6f))continue;
      float scale=half/(depth*(fov.y-fov.x));
      float x=left+(XMVectorGetX(p)-depth*fov.x)*scale;
      float y=frameH*(fov.w-XMVectorGetY(p)/depth)/(fov.w-fov.z);
      float dx=XMVectorGetX(v)*scale*.014f,dy=-XMVectorGetY(v)*scale*.014f;
      float width=std::clamp(size*scale,.65f,5.f),len=sqrtf(dx*dx+dy*dy)+.001f;
      float nx=-dy*width/len,ny=dx*width/len;
      DWORD color=(DWORD(235.f*std::min(1.f,(life-t)*12.f))<<24)|(k%3?0x00820c0c:0x00590909);
      V shape[]={{x+nx,y+ny,.5f,1,color},{x+dx*.32f,y+dy*.32f,.5f,1,color},{x-nx,y-ny,.5f,1,color},{x-dx,y-dy,.5f,1,color}};
      for(int j:{0,1,2,2,3,0})verts[n++]=shape[j];
    }
    if(!n)continue;
    if(!bound){
      d->SetTexture(0,nullptr);d->SetFVF(D3DFVF_XYZRHW|D3DFVF_DIFFUSE);
      d->SetTextureStageState(0,D3DTSS_COLORARG1,D3DTA_DIFFUSE);
      d->SetTextureStageState(0,D3DTSS_ALPHAARG1,D3DTA_DIFFUSE);
      d->SetRenderState(D3DRS_SRCBLEND,D3DBLEND_SRCALPHA);bound=true;
    }
    auto result=d->DrawPrimitiveUP(D3DPT_TRIANGLELIST,n/3,verts,sizeof(V));
    if(simulationSession && t<.1f)note("VR hit effect token=%u eye=%d particles=%d result=%x",f.token,eye,n/6,result);
  }
  if(bound){
    d->SetRenderState(D3DRS_SRCBLEND,D3DBLEND_ONE);
    d->SetFVF(D3DFVF_XYZRHW|D3DFVF_TEX1);d->SetTexture(0,hudTexture.Get());
    d->SetTextureStageState(0,D3DTSS_COLORARG1,D3DTA_TEXTURE);
    d->SetTextureStageState(0,D3DTSS_ALPHAARG1,D3DTA_TEXTURE);
  }
}
static void composeHud(Dev *d){
  if(!hudWritten)return;
  ComPtr<IDirect3DSurface9> target;d->GetRenderTarget(0,&target);
  if(target.Get()!=sceneOutput)return;
  ComPtr<IDirect3DStateBlock9> state;
  if(FAILED(d->CreateStateBlock(D3DSBT_ALL,&state)))return;
  hudWritten=false;
  d->SetVertexShader(nullptr);d->SetPixelShader(nullptr);d->SetFVF(D3DFVF_XYZRHW|D3DFVF_TEX1);
  d->SetRenderState(D3DRS_ZENABLE,FALSE);d->SetRenderState(D3DRS_ZWRITEENABLE,FALSE);
  d->SetRenderState(D3DRS_STENCILENABLE,FALSE);d->SetRenderState(D3DRS_SCISSORTESTENABLE,FALSE);
  d->SetRenderState(D3DRS_ALPHATESTENABLE,FALSE);d->SetRenderState(D3DRS_CULLMODE,D3DCULL_NONE);
  d->SetRenderState(D3DRS_COLORWRITEENABLE,15);d->SetRenderState(D3DRS_ALPHABLENDENABLE,TRUE);
  d->SetRenderState(D3DRS_BLENDOP,D3DBLENDOP_ADD);d->SetRenderState(D3DRS_SRCBLEND,D3DBLEND_ONE);
  d->SetRenderState(D3DRS_DESTBLEND,D3DBLEND_INVSRCALPHA);d->SetRenderState(D3DRS_SEPARATEALPHABLENDENABLE,FALSE);
  d->SetTexture(0,hudTexture.Get());
  d->SetTextureStageState(0,D3DTSS_COLOROP,D3DTOP_SELECTARG1);d->SetTextureStageState(0,D3DTSS_COLORARG1,D3DTA_TEXTURE);
  d->SetTextureStageState(0,D3DTSS_ALPHAOP,D3DTOP_SELECTARG1);d->SetTextureStageState(0,D3DTSS_ALPHAARG1,D3DTA_TEXTURE);
  d->SetTextureStageState(0,D3DTSS_TEXCOORDINDEX,0);d->SetTextureStageState(0,D3DTSS_TEXTURETRANSFORMFLAGS,D3DTTFF_DISABLE);
  d->SetTextureStageState(1,D3DTSS_COLOROP,D3DTOP_DISABLE);
  d->SetSamplerState(0,D3DSAMP_MINFILTER,D3DTEXF_LINEAR);d->SetSamplerState(0,D3DSAMP_MAGFILTER,D3DTEXF_LINEAR);
  // Rectangles are normalized in the native full-screen UI coordinate system.
  HudRect pieces[]={{.052f,.054f,.39f,.17f},{.027f,.674f,.245f,.866f},{.64f,.61f,.795f,.84f},
                    {.551f,.028f,.842f,.31f},{.028f,.312f,.327f,.575f}};
  const float scaleX=(float(desktopW)/frameW)*(2272.f/1920.f);
  const float scaleY=(float(desktopH)/frameH)*(1216.f/1080.f);
  float nativeW=std::min(1.f,float(desktopW)/frameW),nativeH=std::min(1.f,float(desktopH)/frameH);
  if(GetAsyncKeyState(VK_ESCAPE)&0x8000)pauseUntil=GetTickCount64()+2000;
  const bool nativeInfo=showNativeInfo() || GetTickCount64()<pauseUntil;
  if(!showNativeInfo())inspectShop(d,nativeW,nativeH);
  static bool hood=false;static ULONGLONG nextRead;
  if(GetTickCount64()>=nextRead){hood=bookRead(L"Camera",L"WhiteHood",0)!=0;nextRead=GetTickCount64()+300;}
  sampleWheel(d);
  for(auto &rect:pieces){rect.l*=scaleX;rect.r*=scaleX;rect.t*=scaleY;rect.b*=scaleY;}
  // Fourth cut is the upper-right gameplay action legend.
  // Keep subtitles, contextual prompts and the rest of the screen HUD intact.
  std::vector<HudRect> screen{{0,0,nativeW,nativeH}};
  const bool gameplay=owner && shiftValid && !codexOpen();
  float sharedSpan=.67f;
  for(int i=0;i<2;i++){
    auto f=eyes[i].fov;
    sharedSpan=std::min(sharedSpan,poseLimits::hudSpan(tanf(f.angleLeft),tanf(f.angleRight),tanf(f.angleUp),tanf(f.angleDown)));
  }
  for(int region=0;region<(gameplay?5:3);region++){
    auto cut=pieces[region];
    // Exclude the full native corner around each extracted widget. Sampling
    // beyond the desktop canvas can otherwise recover clipped glyphs.
    if(gameplay){
      if(region==0){cut.l=cut.t=0;cut.r=std::max(cut.r,.47f*nativeW);cut.b=.22f*nativeH;}
      if(region==1){cut.l=0;cut.b=nativeH;cut.r=.31f*nativeW;}
      if(region==2){cut.r=nativeW;cut.b=nativeH;cut.l=.70f*nativeW;}
      if(region==3){cut.t=0;cut.r=nativeW;cut.l=.59f*nativeW;cut.b=.36f*nativeH;}
    }
    std::vector<HudRect> next;
    for(auto rect:screen){
      float l=std::max(rect.l,cut.l),r=std::min(rect.r,cut.r),t=std::max(rect.t,cut.t),b=std::min(rect.b,cut.b);
      if(l>=r || t>=b){next.push_back(rect);continue;}
      if(rect.t<t)next.push_back({rect.l,rect.t,rect.r,t});
      if(rect.b>b)next.push_back({rect.l,b,rect.r,rect.b});
      if(rect.l<l)next.push_back({rect.l,t,l,b});
      if(rect.r>r)next.push_back({r,t,rect.r,b});
    }
    screen.swap(next);
  }
  auto hudView=[](const XrView &e){
    auto q=e.pose.orientation;auto pos=e.pose.position;
    return XMMatrixRotationY(originYaw)*XMMatrixTranslation(origin.x-pos.x,origin.y-pos.y,origin.z-pos.z)*XMMatrixTranspose(XMMatrixRotationQuaternion(XMVectorSet(q.x,q.y,q.z,q.w)));
  };
  static bool mapRaised=false;
  bool previouslyRaised=mapRaised;
  mapRaised=false;
  const auto mapCenter=rig::vec(-.485f,-.010f,.92f);
  if(firstPerson && rightHandDrawn && rig::arms[1].valid && !codexOpen() && !chestWheelOpen()){
    auto hand=rig::arms[1].hand;
    auto centre=XMVector3TransformCoord(mapCenter,hand);
    auto head=(rig::point(eyes[0].pose.position)+rig::point(eyes[1].pose.position))*.5f;
    auto toHead=XMVector3TransformNormal(head-rig::point(origin),XMMatrixRotationY(-originYaw))-centre;
    auto normal=XMVector3TransformNormal(rig::vec(-1,0,0),hand);
    float distance=rig::length(toHead);
    float facing=XMVectorGetX(XMVector3Dot(normal,toHead));
    mapRaised=distance>.09f && distance<(previouslyRaised?.50f:.44f) &&
      XMVectorGetY(toHead)<(previouslyRaised?.29f:.24f) && facing>distance*(previouslyRaised?.32f:.48f);
  }
  if(simulationSession && mapRaised!=previouslyRaised)note("right hand map %s",mapRaised?"raised":"lowered");
  auto widgetPoint=[&](int part,HudRect rect,float sx,float sy,const XMMATRIX& eyeView){
    int side=part==1?0:1;
    float sign=side==0?1.f:-1.f;
    bool forearm=part==0;
    auto &arm=rig::arms[side];
    auto matrix=forearm?arm.lower:arm.hand;
    auto center=forearm?rig::vec(sign*.36f,-.055f,1.085f):rig::vec(sign*.46f,-.010f,.92f);
    auto right=forearm?rig::unit(rig::vec(sign*.12f,0,-.17f)):rig::vec(0,1,0);
    auto orientation=XMVector3TransformNormal(right,matrix*eyeView);
    float roll=forearm?atan2f(XMVectorGetY(orientation),XMVectorGetX(orientation)):0.f;
    if(cosf(roll)<0)roll+=XM_PI;
    // Offset from the dorsal surface and keep the native widget aspect.
    center+=rig::vec(sign*.025f,0,0);
    float width=forearm?.21f:(part==1?.16f:.115f);
    float height=width*(rect.b-rect.t)*hudH/((rect.r-rect.l)*hudW);
    auto at=XMVector3TransformCoord(center,matrix*eyeView);
    // Keep lettering legible on an oblique wrist while following its position in stereo.
    at+=rig::vec(cosf(roll),sinf(roll),0)*((sx-.5f)*width);
    at+=rig::vec(sinf(roll),-cosf(roll),0)*((sy-.5f)*height);
    if(part==2){
      auto local=mapCenter+rig::vec(0,1,0)*((sx-.5f)*.092f)+rig::vec(0,0,1)*((sy-.5f)*height*.8f);
      at=XMVector3TransformCoord(local,matrix*eyeView);
    }
    return at;
  };
  // One visibility decision per widget. Test the exact projected corners
  // used below so neither eye shows stray diamonds or currency glyphs.
  bool visible[3]={firstPerson && rig::arms[1].valid,firstPerson && rig::arms[0].valid,mapRaised};
  for(int part=0;part<3;part++)for(int i=0;i<2 && visible[part];i++){
    auto &e=eyes[i];auto view=hudView(e);
    for(int j=0;j<4;j++){
      auto at=widgetPoint(part,pieces[part],float(j&1),float(j>>1),view);
      float z=-XMVectorGetZ(at),x=XMVectorGetX(at),y=XMVectorGetY(at);
      if(!(z>.035f && x>z*(tanf(e.fov.angleLeft)+.015f) && x<z*(tanf(e.fov.angleRight)-.015f) &&
           y>z*(tanf(e.fov.angleDown)+.015f) && y<z*(tanf(e.fov.angleUp)-.015f))){
        visible[part]=false;break;
      }
    }
  }
  for(int eye=0;eye<2;eye++){
    float half=frameW*.5f;
    D3DVIEWPORT9 vp{DWORD(half*eye),0,DWORD(half),frameH,0,1};d->SetViewport(&vp);
    auto &e=eyes[eye];float l=tanf(e.fov.angleLeft),r=tanf(e.fov.angleRight),u=tanf(e.fov.angleUp),b=tanf(e.fov.angleDown);
    auto eyeView=hudView(e);
    auto quad=[&](HudRect rect,int part){
      HudVertex vertices[4];
      if(part>=0 && !visible[part])return;
      for(int j=0;j<4;j++){
        float sx=float(j&1),sy=float(j>>1),tx=sx?rect.r:rect.l,ty=sy?rect.b:rect.t;
        float x,y,w=1;
        if(part<0){
          float sxHud=tx/nativeW-.5f,syHud=ty/nativeH-.5f;
          if(part==-3){sxHud=.09f+(tx-rect.l)/nativeW;syHud=(ty-rect.t)/nativeH-.13f;}
          x=half*(sxHud*2*sharedSpan-l)/(r-l);
          y=frameH*(u+syHud*sharedSpan*1.125f)/(u-b);
        }else{
          auto at=widgetPoint(part,rect,sx,sy,eyeView);
          float depth=-XMVectorGetZ(at);if(depth<.035f)return;
          w=1/depth;x=(XMVectorGetX(at)*w-l)/(r-l)*half;y=(u-XMVectorGetY(at)*w)/(u-b)*frameH;
        }
        vertices[j]={vp.X+x-.5f,y-.5f,.5f,w,tx,ty};
      }
      d->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP,2,vertices,sizeof(HudVertex));
    };
    if(chestWheelOpen()){drawWheel(d,half,vp.X+half*(-l)/(r-l));continue;}
    if(!firstPerson || !owner || !shiftValid){quad({0,0,nativeW,nativeH},-1);continue;}
    if(shopVisible() || nativeInfo){
      // Preserve native non-alpha backing plates already present in the eye.
      quad({0,0,nativeW,nativeH},-4);continue;
    }
    if(gameplay)drawImpact(d,eye,half,float(vp.X));
    if(hood && gameplay)hoodRim(d,float(vp.X),half,float(frameH),-l/(r-l));
    // Gameplay keeps the subtitle strip and physical wrist widgets only.
    // The inventory/Villa notification layer also contains untextured tabs.
    if(gameplay)quad({.32f*nativeW,.82f*nativeH,.68f*nativeW,.966f*nativeH},-1);
    else for(auto rect:screen)quad(rect,-1);
    // Leave the upper-right action legend out of the first-person composition.
    for(int part=0;part<3;part++){
      auto widget=pieces[part];
      // Blank chest tabs occupy the upper 55% of the left wrist capture.
      // Crop only its UVs and corresponding quad, preserving the coin row.
      if(gameplay && part==1)widget.t=.783f*scaleY;
      quad(widget,part);
    }

    if(pistolAiming() && rig::arms[0].valid){
      auto sight=rig::leftGunSight();
      // Project one common 3D point into both eyes, using current candidate depth.
      auto at=XMVector3TransformCoord(sight.start+rig::unit(sight.end-sight.start)*gunSightDistance,eyeView);
      float depth=-XMVectorGetZ(at);
      if(depth>.05f){
        float x=vp.X+(XMVectorGetX(at)/depth-l)/(r-l)*half;
        float y=(u-XMVectorGetY(at)/depth)/(u-b)*frameH;
        float radius=std::max(12.f,half*.018f);
        d->SetTextureStageState(0,D3DTSS_COLORARG1,D3DTA_TFACTOR);
        d->SetTextureStageState(0,D3DTSS_ALPHAARG1,D3DTA_TFACTOR);
        auto line=[&](float ax,float ay,float bx,float by,float thickness){
          float dx=bx-ax,dy=by-ay;
          float k=thickness/sqrtf(dx*dx+dy*dy);
          float nx=-dy*k,ny=dx*k;
          HudVertex vertices[4];
          for(int i=0;i<4;i++){
            float sign=(i&1)?1.f:-1.f;
            vertices[i]={x+radius*((i&2)?bx:ax)+sign*nx,y+radius*((i&2)?by:ay)+sign*ny,.5f,1,0,0};
          }
          d->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP,2,vertices,sizeof(HudVertex));
        };
        // Two flared arches, a curved base and an unobstructed centre dot.
        const float points[][2]={{0,-1},{.32f,-.25f},{.57f,.24f},{.89f,.50f},
                                 {.54f,.43f},{.65f,.63f},{.36f,.79f},{0,.87f}};
        for(int pass=0;pass<2;pass++){
          DWORD color=pass?(gunTargetInSights()?0xffff6550:0xfff7e8ce):0xff201815;
          d->SetRenderState(D3DRS_TEXTUREFACTOR,color);
          for(float sign:{-1.f,1.f})for(int k=1;k<8;k++)
            line(sign*points[k-1][0],points[k-1][1],sign*points[k][0],points[k][1],radius*(pass?.055f:.106f));
          d->SetRenderState(D3DRS_TEXTUREFACTOR,pass?0xffffffff:0xff130e0b);
          HudVertex dot[18]={{x,y,.5f,1,0,0}};
          for(int j=0;j<=16;j++){
            float angle=XM_2PI*j/16,rad=radius*(pass?.12f:.19f);
            dot[j+1]={x+cosf(angle)*rad,y+sinf(angle)*rad,.5f,1,0,0};
          }
          d->DrawPrimitiveUP(D3DPT_TRIANGLEFAN,16,dot,sizeof(HudVertex));
        }
        d->SetTextureStageState(0,D3DTSS_COLORARG1,D3DTA_TEXTURE);
        d->SetTextureStageState(0,D3DTSS_ALPHAARG1,D3DTA_TEXTURE);
      }
    }
  }
  state->Apply();
  static bool seen=false;if(!seen){seen=true;note("native HUD routed to right hand, left hand and right forearm");}
}
