#include "white_robes.inc"
// All poses below use OpenXR reference-space metres. The book keeps its grip offset.
#pragma comment(lib,"gdi32.lib")
static bool bookOpen,bookPlaced,bookNeutral;
static int bookPage,bookAge,bookHolder=-1,bookTurning=-1,bookDirection,bookRow;
static const int bookOrder[]={0,4,5,6,7,1,2,3};
static int bookNeighbour(int d){for(int i=0;i<8;i++)if(bookOrder[i]==bookPage&&i+d>=0&&i+d<8)return bookOrder[i+d];return -1;}
static float bookStart,bookFraction,coverFold,coverGrabX;
static bool spineLatch,coverGrab,coverOpening;
static XMMATRIX bookWorld=XMMatrixIdentity(),bookOffset=XMMatrixIdentity();
static const wchar_t *bookIni=L".\\AC2 VR\\camera.ini";
static int bookRead(const wchar_t *section,const wchar_t *key,int fallback){return GetPrivateProfileIntW(section,key,fallback,bookIni);}
static void bookWrite(const wchar_t *section,const wchar_t *key,int v){wchar_t s[20];swprintf_s(s,L"%d",v);WritePrivateProfileStringW(section,key,s,bookIni);}
static XMMATRIX poseMatrix(const XrPosef &p){auto q=p.orientation;return XMMatrixRotationQuaternion(XMVectorSet(q.x,q.y,q.z,q.w))*XMMatrixTranslation(p.position.x,p.position.y,p.position.z);}
#include "codex_progress.inc"
#include "calibration.inc"
int codexSupportingHand(){return bookOpen?bookHolder:-1;}
bool confirmBladeContact(){return bookRead(L"Combat",L"BladeConfirm",0)!=0;}
bool codexOpen(){return bookOpen||bookNeutral;}
void codexToggle(){
 cal.active=false;bookOpen=!bookOpen;bookPlaced=false;bookHolder=bookTurning=-1;bookFraction=0;bookNeutral=true;
 if(bookOpen){spineLatch=bookRead(L"Codex",L"HoldClosedBook",0)!=0;coverFold=spineLatch?1.f:0.f;coverGrab=coverOpening=false;bookPage=0;bookRow=0;bookAge=std::clamp(bookRead(L"Codex",L"PortraitStage",0),0,2);}
 note("codex open=%d",bookOpen);
}
static void bookAdjust(int d){
 if(bookPage==1){if(bookRow==4){whiteRobes::selected=!whiteRobes::selected;bookWrite(L"Camera",L"WhiteRobes",whiteRobes::selected);return;}if(bookRow==3){bookWrite(L"Camera",L"WhiteHood",!bookRead(L"Camera",L"WhiteHood",0));return;}if(bookRow==2){beginCalibration();return;}if(bookRow==0)toggleCamera();else bookWrite(L"Camera",L"EyeHeightCm",std::clamp(bookRead(L"Camera",L"EyeHeightCm",poseLimits::defaultEyeCm)+d,90,190));}
 if(bookPage==2){if(bookRow==2){bookWrite(L"Combat",L"BladeConfirm",!confirmBladeContact());return;}if(bookRow==0)bookWrite(L"Movement",L"TurnSpeed",std::clamp(bookRead(L"Movement",L"TurnSpeed",100)+d*10,30,150));else bookWrite(L"Movement",L"AutoRun",!bookRead(L"Movement",L"AutoRun",1));}
 if(bookPage==3){if(bookRow==0)bookWrite(L"Display",L"ScenePercent",std::clamp(bookRead(L"Display",L"ScenePercent",55)+d*5,35,100));else if(bookRow==1)bookWrite(L"Codex",L"DarkInk",!bookRead(L"Codex",L"DarkInk",0));else bookWrite(L"Codex",L"HoldClosedBook",!bookRead(L"Codex",L"HoldClosedBook",0));}
}
void codexControls(XrVector2f stick,bool neutral){
 if(bookNeutral&&neutral)bookNeutral=false;
 static bool deflected=false;
 static ULONGLONG bothSince=0;
 if(cal.active){bothSince=0;return;}
 if(bookOpen && !bookNeutral && hands[0].squeeze>.8f && hands[1].squeeze>.8f){
   if(!bothSince)bothSince=GetTickCount64();
   if(GetTickCount64()-bothSince>900){beginCalibration();bothSince=0;return;}
 }else bothSince=0;
 if(!bookOpen||bookNeutral){deflected=false;return;}
 if(fabsf(stick.x)<.3f&&fabsf(stick.y)<.3f){deflected=false;return;}
 if(deflected||!bookPage||bookPage>3)return;
 if(fabsf(stick.y)>.65f){bookRow=std::clamp(bookRow+(stick.y>0?-1:1),0,bookPage==1?4:2);deflected=true;}
 else if(fabsf(stick.x)>.65f){bookAdjust(stick.x>0?1:-1);deflected=true;}
}
static XMMATRIX bookPalm(int side){
 auto m=poseMatrix(hands[side].grip.pose);
 if(firstPersonView()&&rig::arms[side].valid){
 auto palm=rig::arms[side].weapon.r[3];
 m.r[3]=XMVectorSetW(XMVector3TransformNormal(palm,XMMatrixRotationY(originYaw))+rig::point(origin),1);
 }
 return m;
}
void codexPose(){
 if(cal.active){sampleCalibration();return;}
 static bool held[2]{};
 if(!bookOpen){for(int i=0;i<2;i++)held[i]=hands[i].trigger>.55f;return;}
 int seq=bookStorySequence();if(seq)bookAge=seq<6?0:seq<12?1:2;
 if(spineLatch){
   if((hands[1].grip.locationFlags&3)!=3){bookPlaced=false;coverGrab=false;bookTurning=-1;bookFraction=0;return;}
   if(!bookPlaced){bookHolder=1;bookOffset=XMMatrixTranslation(.008f,.082f,.055f)*XMMatrixRotationX(-.16f);note("codex closed spine grip right");}
   bookWorld=bookOffset*bookPalm(1);bookPlaced=true;
 }
 if(!bookPlaced){
   auto left=poseMatrix(eyes[0].pose),right=poseMatrix(eyes[1].pose);
   auto center=XMMatrixRotationQuaternion(XMQuaternionSlerp(XMQuaternionRotationMatrix(left),XMQuaternionRotationMatrix(right),.5f));
   center.r[3]=(left.r[3]+right.r[3])*.5f;
   bookWorld=XMMatrixRotationX(-.17f)*XMMatrixTranslation(0,-.09f,-.52f)*center;
   bookPlaced=true;note("codex floating open centered");
 }
 if(bookHolder>=0){auto &s=hands[bookHolder];if((!spineLatch&&s.trigger<.35f)||(s.grip.locationFlags&3)!=3){bookHolder=bookTurning=-1;bookFraction=0;}else bookWorld=bookOffset*bookPalm(bookHolder);}
 for(int i=0;i<2;i++){
 auto &h=hands[i];bool valid=(h.grip.locationFlags&3)==3,down=valid&&h.trigger>(held[i]?.35f:.65f);
 auto m=spineLatch?bookPalm(i):poseMatrix(h.grip.pose);XMFLOAT3 p;XMStoreFloat3(&p,XMVector3TransformCoord(m.r[3],XMMatrixInverse(nullptr,bookWorld)));
 bool inReach=fabsf(p.z)<.13f&&fabsf(p.y)<.20f&&fabsf(p.x)<.34f;
 if(coverFold>0){
   if(i==0&&valid&&!bookNeutral){
     if(coverOpening){coverFold=std::max(0.f,coverFold-.09f);if(coverFold==0){coverOpening=coverGrab=false;note("codex front cover opened");}}
     else if(!coverGrab&&inReach&&p.x>.035f){coverGrab=true;coverGrabX=p.x;}
     else if(coverGrab){float swipe=coverGrabX-p.x;coverFold=1.f-std::clamp(swipe/.22f,0.f,.80f);
       if(swipe>.085f){coverOpening=true;}else if(fabsf(p.z)>.15f||fabsf(p.y)>.23f){coverGrab=false;coverFold=1;}}
   }
   held[i]=down;continue;
 }
 if(down&&!held[i]&&inReach&&!bookNeutral&&bookTurning<0&&i!=bookHolder&&fabsf(p.x)>.085f){
   int d=p.x>0?1:-1;
   if(bookNeighbour(d)>=0){bookTurning=i;bookDirection=d;bookStart=p.x;bookFraction=0;}
 }
 if(bookTurning==i&&(!valid||fabsf(p.z)>.22f||fabsf(p.y)>.28f)){bookTurning=-1;bookFraction=0;}
 if(bookTurning==i){if(down)bookFraction=std::clamp((bookStart-p.x)*bookDirection/.31f,0.f,.99f);
 else{if(valid&&bookFraction>.19f){bookPage=bookNeighbour(bookDirection);bookRow=0;note("codex turned spread=%d",bookPage);}bookTurning=-1;bookFraction=0;}}
 held[i]=down;
 }
}
static ComPtr<IDirect3DTexture9> bookTextures[12];
static ComPtr<IDirect3DSurface9> bookDepth;
static std::wstring lastBookValues;
static void freeBook(){whiteRobes::reset();calPanel.Reset();bookDepth.Reset();for(auto &t:bookTextures)t.Reset();lastBookValues.clear();}
static IDirect3DTexture9 *bookTexture(Dev*d,int index){
 wchar_t file[MAX_PATH];if(index==7)wcscpy_s(file,L".\\AC2 VR\\config\\codex\\back.bmp");else if(index==6)wcscpy_s(file,L".\\AC2 VR\\config\\codex\\cover.bmp");else swprintf_s(file,L".\\AC2 VR\\config\\codex\\page%d.bmp",index);
 std::wstring values;int page=index>=1&&index<=3?1:index==4?2:index==5?3:0;
 wchar_t a[64]{},b[64]{};const wchar_t *spawn=bookRead(L"Codex",L"HoldClosedBook",0)?L"Closed in hand":L"Open in front";
 if(page==1){wcscpy_s(a,firstPersonView()?L"First person":L"Third person");swprintf_s(b,L"%d cm",bookRead(L"Camera",L"EyeHeightCm",poseLimits::defaultEyeCm));}
 if(page==2){swprintf_s(a,L"%d%%",bookRead(L"Movement",L"TurnSpeed",100));wcscpy_s(b,bookRead(L"Movement",L"AutoRun",1)?L"On":L"Off");}
 if(page==3){swprintf_s(a,L"%d%%",bookRead(L"Display",L"ScenePercent",55));wcscpy_s(b,bookRead(L"Codex",L"DarkInk",0)?L"Black":L"Walnut");}
 bool hoodOn=bookRead(L"Camera",L"WhiteHood",0)!=0;
 bool confirm=page==2 && confirmBladeContact();
 if(page){values=std::to_wstring(whiteRobes::selected)+std::to_wstring(confirm)+std::to_wstring(hoodOn)+std::to_wstring(index)+a+b+spawn+std::to_wstring(bookRow)+std::to_wstring(bookRead(L"Codex",L"DarkInk",0));if(values!=lastBookValues){bookTextures[index].Reset();lastBookValues=values;}}
 if(bookTextures[index])return bookTextures[index].Get();
 HBITMAP bmp=(HBITMAP)LoadImageW(nullptr,file,IMAGE_BITMAP,0,0,LR_LOADFROMFILE|LR_CREATEDIBSECTION);if(!bmp)return nullptr;
 BITMAP bi{};GetObject(bmp,sizeof(bi),&bi);HDC dc=CreateCompatibleDC(nullptr);auto prev=SelectObject(dc,bmp);
 if(page){
 // The native page bitmap already contains the aged paper under the dynamic rows.
 HFONT font=CreateFontW(-27,0,0,0,FW_NORMAL,0,0,0,DEFAULT_CHARSET,0,0,ANTIALIASED_QUALITY,0,L"Georgia");auto old=SelectObject(dc,font);
 SetBkMode(dc,TRANSPARENT);SetTextColor(dc,bookRead(L"Codex",L"DarkInk",0)?RGB(14,12,11):RGB(58,38,28));
 const wchar_t *labels[3][2]={{L"View",L"Eye height"},{L"Turn speed",L"Auto-run"},{L"Scale on restart",L"Page ink"}};
 for(int j=0;j<(page==1?5:3);j++){int y=281+(page==1?48:82)*j;auto label=j==4?L"VR body":j==3?L"White hood":j==2?(page==1?L"T-pose":page==2?L"Blade confirm":L"On summon"):labels[page-1][j];TextOutW(dc,636,y,label,(int)wcslen(label));auto val=j==4?(whiteRobes::selected?L"White robes":L"Native"):j==3?(hoodOn?L"On":L"Off"):j==2?(page==1?L"Calibrate >":page==2?(confirm?L"Trigger":L"Touch"):spawn):(j?b:a);TextOutW(dc,890,y,val,(int)wcslen(val));}
 HBRUSH ruby=CreateSolidBrush(RGB(128,45,34));RECT mark{609,276+bookRow*(page==1?48:82),616,308+bookRow*(page==1?48:82)};FillRect(dc,&mark,ruby);DeleteObject(ruby);
 SelectObject(dc,old);DeleteObject(font);
 }
 SelectObject(dc,prev);BITMAPINFO info{};info.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);info.bmiHeader.biWidth=bi.bmWidth;info.bmiHeader.biHeight=-bi.bmHeight;info.bmiHeader.biPlanes=1;info.bmiHeader.biBitCount=32;
 std::vector<DWORD> pixels(bi.bmWidth*bi.bmHeight);bool ok=GetDIBits(dc,bmp,0,bi.bmHeight,pixels.data(),&info,DIB_RGB_COLORS)!=0;
 DeleteDC(dc);DeleteObject(bmp);
 if(!ok||FAILED(d->CreateTexture(bi.bmWidth,bi.bmHeight,1,extendedDevice?D3DUSAGE_DYNAMIC:0,D3DFMT_X8R8G8B8,extendedDevice?D3DPOOL_DEFAULT:D3DPOOL_MANAGED,&bookTextures[index],nullptr)))return nullptr;
 D3DLOCKED_RECT lock{};if(FAILED(bookTextures[index]->LockRect(0,&lock,nullptr,0))){bookTextures[index].Reset();return nullptr;}
 for(int y=0;y<bi.bmHeight;y++)memcpy((BYTE*)lock.pBits+y*lock.Pitch,&pixels[y*bi.bmWidth],bi.bmWidth*4);
 bookTextures[index]->UnlockRect(0);return bookTextures[index].Get();
}
#include "smoke.inc"
#include "throwing_dagger.inc"
static void drawBook(Dev*d,bool inScene){
 if(calibrating()){if(!inScene)drawCalibration(d);return;}
 static bool initialized=false;
 if(!initialized){whiteRobes::selected=bookRead(L"Camera",L"WhiteRobes",0)!=0;initialized=true;}
 if(inScene)whiteRobes::prepare(d);
 bool avatar=inScene && whiteRobes::active();
 bool knife=!bookOpen && firstPerson && heldItem==WheelItem::Knives && itemHand>=0 &&
            rig::arms[itemHand].valid && !chestWheelOpen();
 if(!avatar && inScene!=(bookOpen || knife))return;
 bool smoke=!bookOpen && firstPerson && heldItem==WheelItem::Smoke && itemHand>=0 &&
            rig::arms[itemHand].valid && !chestWheelOpen();
 if((!avatar && !knife && !smoke && (!bookOpen||!bookPlaced)) || !render || !stereoDraws)return;
 ComPtr<IDirect3DSurface9> target;d->GetRenderTarget(0,&target);if(target.Get()!=(inScene?litTarget.Get():sceneOutput))return;
 ComPtr<IDirect3DStateBlock9> state;if(FAILED(d->CreateStateBlock(D3DSBT_ALL,&state)))return;
 ComPtr<IDirect3DSurface9> oldDepth;d->GetDepthStencilSurface(&oldDepth);
 if(!inScene && !bookDepth){D3DSURFACE_DESC rt{};target->GetDesc(&rt);d->CreateDepthStencilSurface(rt.Width,rt.Height,D3DFMT_D16,rt.MultiSampleType,rt.MultiSampleQuality,TRUE,&bookDepth,nullptr);}
 bool depth=inScene?bool(oldDepth):bookDepth&&SUCCEEDED(d->SetDepthStencilSurface(bookDepth.Get()));
 if(inScene && !depth)return;
 if(!inScene && depth){D3DVIEWPORT9 full{0,0,frameW,frameH,0,1};d->SetViewport(&full);d->Clear(0,nullptr,D3DCLEAR_ZBUFFER,0,1,0);}
 auto page=(!bookOpen||knife||smoke)?nullptr:bookTexture(d,bookPage>=4?bookPage+4:bookPage==1?1+bookAge:bookPage==2?4:bookPage==3?5:0);auto cover=(!bookOpen||knife||smoke)?nullptr:bookTexture(d,6);auto back=(!bookOpen||knife||smoke)?nullptr:bookTexture(d,7);
 d->SetVertexShader(nullptr);d->SetPixelShader(nullptr);d->SetFVF(D3DFVF_XYZ|D3DFVF_DIFFUSE|D3DFVF_TEX1);
 d->SetRenderState(D3DRS_LIGHTING,FALSE);d->SetRenderState(D3DRS_ZENABLE,depth);d->SetRenderState(D3DRS_ZWRITEENABLE,depth);d->SetRenderState(D3DRS_ZFUNC,D3DCMP_LESSEQUAL);
 d->SetRenderState(D3DRS_FOGENABLE,FALSE);d->SetRenderState(D3DRS_STENCILENABLE,FALSE);d->SetRenderState(D3DRS_ALPHABLENDENABLE,FALSE);d->SetRenderState(D3DRS_ALPHATESTENABLE,FALSE);
 d->SetRenderState(D3DRS_SCISSORTESTENABLE,FALSE);d->SetRenderState(D3DRS_CULLMODE,D3DCULL_NONE);d->SetRenderState(D3DRS_COLORWRITEENABLE,15);
 d->SetTextureStageState(0,D3DTSS_COLORARG1,D3DTA_TEXTURE);d->SetTextureStageState(0,D3DTSS_COLORARG2,D3DTA_DIFFUSE);d->SetTextureStageState(0,D3DTSS_TEXCOORDINDEX,0);d->SetTextureStageState(0,D3DTSS_TEXTURETRANSFORMFLAGS,D3DTTFF_DISABLE);d->SetTextureStageState(1,D3DTSS_COLOROP,D3DTOP_DISABLE);d->SetSamplerState(0,D3DSAMP_MINFILTER,D3DTEXF_LINEAR);d->SetSamplerState(0,D3DSAMP_MAGFILTER,D3DTEXF_LINEAR);
 struct V{float x,y,z;DWORD color;float u,v;};struct Face{V v[4];int tex;float z;};
 auto transform=[&](D3DTRANSFORMSTATETYPE s,FXMMATRIX m){XMFLOAT4X4 f;XMStoreFloat4x4(&f,m);d->SetTransform(s,(D3DMATRIX*)&f);};
 for(int eye=0;eye<2;eye++){
 auto &e=eyes[eye];auto view=XMMatrixInverse(nullptr,poseMatrix(e.pose));auto worldView=bookWorld*view;
 D3DVIEWPORT9 vp{eye*frameW/2,0,frameW/2,frameH,0,1};d->SetViewport(&vp);
 transform(D3DTS_WORLD,bookWorld);transform(D3DTS_VIEW,view);
 if(inScene){
   auto f=eyeFov[eye];float l=f.x,r=f.y,b=f.z,u=f.w;
   transform(D3DTS_PROJECTION,XMMATRIX(2/(r-l),0,0,0,0,2/(u-b),0,0,(r+l)/(r-l),(u+b)/(u-b),-sceneC,-1,0,0,sceneZ,0));
 }else {float n=.02f;transform(D3DTS_PROJECTION,XMMatrixPerspectiveOffCenterRH(n*tanf(e.fov.angleLeft),n*tanf(e.fov.angleRight),n*tanf(e.fov.angleDown),n*tanf(e.fov.angleUp),n,20));}
 if(avatar){
   transform(D3DTS_WORLD,XMMatrixRotationY(originYaw)*XMMatrixTranslation(origin.x,origin.y,origin.z));
   whiteRobes::draw(d);transform(D3DTS_WORLD,bookWorld);
   if(!knife && !smoke && (!bookOpen||!bookPlaced))continue;
 }
 if(knife){
   auto grip=rig::arms[itemHand].weapon;
   // Seat the handle a little deeper without moving the tracked wrist.
   grip.r[3]+=XMVector3TransformNormal(rig::vec(itemHand?-.009f:.009f,0,.012f),rig::bodyTurn);
   auto world=grip*XMMatrixRotationY(originYaw)*XMMatrixTranslation(origin.x,origin.y,origin.z);
   transform(D3DTS_WORLD,world);drawThrowingDagger(d);continue;
 }
 if(smoke){
   auto world=XMMatrixTranslation(0,-.018f,.041f)*rig::arms[itemHand].weapon*
       XMMatrixRotationY(originYaw)*XMMatrixTranslation(origin.x,origin.y,origin.z);
   transform(D3DTS_WORLD,world);
   drawSmoke(d);
   continue;
 }
 bool foldingLeft=false;std::vector<Face> faces;auto face=[&](XMFLOAT3 a,XMFLOAT3 b,XMFLOAT3 c,XMFLOAT3 g,int tex,DWORD color,float u0=0,float u1=1){Face f{};XMFLOAT3 points[]={a,b,c,g};for(int k=0;k<4;k++){auto p=points[k];if(foldingLeft&&coverFold>0){float angle=coverFold*XM_PI;float x=p.x;p.x=x*cosf(angle)+p.z*sinf(angle);p.z=-x*sinf(angle)+p.z*cosf(angle)+.037f*coverFold;}f.v[k]={p.x,p.y,p.z,color,k%2?u1:u0,k>=2?1.f:0.f};f.z+=XMVectorGetZ(XMVector3TransformCoord(XMLoadFloat3(&p),worldView));}f.tex=tex;faces.push_back(f);};
 auto panel=[&](float x0,float x1,float y,float z0,float z1,int tex,DWORD color,float u0,float u1){face({x0,y,z0},{x1,y,z1},{x0,-y,z0},{x1,-y,z1},tex,color,u0,u1);};
 for(int side:{-1,1}){foldingLeft=side<0;float edge=side*.30f,outer=side*.307f;
 panel(0,outer,.187f,-.024f,-.006f,side<0?2:3,0xffffffff,0,1);
 panel(0,outer,.187f,-.018f,0,0,0xff66412b,0,1);
 for(int j=0;j<6;j++){float z=j*.0028f;DWORD color=j%2?0xffddc39c:0xffb79b78;
 face({edge,.18f,z},{edge,.18f,z+.0028f},{edge,-.18f,z},{edge,-.18f,z+.0028f},0,color);
 for(float y:{-.18f,.18f})face({0,y,z-.018f},{edge,y,z},{0,y,z-.0152f},{edge,y,z+.0028f},0,color);}
 panel(0,edge,.18f,0,.017f,1,0xffffffff,.5f,side<0?0.f:1.f);
 }
 // Rounded leather spine and four raised binding bands, visible from the outside.
 auto spine=[&](float cy,float h,float radius){
 for(int k=0;k<10;k++){float a=k*XM_2PI/10,b=(k+1)*XM_2PI/10;
 float x=radius*cosf(a),z=-.017f+radius*sinf(a),xx=radius*cosf(b),zz=-.017f+radius*sinf(b);
 face({x,cy+h,z},{xx,cy+h,zz},{x,cy-h,z},{xx,cy-h,zz},0,k%2?0xff61402c:0xff734d32);}
 };
 {spine(0,.187f,.012f);for(float y:{-.136f,-.074f,.074f,.136f})spine(y,.004f,.014f);}
 if(bookTurning>=0&&bookFraction>.01f){float ang=bookFraction*XM_PI;
 panel(0,.30f*bookDirection*cosf(ang),.18f,.002f,.018f+.30f*sinf(ang),1,0xfff8eacf,.5f,bookDirection>0?1.f:0.f);}
 std::stable_sort(faces.begin(),faces.end(),[](const Face&a,const Face&b){return a.z<b.z;});
 for(auto &f:faces){auto t=f.tex==1?page:f.tex==2?cover:f.tex==3?back:nullptr;d->SetTexture(0,t);d->SetTextureStageState(0,D3DTSS_COLOROP,t?D3DTOP_MODULATE:D3DTOP_SELECTARG2);d->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP,2,f.v,sizeof(V));}
 }
 if(!inScene && depth)d->SetDepthStencilSurface(oldDepth.Get());
 state->Apply();
}

