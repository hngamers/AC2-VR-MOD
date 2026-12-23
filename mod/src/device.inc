// A query against the original flat camera cannot establish occlusion in both
// eyes. Preserve driver scheduling, polling and device-loss errors.
class EyeOcclusionQuery final : public IDirect3DQuery9 {
  ComPtr<IDirect3DQuery9> query;
  LONG refs = 1;

public:
  explicit EyeOcclusionQuery(IDirect3DQuery9 *q) { query.Attach(q); }
  HRESULT WINAPI QueryInterface(REFIID id, void **out) override {
    if (!out)
      return E_POINTER;
    *out = nullptr;
    if (id != __uuidof(IUnknown) && id != __uuidof(IDirect3DQuery9))
      return E_NOINTERFACE;
    *out = this;
    AddRef();
    return S_OK;
  }
  ULONG WINAPI AddRef() override { return InterlockedIncrement(&refs); }
  ULONG WINAPI Release() override {
    auto n = InterlockedDecrement(&refs);
    if (!n)
      delete this;
    return n;
  }
  HRESULT WINAPI GetDevice(IDirect3DDevice9 **out) override {
    return query->GetDevice(out);
  }
  D3DQUERYTYPE WINAPI GetType() override { return query->GetType(); }
  DWORD WINAPI GetDataSize() override { return query->GetDataSize(); }
  HRESULT WINAPI Issue(DWORD flags) override { return query->Issue(flags); }
  HRESULT WINAPI GetData(void *out, DWORD size, DWORD flags) override {
    auto hr = query->GetData(out, size, flags);
    if (hr == S_OK && render && out && size == sizeof(DWORD)) {
      auto &pixels = *static_cast<DWORD *>(out);
      if (pixels < 25) {
        static bool logged = false;
        if (!logged) {
          note("VR retained geometry from a flat occlusion query");
          logged = true;
        }
        pixels = 25;
      }
    }
    return hr;
  }
};
class GameDevice final : public IDirect3DDevice9 {
  Dev *device;

public:
  explicit GameDevice(Dev *d) : device(d) {}
  HRESULT WINAPI QueryInterface(REFIID riid, void **ppvObj) override {
    if (riid == __uuidof(IDirect3DDevice9) || riid == __uuidof(IUnknown)) {
      if (!ppvObj)
        return E_POINTER;
      *ppvObj = this;
      AddRef();
      return S_OK;
    }
    return device->QueryInterface(riid, ppvObj);
  }
  ULONG WINAPI AddRef() override { return device->AddRef(); }
  ULONG WINAPI Release() override {
    auto n = device->Release();
    if (!n)
      delete this;
    return n;
  }
  HRESULT WINAPI TestCooperativeLevel() override {
    return device->TestCooperativeLevel();
  }
  UINT WINAPI GetAvailableTextureMem() override {
    return device->GetAvailableTextureMem();
  }
  HRESULT WINAPI EvictManagedResources() override {
    return device->EvictManagedResources();
  }
  HRESULT WINAPI GetDirect3D(IDirect3D9 **ppD3D9) override {
    return device->GetDirect3D(ppD3D9);
  }
  HRESULT WINAPI GetDeviceCaps(D3DCAPS9 *pCaps) override {
    return device->GetDeviceCaps(pCaps);
  }
  HRESULT WINAPI GetDisplayMode(UINT iSwapChain,
                                D3DDISPLAYMODE *pMode) override {
    return device->GetDisplayMode(iSwapChain, pMode);
  }
  HRESULT WINAPI
  GetCreationParameters(D3DDEVICE_CREATION_PARAMETERS *pParameters) override {
    return device->GetCreationParameters(pParameters);
  }
  HRESULT WINAPI SetCursorProperties(
      UINT XHotSpot, UINT YHotSpot, IDirect3DSurface9 *pCursorBitmap) override {
    return device->SetCursorProperties(XHotSpot, YHotSpot, pCursorBitmap);
  }
  void WINAPI SetCursorPosition(int X, int Y, DWORD Flags) override {
    return device->SetCursorPosition(X, Y, Flags);
  }
  BOOL WINAPI ShowCursor(BOOL bShow) override {
    return device->ShowCursor(bShow);
  }
  HRESULT WINAPI
  CreateAdditionalSwapChain(D3DPRESENT_PARAMETERS *pPresentationParameters,
                            IDirect3DSwapChain9 **pSwapChain) override {
    return device->CreateAdditionalSwapChain(pPresentationParameters,
                                             pSwapChain);
  }
  HRESULT WINAPI GetSwapChain(UINT iSwapChain,
                              IDirect3DSwapChain9 **pSwapChain) override {
    return device->GetSwapChain(iSwapChain, pSwapChain);
  }
  UINT WINAPI GetNumberOfSwapChains() override {
    return device->GetNumberOfSwapChains();
  }
  HRESULT WINAPI
  Reset(D3DPRESENT_PARAMETERS *pPresentationParameters) override {
    return onReset(device, pPresentationParameters);
  }
  HRESULT WINAPI Present(CONST RECT *pSourceRect, CONST RECT *pDestRect,
                         HWND hDestWindowOverride,
                         CONST RGNDATA *pDirtyRegion) override {
    return onPresent(device, pSourceRect, pDestRect, hDestWindowOverride,
                     pDirtyRegion);
  }
  HRESULT WINAPI GetBackBuffer(UINT iSwapChain, UINT iBackBuffer,
                               D3DBACKBUFFER_TYPE Type,
                               IDirect3DSurface9 **ppBackBuffer) override {
    return device->GetBackBuffer(iSwapChain, iBackBuffer, Type, ppBackBuffer);
  }
  HRESULT WINAPI GetRasterStatus(UINT iSwapChain,
                                 D3DRASTER_STATUS *pRasterStatus) override {
    return device->GetRasterStatus(iSwapChain, pRasterStatus);
  }
  HRESULT WINAPI SetDialogBoxMode(BOOL bEnableDialogs) override {
    return device->SetDialogBoxMode(bEnableDialogs);
  }
  void WINAPI SetGammaRamp(UINT iSwapChain, DWORD Flags,
                           CONST D3DGAMMARAMP *pRamp) override {
    return device->SetGammaRamp(iSwapChain, Flags, pRamp);
  }
  void WINAPI GetGammaRamp(UINT iSwapChain, D3DGAMMARAMP *pRamp) override {
    return device->GetGammaRamp(iSwapChain, pRamp);
  }
  HRESULT WINAPI CreateTexture(UINT Width, UINT Height, UINT Levels,
                               DWORD Usage, D3DFORMAT Format, D3DPOOL Pool,
                               IDirect3DTexture9 **ppTexture,
                               HANDLE *pSharedHandle) override {
    if(Usage&(D3DUSAGE_RENDERTARGET|D3DUSAGE_DEPTHSTENCIL))sceneDimensions(Width,Height);
    if(extendedDevice && Pool==D3DPOOL_MANAGED){
      // Compressed video textures require complete 4x4 blocks at level zero.
      bool compressed=Format==D3DFMT_DXT1 || Format==D3DFMT_DXT2 ||
          Format==D3DFMT_DXT3 || Format==D3DFMT_DXT4 || Format==D3DFMT_DXT5;
      if(compressed && ((Width|Height)&3)){
        static unsigned logged=0;
        if(logged++<3)note("align compressed texture %ux%u",Width,Height);
        Width=(Width+3u)&~3u;
        Height=(Height+3u)&~3u;
      }
      HRESULT result=device->CreateTexture(Width,Height,Levels,Usage|D3DUSAGE_DYNAMIC,
          Format,D3DPOOL_DEFAULT,ppTexture,pSharedHandle);
      if(FAILED(result))note("texture error %lx size %ux%u format %x usage %lx",result,Width,Height,Format,Usage);
      return result;
    }
    return device->CreateTexture(Width, Height, Levels, Usage, Format, Pool,
                                 ppTexture, pSharedHandle);
  }
  HRESULT WINAPI CreateVolumeTexture(UINT Width, UINT Height, UINT Depth,
                                     UINT Levels, DWORD Usage, D3DFORMAT Format,
                                     D3DPOOL Pool,
                                     IDirect3DVolumeTexture9 **ppVolumeTexture,
                                     HANDLE *pSharedHandle) override {
    if(extendedDevice && Pool==D3DPOOL_MANAGED){
      Pool=D3DPOOL_DEFAULT;
      Usage|=D3DUSAGE_DYNAMIC;
    }
    return device->CreateVolumeTexture(Width, Height, Depth, Levels, Usage,
                                       Format, Pool, ppVolumeTexture,
                                       pSharedHandle);
  }
  HRESULT WINAPI CreateCubeTexture(UINT EdgeLength, UINT Levels, DWORD Usage,
                                   D3DFORMAT Format, D3DPOOL Pool,
                                   IDirect3DCubeTexture9 **ppCubeTexture,
                                   HANDLE *pSharedHandle) override {
    if(extendedDevice && Pool==D3DPOOL_MANAGED){
      Pool=D3DPOOL_DEFAULT;
      Usage|=D3DUSAGE_DYNAMIC;
    }
    return device->CreateCubeTexture(EdgeLength, Levels, Usage, Format, Pool,
                                     ppCubeTexture, pSharedHandle);
  }
  HRESULT WINAPI CreateVertexBuffer(UINT Length, DWORD Usage, DWORD FVF,
                                    D3DPOOL Pool,
                                    IDirect3DVertexBuffer9 **ppVertexBuffer,
                                    HANDLE *pSharedHandle) override {
    if(extendedDevice && Pool==D3DPOOL_MANAGED){
      Pool=D3DPOOL_DEFAULT;
    }
    return device->CreateVertexBuffer(Length, Usage, FVF, Pool, ppVertexBuffer,
                                      pSharedHandle);
  }
  HRESULT WINAPI CreateIndexBuffer(UINT Length, DWORD Usage, D3DFORMAT Format,
                                   D3DPOOL Pool,
                                   IDirect3DIndexBuffer9 **ppIndexBuffer,
                                   HANDLE *pSharedHandle) override {
    if(extendedDevice && Pool==D3DPOOL_MANAGED){
      Pool=D3DPOOL_DEFAULT;
    }
    return device->CreateIndexBuffer(Length, Usage, Format, Pool, ppIndexBuffer,
                                     pSharedHandle);
  }
  HRESULT WINAPI CreateRenderTarget(UINT Width, UINT Height, D3DFORMAT Format,
                                    D3DMULTISAMPLE_TYPE MultiSample,
                                    DWORD MultisampleQuality, BOOL Lockable,
                                    IDirect3DSurface9 **ppSurface,
                                    HANDLE *pSharedHandle) override {
    sceneDimensions(Width,Height);
    return device->CreateRenderTarget(Width, Height, Format, MultiSample,
                                      MultisampleQuality, Lockable, ppSurface,
                                      pSharedHandle);
  }
  HRESULT WINAPI CreateDepthStencilSurface(
      UINT Width, UINT Height, D3DFORMAT Format,
      D3DMULTISAMPLE_TYPE MultiSample, DWORD MultisampleQuality, BOOL Discard,
      IDirect3DSurface9 **ppSurface, HANDLE *pSharedHandle) override {
    sceneDimensions(Width,Height);
    return device->CreateDepthStencilSurface(Width, Height, Format, MultiSample,
                                             MultisampleQuality, Discard,
                                             ppSurface, pSharedHandle);
  }
  HRESULT WINAPI UpdateSurface(IDirect3DSurface9 *pSourceSurface,
                               CONST RECT *pSourceRect,
                               IDirect3DSurface9 *pDestinationSurface,
                               CONST POINT *pDestPoint) override {
    return device->UpdateSurface(pSourceSurface, pSourceRect,
                                 pDestinationSurface, pDestPoint);
  }
  HRESULT WINAPI
  UpdateTexture(IDirect3DBaseTexture9 *pSourceTexture,
                IDirect3DBaseTexture9 *pDestinationTexture) override {
    return device->UpdateTexture(pSourceTexture, pDestinationTexture);
  }
  HRESULT WINAPI GetRenderTargetData(IDirect3DSurface9 *pRenderTarget,
                                     IDirect3DSurface9 *pDestSurface) override {
    return device->GetRenderTargetData(pRenderTarget, pDestSurface);
  }
  HRESULT WINAPI GetFrontBufferData(UINT iSwapChain,
                                    IDirect3DSurface9 *pDestSurface) override {
    return device->GetFrontBufferData(iSwapChain, pDestSurface);
  }
  HRESULT WINAPI StretchRect(IDirect3DSurface9 *pSourceSurface,
                             CONST RECT *pSourceRect,
                             IDirect3DSurface9 *pDestSurface,
                             CONST RECT *pDestRect,
                             D3DTEXTUREFILTERTYPE Filter) override {
    if(sceneOutput && pSourceSurface==desktopBack.Get())pSourceSurface=sceneOutput;
    if(sceneOutput && pDestSurface==desktopBack.Get())pDestSurface=sceneOutput;
    RECT src{},dst{};
    if(pSourceRect && largeSurface(pSourceSurface) && pSourceRect->right<=LONG(desktopW) && pSourceRect->bottom<=LONG(desktopH)){src=sceneRect(*pSourceRect);pSourceRect=&src;}
    if(pDestRect && largeSurface(pDestSurface) && pDestRect->right<=LONG(desktopW) && pDestRect->bottom<=LONG(desktopH)){dst=sceneRect(*pDestRect);pDestRect=&dst;}
    return device->StretchRect(pSourceSurface, pSourceRect, pDestSurface,
                               pDestRect, Filter);
  }
  HRESULT WINAPI ColorFill(IDirect3DSurface9 *pSurface, CONST RECT *pRect,
                           D3DCOLOR color) override {
    return device->ColorFill(pSurface, pRect, color);
  }
  HRESULT WINAPI CreateOffscreenPlainSurface(UINT Width, UINT Height,
                                             D3DFORMAT Format, D3DPOOL Pool,
                                             IDirect3DSurface9 **ppSurface,
                                             HANDLE *pSharedHandle) override {
    return device->CreateOffscreenPlainSurface(Width, Height, Format, Pool,
                                               ppSurface, pSharedHandle);
  }
  HRESULT WINAPI SetRenderTarget(DWORD RenderTargetIndex,
                                 IDirect3DSurface9 *pRenderTarget) override {
    if(sceneOutput && pRenderTarget==desktopBack.Get())pRenderTarget=sceneOutput;
    if(!RenderTargetIndex && litWritten && pRenderTarget!=litTarget.Get())storeLitScene(device);
    auto hr=device->SetRenderTarget(RenderTargetIndex,pRenderTarget);
    if(!RenderTargetIndex && SUCCEEDED(hr)){
      D3DSURFACE_DESC desc{};
      onLargeTarget=pRenderTarget && SUCCEEDED(pRenderTarget->GetDesc(&desc)) && desc.Width==frameW && desc.Height==frameH;
    }
    return hr;
  }
  HRESULT WINAPI GetRenderTarget(DWORD RenderTargetIndex,
                                 IDirect3DSurface9 **ppRenderTarget) override {
    return device->GetRenderTarget(RenderTargetIndex, ppRenderTarget);
  }
  HRESULT WINAPI
  SetDepthStencilSurface(IDirect3DSurface9 *pNewZStencil) override {
    return device->SetDepthStencilSurface(pNewZStencil);
  }
  HRESULT WINAPI
  GetDepthStencilSurface(IDirect3DSurface9 **ppZStencilSurface) override {
    return device->GetDepthStencilSurface(ppZStencilSurface);
  }
  HRESULT WINAPI BeginScene() override { return device->BeginScene(); }
  HRESULT WINAPI EndScene() override { if(device==primary){if(!codexOpen())composeHud(device);drawBook(device,false);}return device->EndScene(); }
  HRESULT WINAPI Clear(DWORD Count, CONST D3DRECT *pRects, DWORD Flags,
                       D3DCOLOR Color, float Z, DWORD Stencil) override {
    if(sceneOutput && onLargeTarget && Count==1 && pRects && pRects->x1==0 && pRects->y1==0 && pRects->x2==LONG(desktopW) && pRects->y2==LONG(desktopH)){
      D3DRECT full{0,0,LONG(frameW),LONG(frameH)};return device->Clear(1,&full,Flags,Color,Z,Stencil);
    }
    return device->Clear(Count, pRects, Flags, Color, Z, Stencil);
  }
  HRESULT WINAPI SetTransform(D3DTRANSFORMSTATETYPE State,
                              CONST D3DMATRIX *pMatrix) override {
    return device->SetTransform(State, pMatrix);
  }
  HRESULT WINAPI GetTransform(D3DTRANSFORMSTATETYPE State,
                              D3DMATRIX *pMatrix) override {
    return device->GetTransform(State, pMatrix);
  }
  HRESULT WINAPI MultiplyTransform(D3DTRANSFORMSTATETYPE state,
                                   CONST D3DMATRIX *matrix) override {
    return device->MultiplyTransform(state, matrix);
  }
  HRESULT WINAPI SetViewport(CONST D3DVIEWPORT9 *pViewport) override {
    if(sceneOutput && onLargeTarget && pViewport && pViewport->Width==desktopW && pViewport->Height==desktopH){
      auto vp=*pViewport;vp.Width=frameW;vp.Height=frameH;return device->SetViewport(&vp);
    }
    return device->SetViewport(pViewport);
  }
  HRESULT WINAPI GetViewport(D3DVIEWPORT9 *pViewport) override {
    return device->GetViewport(pViewport);
  }
  HRESULT WINAPI SetMaterial(CONST D3DMATERIAL9 *pMaterial) override {
    return device->SetMaterial(pMaterial);
  }
  HRESULT WINAPI GetMaterial(D3DMATERIAL9 *pMaterial) override {
    return device->GetMaterial(pMaterial);
  }
  HRESULT WINAPI SetLight(DWORD Index, CONST D3DLIGHT9 *light) override {
    return device->SetLight(Index, light);
  }
  HRESULT WINAPI GetLight(DWORD Index, D3DLIGHT9 *light) override {
    return device->GetLight(Index, light);
  }
  HRESULT WINAPI LightEnable(DWORD Index, BOOL Enable) override {
    return device->LightEnable(Index, Enable);
  }
  HRESULT WINAPI GetLightEnable(DWORD Index, BOOL *pEnable) override {
    return device->GetLightEnable(Index, pEnable);
  }
  HRESULT WINAPI SetClipPlane(DWORD Index, CONST float *pPlane) override {
    return device->SetClipPlane(Index, pPlane);
  }
  HRESULT WINAPI GetClipPlane(DWORD Index, float *pPlane) override {
    return device->GetClipPlane(Index, pPlane);
  }
  HRESULT WINAPI SetRenderState(D3DRENDERSTATETYPE State,
                                DWORD Value) override {
    return device->SetRenderState(State, Value);
  }
  HRESULT WINAPI GetRenderState(D3DRENDERSTATETYPE State,
                                DWORD *pValue) override {
    return device->GetRenderState(State, pValue);
  }
  HRESULT WINAPI CreateStateBlock(D3DSTATEBLOCKTYPE Type,
                                  IDirect3DStateBlock9 **ppSB) override {
    return device->CreateStateBlock(Type, ppSB);
  }
  HRESULT WINAPI BeginStateBlock() override {
    return device->BeginStateBlock();
  }
  HRESULT WINAPI EndStateBlock(IDirect3DStateBlock9 **ppSB) override {
    return device->EndStateBlock(ppSB);
  }
  HRESULT WINAPI SetClipStatus(CONST D3DCLIPSTATUS9 *pClipStatus) override {
    return device->SetClipStatus(pClipStatus);
  }
  HRESULT WINAPI GetClipStatus(D3DCLIPSTATUS9 *pClipStatus) override {
    return device->GetClipStatus(pClipStatus);
  }
  HRESULT WINAPI GetTexture(DWORD Stage,
                            IDirect3DBaseTexture9 **ppTexture) override {
    return device->GetTexture(Stage, ppTexture);
  }
  HRESULT WINAPI SetTexture(DWORD Stage,
                            IDirect3DBaseTexture9 *pTexture) override {
    return device->SetTexture(Stage, pTexture);
  }
  HRESULT WINAPI GetTextureStageState(DWORD Stage,
                                      D3DTEXTURESTAGESTATETYPE Type,
                                      DWORD *pValue) override {
    return device->GetTextureStageState(Stage, Type, pValue);
  }
  HRESULT WINAPI SetTextureStageState(DWORD Stage,
                                      D3DTEXTURESTAGESTATETYPE Type,
                                      DWORD Value) override {
    return device->SetTextureStageState(Stage, Type, Value);
  }
  HRESULT WINAPI GetSamplerState(DWORD Sampler, D3DSAMPLERSTATETYPE Type,
                                 DWORD *pValue) override {
    return device->GetSamplerState(Sampler, Type, pValue);
  }
  HRESULT WINAPI SetSamplerState(DWORD Sampler, D3DSAMPLERSTATETYPE Type,
                                 DWORD Value) override {
    if(Sampler<16 && worldAnisotropy>1){
      if(Type==D3DSAMP_MAXANISOTROPY)Value=std::max(Value,worldAnisotropy);
      if(Type==D3DSAMP_MINFILTER && Value==D3DTEXF_LINEAR){
        if(SUCCEEDED(device->SetSamplerState(Sampler,D3DSAMP_MAXANISOTROPY,worldAnisotropy)))
          Value=D3DTEXF_ANISOTROPIC;
      }
    }
    return device->SetSamplerState(Sampler, Type, Value);
  }
  HRESULT WINAPI ValidateDevice(DWORD *pNumPasses) override {
    return device->ValidateDevice(pNumPasses);
  }
  HRESULT WINAPI SetPaletteEntries(UINT PaletteNumber,
                                   CONST PALETTEENTRY *pEntries) override {
    return device->SetPaletteEntries(PaletteNumber, pEntries);
  }
  HRESULT WINAPI GetPaletteEntries(UINT PaletteNumber,
                                   PALETTEENTRY *pEntries) override {
    return device->GetPaletteEntries(PaletteNumber, pEntries);
  }
  HRESULT WINAPI SetCurrentTexturePalette(UINT PaletteNumber) override {
    return device->SetCurrentTexturePalette(PaletteNumber);
  }
  HRESULT WINAPI GetCurrentTexturePalette(UINT *PaletteNumber) override {
    return device->GetCurrentTexturePalette(PaletteNumber);
  }
  HRESULT WINAPI SetScissorRect(CONST RECT *pRect) override {
    if(sceneOutput && onLargeTarget && pRect && pRect->right<=LONG(desktopW) && pRect->bottom<=LONG(desktopH)){
      auto scaled=sceneRect(*pRect);return device->SetScissorRect(&scaled);
    }
    return device->SetScissorRect(pRect);
  }
  HRESULT WINAPI GetScissorRect(RECT *pRect) override {
    return device->GetScissorRect(pRect);
  }
  HRESULT WINAPI SetSoftwareVertexProcessing(BOOL bSoftware) override {
    return device->SetSoftwareVertexProcessing(bSoftware);
  }
  BOOL WINAPI GetSoftwareVertexProcessing() override {
    return device->GetSoftwareVertexProcessing();
  }
  HRESULT WINAPI SetNPatchMode(float nSegments) override {
    return device->SetNPatchMode(nSegments);
  }
  float WINAPI GetNPatchMode() override { return device->GetNPatchMode(); }
  HRESULT WINAPI DrawPrimitive(D3DPRIMITIVETYPE PrimitiveType, UINT StartVertex,
                               UINT PrimitiveCount) override {
    return onPrimitive(device, PrimitiveType, StartVertex, PrimitiveCount);
  }
  HRESULT WINAPI DrawIndexedPrimitive(D3DPRIMITIVETYPE type,
                                      INT BaseVertexIndex, UINT MinVertexIndex,
                                      UINT NumVertices, UINT startIndex,
                                      UINT primCount) override {
    return onIndexed(device, type, BaseVertexIndex, MinVertexIndex, NumVertices,
                     startIndex, primCount);
  }
  HRESULT WINAPI DrawPrimitiveUP(D3DPRIMITIVETYPE PrimitiveType,
                                 UINT PrimitiveCount,
                                 CONST void *pVertexStreamZeroData,
                                 UINT VertexStreamZeroStride) override {
    return drawOverlay(device, [&] {
      return device->DrawPrimitiveUP(PrimitiveType, PrimitiveCount,
                                     pVertexStreamZeroData,
                                     VertexStreamZeroStride);
    });
  }
  HRESULT WINAPI DrawIndexedPrimitiveUP(
      D3DPRIMITIVETYPE PrimitiveType, UINT MinVertexIndex, UINT NumVertices,
      UINT PrimitiveCount, CONST void *pIndexData, D3DFORMAT IndexDataFormat,
      CONST void *pVertexStreamZeroData, UINT VertexStreamZeroStride) override {
    return drawOverlay(device, [&] {
      return device->DrawIndexedPrimitiveUP(
          PrimitiveType, MinVertexIndex, NumVertices, PrimitiveCount,
          pIndexData, IndexDataFormat, pVertexStreamZeroData,
          VertexStreamZeroStride);
    });
  }
  HRESULT WINAPI ProcessVertices(UINT SrcStartIndex, UINT DestIndex,
                                 UINT VertexCount,
                                 IDirect3DVertexBuffer9 *pDestBuffer,
                                 IDirect3DVertexDeclaration9 *pVertexDecl,
                                 DWORD Flags) override {
    return device->ProcessVertices(SrcStartIndex, DestIndex, VertexCount,
                                   pDestBuffer, pVertexDecl, Flags);
  }
  HRESULT WINAPI
  CreateVertexDeclaration(CONST D3DVERTEXELEMENT9 *pVertexElements,
                          IDirect3DVertexDeclaration9 **ppDecl) override {
    return device->CreateVertexDeclaration(pVertexElements, ppDecl);
  }
  HRESULT WINAPI
  SetVertexDeclaration(IDirect3DVertexDeclaration9 *pDecl) override {
    return device->SetVertexDeclaration(pDecl);
  }
  HRESULT WINAPI
  GetVertexDeclaration(IDirect3DVertexDeclaration9 **ppDecl) override {
    return device->GetVertexDeclaration(ppDecl);
  }
  HRESULT WINAPI SetFVF(DWORD FVF) override { return device->SetFVF(FVF); }
  HRESULT WINAPI GetFVF(DWORD *pFVF) override { return device->GetFVF(pFVF); }
  HRESULT WINAPI CreateVertexShader(
      CONST DWORD *pFunction, IDirect3DVertexShader9 **ppShader) override {
    return onMakeVS(device, pFunction, ppShader);
  }
  HRESULT WINAPI SetVertexShader(IDirect3DVertexShader9 *pShader) override {
    return onSetVS(device, pShader);
  }
  HRESULT WINAPI GetVertexShader(IDirect3DVertexShader9 **ppShader) override {
    return device->GetVertexShader(ppShader);
  }
  HRESULT WINAPI SetVertexShaderConstantF(UINT StartRegister,
                                          CONST float *pConstantData,
                                          UINT Vector4fCount) override {
    return device->SetVertexShaderConstantF(StartRegister, pConstantData,
                                            Vector4fCount);
  }
  HRESULT WINAPI GetVertexShaderConstantF(UINT StartRegister,
                                          float *pConstantData,
                                          UINT Vector4fCount) override {
    return device->GetVertexShaderConstantF(StartRegister, pConstantData,
                                            Vector4fCount);
  }
  HRESULT WINAPI SetVertexShaderConstantI(UINT StartRegister,
                                          CONST int *pConstantData,
                                          UINT Vector4iCount) override {
    return device->SetVertexShaderConstantI(StartRegister, pConstantData,
                                            Vector4iCount);
  }
  HRESULT WINAPI GetVertexShaderConstantI(UINT StartRegister,
                                          int *pConstantData,
                                          UINT Vector4iCount) override {
    return device->GetVertexShaderConstantI(StartRegister, pConstantData,
                                            Vector4iCount);
  }
  HRESULT WINAPI SetVertexShaderConstantB(UINT StartRegister,
                                          CONST BOOL *pConstantData,
                                          UINT BoolCount) override {
    return device->SetVertexShaderConstantB(StartRegister, pConstantData,
                                            BoolCount);
  }
  HRESULT WINAPI GetVertexShaderConstantB(UINT StartRegister,
                                          BOOL *pConstantData,
                                          UINT BoolCount) override {
    return device->GetVertexShaderConstantB(StartRegister, pConstantData,
                                            BoolCount);
  }
  HRESULT WINAPI SetStreamSource(UINT StreamNumber,
                                 IDirect3DVertexBuffer9 *pStreamData,
                                 UINT OffsetInBytes, UINT Stride) override {
    return device->SetStreamSource(StreamNumber, pStreamData, OffsetInBytes,
                                   Stride);
  }
  HRESULT WINAPI GetStreamSource(UINT StreamNumber,
                                 IDirect3DVertexBuffer9 **ppStreamData,
                                 UINT *pOffsetInBytes, UINT *pStride) override {
    return device->GetStreamSource(StreamNumber, ppStreamData, pOffsetInBytes,
                                   pStride);
  }
  HRESULT WINAPI SetStreamSourceFreq(UINT StreamNumber, UINT Setting) override {
    return device->SetStreamSourceFreq(StreamNumber, Setting);
  }
  HRESULT WINAPI GetStreamSourceFreq(UINT StreamNumber,
                                     UINT *pSetting) override {
    return device->GetStreamSourceFreq(StreamNumber, pSetting);
  }
  HRESULT WINAPI SetIndices(IDirect3DIndexBuffer9 *pIndexData) override {
    return device->SetIndices(pIndexData);
  }
  HRESULT WINAPI GetIndices(IDirect3DIndexBuffer9 **ppIndexData) override {
    return device->GetIndices(ppIndexData);
  }
  HRESULT WINAPI CreatePixelShader(CONST DWORD *pFunction,
                                   IDirect3DPixelShader9 **ppShader) override {
    auto hr=device->CreatePixelShader(pFunction,ppShader);
    if(SUCCEEDED(hr) && ppShader && *ppShader)materials[*ppShader]=materialView(pFunction);
    return hr;
  }
  HRESULT WINAPI SetPixelShader(IDirect3DPixelShader9 *pShader) override {
    auto hr=device->SetPixelShader(pShader);
    if(SUCCEEDED(hr)){
      auto it=materials.find(pShader);
      material=it==materials.end()?MaterialView{}:it->second;
    }
    return hr;
  }
  HRESULT WINAPI GetPixelShader(IDirect3DPixelShader9 **ppShader) override {
    return device->GetPixelShader(ppShader);
  }
  HRESULT WINAPI SetPixelShaderConstantF(UINT StartRegister,
                                         CONST float *pConstantData,
                                         UINT Vector4fCount) override {
    return device->SetPixelShaderConstantF(StartRegister, pConstantData,
                                           Vector4fCount);
  }
  HRESULT WINAPI GetPixelShaderConstantF(UINT StartRegister,
                                         float *pConstantData,
                                         UINT Vector4fCount) override {
    return device->GetPixelShaderConstantF(StartRegister, pConstantData,
                                           Vector4fCount);
  }
  HRESULT WINAPI SetPixelShaderConstantI(UINT StartRegister,
                                         CONST int *pConstantData,
                                         UINT Vector4iCount) override {
    return device->SetPixelShaderConstantI(StartRegister, pConstantData,
                                           Vector4iCount);
  }
  HRESULT WINAPI GetPixelShaderConstantI(UINT StartRegister, int *pConstantData,
                                         UINT Vector4iCount) override {
    return device->GetPixelShaderConstantI(StartRegister, pConstantData,
                                           Vector4iCount);
  }
  HRESULT WINAPI SetPixelShaderConstantB(UINT StartRegister,
                                         CONST BOOL *pConstantData,
                                         UINT BoolCount) override {
    return device->SetPixelShaderConstantB(StartRegister, pConstantData,
                                           BoolCount);
  }
  HRESULT WINAPI GetPixelShaderConstantB(UINT StartRegister,
                                         BOOL *pConstantData,
                                         UINT BoolCount) override {
    return device->GetPixelShaderConstantB(StartRegister, pConstantData,
                                           BoolCount);
  }
  HRESULT WINAPI
  DrawRectPatch(UINT Handle, CONST float *pNumSegs,
                CONST D3DRECTPATCH_INFO *pRectPatchInfo) override {
    return device->DrawRectPatch(Handle, pNumSegs, pRectPatchInfo);
  }
  HRESULT WINAPI DrawTriPatch(UINT Handle, CONST float *pNumSegs,
                              CONST D3DTRIPATCH_INFO *pTriPatchInfo) override {
    return device->DrawTriPatch(Handle, pNumSegs, pTriPatchInfo);
  }
  HRESULT WINAPI DeletePatch(UINT Handle) override {
    return device->DeletePatch(Handle);
  }
  HRESULT WINAPI CreateQuery(D3DQUERYTYPE Type,
                             IDirect3DQuery9 **ppQuery) override {
    auto hr = device->CreateQuery(Type, ppQuery);
    if (SUCCEEDED(hr) && Type == D3DQUERYTYPE_OCCLUSION && ppQuery && *ppQuery)
      *ppQuery = new EyeOcclusionQuery(*ppQuery);
    return hr;
  }
};
