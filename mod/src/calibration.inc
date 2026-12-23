// Room fixed at entry in LOCAL. STAGE supplies the floor, never LOCAL zero.
struct Calibration {
  bool active=false,complete=false;
  XMMATRIX room,panel;
  ULONGLONG since=0,last=0,finished=0;
  int samples=0,cm=0,status=0;
  float sum=0,minY=0,maxY=0,progress=0;
  XMVECTOR start[2]{};
};
static Calibration cal;
static ComPtr<IDirect3DTexture9> calPanel;
static int calPanelKey=-1;
bool calibrating(){return cal.active;}
static void beginCalibration(){
  cal={};cal.active=true;calPanelKey=-1;
  auto q=eyes[0].pose.orientation;
  float yaw=atan2f(2*(q.w*q.y+q.x*q.z),1-2*(q.x*q.x+q.y*q.y));
  auto head=(rig::point(eyes[0].pose.position)+rig::point(eyes[1].pose.position))*.5f;
  cal.room=XMMatrixRotationY(yaw)*XMMatrixTranslationFromVector(head);
  // Freeze the panel on the entry gaze. Keep the stage floor level.
  cal.panel=XMMatrixRotationQuaternion(XMVectorSet(q.x,q.y,q.z,q.w))*XMMatrixTranslationFromVector(head);
  note("Animus T-pose started");
}
static void sampleCalibration(){
  auto now=GetTickCount64();
  if(cal.status==4)return;
  if(cal.complete){
    if(now-cal.finished>4500)codexToggle();
    return;
  }
  auto head=(rig::point(eyes[0].pose.position)+rig::point(eyes[1].pose.position))*.5f;
  bool valid=true,aligned=true,still=cal.since && now-cal.last<140;
  auto inv=XMMatrixInverse(nullptr,cal.room);
  XMVECTOR points[2];
  for(int i=0;i<2;i++){
    valid&=(hands[i].grip.locationFlags&3)==3;
    points[i]=rig::point(hands[i].grip.pose.position);
    auto v=XMVector3TransformNormal(points[i]-head,inv);
    aligned&=XMVectorGetX(v)*(i?1:-1)>.44f && fabsf(XMVectorGetY(v)+.18f)<.15f && fabsf(XMVectorGetZ(v))<.25f;
    still&=rig::length(points[i]-cal.start[i])<.065f;
  }
  float y=floorEyeHeight;
  bool floor=y>=.90f && y<=1.90f;
  int status=!floor?1:!valid?2:!aligned?0:3;
  if(status!=3 || !still || y<cal.maxY-.025f || y>cal.minY+.025f){
    cal.since=0;cal.sum=0;cal.samples=0;cal.progress=0;
  }
  if(status!=cal.status){cal.status=status;note("T-pose status=%d floor=%.3f",status,y);}
  cal.last=now;
  if(status!=3)return;
  if(!cal.since){cal.since=now;cal.minY=cal.maxY=y;for(int i=0;i<2;i++)cal.start[i]=points[i];}
  cal.minY=std::min(y,cal.minY);cal.maxY=std::max(y,cal.maxY);
  cal.sum+=y;++cal.samples;cal.progress=std::min(1.f,(now-cal.since)/2000.f);
  if(cal.progress<1 || cal.samples<20)return;
  cal.cm=int(lroundf(100*cal.sum/cal.samples));
  if(!simulationSession){
    bookWrite(L"Camera",L"EyeHeightCm",cal.cm);
    if(bookRead(L"Camera",L"EyeHeightCm",-1)!=cal.cm){cal.status=4;cal.since=0;return;}
  }
  cal.complete=true;cal.finished=now;recenterOnNextPose();resetBodyPose();
  note("T-pose eye height %d cm samples=%d sim=%d",cal.cm,cal.samples,simulationSession);
}
static void calibrationTexture(Dev*d){
  int key=cal.complete?1000+cal.cm:cal.status*100+int(cal.progress*20);
  if(calPanel && calPanelKey==key)return;
  const int w=1280,h=720;
  if(!calPanel && FAILED(d->CreateTexture(w,h,1,extendedDevice?D3DUSAGE_DYNAMIC:0,D3DFMT_X8R8G8B8,extendedDevice?D3DPOOL_DEFAULT:D3DPOOL_MANAGED,&calPanel,nullptr)))return;
  BITMAPINFO info{};info.bmiHeader={sizeof(BITMAPINFOHEADER),w,-h,1,32,BI_RGB};
  void *bits=nullptr;HDC dc=CreateCompatibleDC(nullptr);auto bmp=CreateDIBSection(dc,&info,DIB_RGB_COLORS,&bits,nullptr,0);
  if(!bmp || !bits){if(bmp)DeleteObject(bmp);DeleteDC(dc);return;}
  auto orig=SelectObject(dc,bmp);SetBkMode(dc,TRANSPARENT);
  COLORREF ink=RGB(48,44,41),red=RGB(148,30,26),soft=RGB(112,104,92);
  auto box=[&](int x,int y,int r,int b,COLORREF c){RECT rc{x,y,r,b};auto br=CreateSolidBrush(c);FillRect(dc,&rc,br);DeleteObject(br);};
  auto line=[&](int x,int y,int a,int b,int size,COLORREF c){auto pen=CreatePen(PS_SOLID,size,c);auto old=SelectObject(dc,pen);MoveToEx(dc,x,y,nullptr);LineTo(dc,a,b);SelectObject(dc,old);DeleteObject(pen);};
  auto text=[&](int x,int y,int size,const wchar_t* str,COLORREF c,bool serif=false){
    auto font=CreateFontW(-size,0,0,0,FW_NORMAL,0,0,0,DEFAULT_CHARSET,0,0,ANTIALIASED_QUALITY,0,serif?L"Georgia":L"Segoe UI");
    auto old=SelectObject(dc,font);SetTextColor(dc,c);TextOutW(dc,x,y,str,(int)wcslen(str));SelectObject(dc,old);DeleteObject(font);
  };
  box(0,0,w,h,RGB(246,244,237));
  for(int x=0;x<w;x+=40)line(x,0,x,h,1,RGB(235,232,224));
  for(int y=0;y<h;y+=40)line(0,y,w,y,1,RGB(235,232,224));
  auto centre=[&](int x,int y,int size,const wchar_t* str,COLORREF c,bool serif=false){
    SetTextAlign(dc,TA_CENTER|TA_TOP);text(x,y,size,str,c,serif);
  };
  for(int side:{-1,1}){
    int x=640+side*570;
    line(x,40,640+side*255,40,2,red);
    line(x,674,640+side*255,674,2,red);
    line(x,40,x,93,2,red);line(x,622,x,674,2,red);
  }
  centre(640,23,25,L"A N I M U S    /    2 . 0",red);
  centre(640,53,45,cal.complete?L"Synchronized":L"Synchronize with Ezio",ink,true);
  auto oldBrush=SelectObject(dc,GetStockObject(HOLLOW_BRUSH));
  auto pen=CreatePen(PS_SOLID,2,RGB(200,191,172));auto oldPen=SelectObject(dc,pen);
  Ellipse(dc,405,122,875,592);Rectangle(dc,465,182,815,532);
  SelectObject(dc,oldPen);DeleteObject(pen);SelectObject(dc,oldBrush);
  line(640,110,640,602,1,RGB(199,187,169));line(340,217,940,217,1,red);
  HMODULE dll=nullptr;
  GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
    reinterpret_cast<LPCWSTR>(&calPanelKey),&dll);
  auto res=FindResourceW(dll,MAKEINTRESOURCEW(101),MAKEINTRESOURCEW(10));
  auto src=res && SizeofResource(dll,res)==480*480*4?(BYTE*)LockResource(LoadResource(dll,res)):nullptr;
  GdiFlush();
  if(src){
    for(int y=0;y<480;y++)for(int x=0;x<480;x++){
      auto p=src+4*(480*y+x);auto dst=(BYTE*)bits+4*((y+117)*w+x+400);
      for(int c=0;c<3;c++)dst[c]=BYTE(p[c]+(dst[c]*(255-p[3])+127)/255);
    }
  }else centre(640,326,28,L"Avatar unavailable",red);
  centre(205,268,24,L"01   /   STANCE",red);
  centre(205,318,31,L"Stand tall.",ink,true);
  centre(205,360,27,L"Face forward.",ink);
  centre(205,398,24,L"Clear space on both sides.",soft);
  centre(1075,268,24,L"02   /   T-POSE",red);
  centre(1075,318,31,L"Arms out wide.",ink,true);
  centre(1075,360,27,L"Hands at shoulder height.",ink);
  centre(1075,398,24,L"Hold for two seconds.",soft);
  const wchar_t *status[]={L"Match Ezio's pose",L"Set the floor level in SteamVR",L"Both controllers must be tracked",L"Hold still",L"Could not save your height"};
  wchar_t detail[96]{};swprintf_s(detail,L"Eye height   %d cm%s",cal.cm,simulationSession?L"   /   Preview only":L"   /   Saved");
  centre(640,601,30,cal.complete?detail:status[cal.status],ink);
  box(410,649,870,655,RGB(213,206,193));box(410,649,410+int(cal.progress*460),655,red);
  centre(640,666,23,cal.complete?L"Lower your arms to relax":L"Click the right stick to cancel",soft);
  GdiFlush();D3DLOCKED_RECT lock{};
  if(SUCCEEDED(calPanel->LockRect(0,&lock,nullptr,0))){
    for(int i=0;i<h;i++)memcpy((BYTE*)lock.pBits+i*lock.Pitch,(BYTE*)bits+i*w*4,w*4);
    calPanel->UnlockRect(0);calPanelKey=key;
  }
  SelectObject(dc,orig);DeleteObject(bmp);DeleteDC(dc);
}
static void drawCalibration(Dev*d){
  if(!cal.active || !render || !stereoDraws)return;
  ComPtr<IDirect3DSurface9> target;d->GetRenderTarget(0,&target);if(target.Get()!=sceneOutput)return;
  ComPtr<IDirect3DStateBlock9> state;if(FAILED(d->CreateStateBlock(D3DSBT_ALL,&state)))return;
  calibrationTexture(d);if(!calPanel)return;
  D3DVIEWPORT9 full{0,0,frameW,frameH,0,1};d->SetViewport(&full);
  d->Clear(0,nullptr,D3DCLEAR_TARGET,0xffdfdcd6,1,0);
  d->SetVertexShader(nullptr);d->SetPixelShader(nullptr);d->SetFVF(D3DFVF_XYZ|D3DFVF_DIFFUSE|D3DFVF_TEX1);
  for(auto rs:{D3DRS_ZENABLE,D3DRS_ZWRITEENABLE,D3DRS_LIGHTING,D3DRS_FOGENABLE,D3DRS_STENCILENABLE,D3DRS_ALPHABLENDENABLE,D3DRS_ALPHATESTENABLE,D3DRS_SCISSORTESTENABLE,D3DRS_CLIPPLANEENABLE})d->SetRenderState(rs,FALSE);
  d->SetRenderState(D3DRS_CULLMODE,D3DCULL_NONE);d->SetRenderState(D3DRS_COLORWRITEENABLE,15);
  d->SetTextureStageState(0,D3DTSS_COLORARG1,D3DTA_TEXTURE);d->SetTextureStageState(0,D3DTSS_COLORARG2,D3DTA_DIFFUSE);
  d->SetTextureStageState(0,D3DTSS_TEXCOORDINDEX,0);d->SetTextureStageState(0,D3DTSS_TEXTURETRANSFORMFLAGS,D3DTTFF_DISABLE);
  d->SetTextureStageState(1,D3DTSS_COLOROP,D3DTOP_DISABLE);
  d->SetSamplerState(0,D3DSAMP_MINFILTER,D3DTEXF_LINEAR);d->SetSamplerState(0,D3DSAMP_MAGFILTER,D3DTEXF_LINEAR);
  struct V{float x,y,z;DWORD color;float u,v;};
  std::vector<V> lines;
  auto line=[&](float x,float y,float z,float a,float b,float c,DWORD col){lines.push_back({x,y,z,col});lines.push_back({a,b,c,col});};
  float floor=-std::clamp(floorEyeHeight,1.1f,1.9f);
  for(int i=-20;i<=20;i++){
    float v=i*.36f;DWORD col=i%4?0xffefeeea:0xffffffff;
    line(v,floor,-7.2f,v,floor,7.2f,col);line(-7.2f,floor,v,7.2f,floor,v,col);
    for(float edge:{-7.2f,7.2f}){
      line(v,floor,edge,v,7.2f,edge,col);line(edge,floor,v,edge,7.2f,v,col);
      if(v>floor){line(-7.2f,v,edge,7.2f,v,edge,col);line(edge,v,-7.2f,edge,v,7.2f,col);}
    }
  }
  auto set=[&](D3DTRANSFORMSTATETYPE t,FXMMATRIX m){XMFLOAT4X4 v;XMStoreFloat4x4(&v,m);d->SetTransform(t,(D3DMATRIX*)&v);};
  for(int i=0;i<2;i++){
    D3DVIEWPORT9 vp{UINT(i)*frameW/2,0,frameW/2,frameH,0,1};d->SetViewport(&vp);
    auto f=eyeFov[i];set(D3DTS_WORLD,cal.room);set(D3DTS_VIEW,XMMatrixInverse(nullptr,poseMatrix(eyes[i].pose)));
    set(D3DTS_PROJECTION,XMMatrixPerspectiveOffCenterRH(.03f*f.x,.03f*f.y,.03f*f.z,.03f*f.w,.03f,30));
    d->SetTexture(0,nullptr);d->SetTextureStageState(0,D3DTSS_COLOROP,D3DTOP_SELECTARG2);
    d->DrawPrimitiveUP(D3DPT_LINELIST,UINT(lines.size()/2),lines.data(),sizeof(V));
    set(D3DTS_WORLD,cal.panel);
    V panel[]={{-1.13f,.635625f,-1.63f,~0u,0,0},{1.13f,.635625f,-1.63f,~0u,1,0},{-1.13f,-.635625f,-1.63f,~0u,0,1},{1.13f,-.635625f,-1.63f,~0u,1,1}};
    d->SetTexture(0,calPanel.Get());d->SetTextureStageState(0,D3DTSS_COLOROP,D3DTOP_SELECTARG1);
    d->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP,2,panel,sizeof(V));
  }
  state->Apply();
}
