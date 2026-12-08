// Development excerpt from codex.inc. Requires the surrounding AC2 VR runtime.
int codexSupportingHand(){return bookOpen?bookHolder:-1;}
bool codexOpen(){return bookOpen||bookNeutral;}
void codexToggle(){
 cal.active=false;bookOpen=!bookOpen;bookPlaced=false;bookHolder=bookTurning=-1;bookFraction=0;bookNeutral=true;
 if(bookOpen){spineLatch=bookRead(L"Codex",L"ClosedInRightHand",1)!=0;coverFold=spineLatch?1.f:0.f;coverGrab=coverOpening=false;bookPage=0;bookRow=0;bookAge=std::clamp(bookRead(L"Codex",L"PortraitStage",0),0,2);}
 note("codex open=%d",bookOpen);
}
static void bookAdjust(int d){
 if(bookPage==1){if(bookRow==2){beginCalibration();return;}if(bookRow==0)toggleCamera();else bookWrite(L"Camera",L"EyeHeightCm",std::clamp(bookRead(L"Camera",L"EyeHeightCm",151)+d,90,190));}
 if(bookPage==2){if(bookRow==0)bookWrite(L"Movement",L"TurnSpeed",std::clamp(bookRead(L"Movement",L"TurnSpeed",100)+d*10,30,150));else bookWrite(L"Movement",L"AutoRun",!bookRead(L"Movement",L"AutoRun",1));}
 if(bookPage==3){if(bookRow==0)bookWrite(L"Display",L"ScenePercent",std::clamp(bookRead(L"Display",L"ScenePercent",55)+d*5,35,100));else if(bookRow==1)bookWrite(L"Codex",L"DarkInk",!bookRead(L"Codex",L"DarkInk",0));else bookWrite(L"Codex",L"ClosedInRightHand",!bookRead(L"Codex",L"ClosedInRightHand",1));}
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
 if(fabsf(stick.y)>.65f){bookRow=std::clamp(bookRow+(stick.y>0?-1:1),0,(bookPage==3 || bookPage==1)?2:1);deflected=true;}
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
   if(!bookPlaced){bookHolder=1;bookOffset=XMMatrixTranslation(0,.082f,.017f)*XMMatrixRotationX(-.16f);note("codex closed spine grip right");}
   bookWorld=bookOffset*bookPalm(1);bookPlaced=true;
 }
 if(!bookPlaced){bookWorld=XMMatrixRotationX(-.15f)*XMMatrixTranslation(0,-.13f,-.44f)*poseMatrix(eyes[0].pose);bookPlaced=true;}
 if(bookHolder>=0){auto &s=hands[bookHolder];if((!spineLatch&&s.trigger<.35f)||(s.grip.locationFlags&3)!=3){bookHolder=bookTurning=-1;bookFraction=0;}else bookWorld=bookOffset*bookPalm(bookHolder);}
 for(int i=0;i<2;i++){
 auto &h=hands[i];bool valid=(h.grip.locationFlags&3)==3,down=valid&&h.trigger>(held[i]?.35f:.65f);
 auto m=bookPalm(i);XMFLOAT3 p;XMStoreFloat3(&p,XMVector3TransformCoord(m.r[3],XMMatrixInverse(nullptr,bookWorld)));
 bool inReach=fabsf(p.z)<.09f&&fabsf(p.y)<.20f&&fabsf(p.x)<.34f;
 if(coverFold>0){
   if(i==0&&valid&&!bookNeutral){
     if(coverOpening){coverFold=std::max(0.f,coverFold-.09f);if(coverFold==0){coverOpening=coverGrab=false;note("codex front cover opened");}}
     else if(!coverGrab&&inReach&&p.x>.035f){coverGrab=true;coverGrabX=p.x;}
     else if(coverGrab){float swipe=coverGrabX-p.x;coverFold=1.f-std::clamp(swipe/.22f,0.f,.80f);
       if(swipe>.085f){coverOpening=true;}else if(fabsf(p.z)>.15f||fabsf(p.y)>.23f){coverGrab=false;coverFold=1;}}
   }
   held[i]=down;continue;
 }
 if(down&&!held[i]&&inReach&&!bookNeutral){
 if(bookHolder<0){bookHolder=i;bookOffset=bookWorld*XMMatrixInverse(nullptr,m);bookOffset.r[3]=XMVectorSet(0,0,0,1);bookOffset=XMMatrixTranslation(i==1?-.253f:.253f,.144f,.002f)*bookOffset;bookWorld=bookOffset*m;note("codex held hand=%d",i);}
 else if(i!=bookHolder&&fabsf(p.x)>.195f){int d=p.x>0?1:-1;if(bookNeighbour(d)>=0){bookTurning=i;bookDirection=d;bookStart=p.x;}}
 }
 if(bookTurning==i){if(down)bookFraction=std::clamp((bookStart-p.x)*bookDirection/.31f,0.f,.99f);
 else{if(valid&&bookFraction>.19f){bookPage=bookNeighbour(bookDirection);bookRow=0;note("codex turned spread=%d",bookPage);}bookTurning=-1;bookFraction=0;}}
 held[i]=down;
 }
}
