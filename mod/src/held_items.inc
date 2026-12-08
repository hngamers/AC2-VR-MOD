WheelItem heldItem=WheelItem::None;
int itemHand=-1;
bool shortSword=false;
static bool itemReady,wasItemTrigger;
static ULONGLONG drinkSince,medicineRelease;
static void clearItem(){
  itemHand=-1;heldItem=WheelItem::None;
  itemReady=false;wasItemTrigger=false;drinkSince=0;
}
void equipWheelItem(WheelItem item,int hand,bool both){
  if(item==WheelItem::None)return;
  clearItem();
  fistsSelected=item==WheelItem::Fists;
  pistolEquipped=item==WheelItem::Pistol;
  resetSwordProp();
  swordHand=-1;
  for(int i=0;i<2;i++){
    auto &w=wrists[i];
    w.extended=(item==WheelItem::Blades && (both || hand==i)) ||
               (item==WheelItem::Poison && i==0);
    w.fast=0;w.time=0;w.lastFlick=frame.predictedDisplayTime;
    w.triggerHeld=hands[i].trigger>.35f;
    swordGrip[i]=w.triggerHeld;
  }
  if(item==WheelItem::Sword || item==WheelItem::ShortSword){
    shortSword=item==WheelItem::ShortSword;
    swordHand=hand;
    swordGrip[hand]=hands[hand].trigger>.35f;
  }
  if(item==WheelItem::Knives || item==WheelItem::Money || item==WheelItem::Smoke || item==WheelItem::Medicine){
    heldItem=item;itemHand=hand;
  }
  if(simulationSession)note("wheel equipped item=%d hand=%d both=%d",int(item),hand,both);
}
static bool useHeldItem(){
  if(itemHand<0)return false;
  auto &hand=hands[itemHand];
  if((hand.grip.locationFlags&3)!=3){drinkSince=0;itemReady=false;return false;}
  const auto &p=hand.grip.pose.position;
  auto q=eyes[0].pose.orientation;
  XrVector3f mouth{};
  const auto &a=eyes[0].pose.position,&b=eyes[1].pose.position;
  mouth.x=(a.x+b.x)*.5f-.17f*(q.z*q.x+q.w*q.y);
  mouth.y=(a.y+b.y)*.5f-.105f-.17f*(q.z*q.y-q.w*q.x);
  mouth.z=(a.z+b.z)*.5f-.085f*(1-2*(q.x*q.x+q.y*q.y));
  float dx=p.x-mouth.x,dy=p.y-mouth.y,dz=p.z-mouth.z;
  float distance=sqrtf(dx*dx+dy*dy+dz*dz);
  bool down=hand.trigger>(wasItemTrigger?.35f:.72f);
  if(!down && distance>.24f && !handAtChest(itemHand))itemReady=true;
  bool use=itemReady && (heldItem==WheelItem::Money || heldItem==WheelItem::Smoke) && down && !wasItemTrigger && !handAtChest(itemHand);
  // Wheel release cannot throw. Require a fresh press away from the chest.
  if(heldItem==WheelItem::Knives){
    if(handAtChest(itemHand))itemReady=false;
    if(!itemReady){wasItemTrigger=false;return false;}
    use=!down && wasItemTrigger;
  }
  wasItemTrigger=down;
  if(itemReady && heldItem==WheelItem::Medicine && distance<.19f){
    auto now=GetTickCount64();
    if(!drinkSince)drinkSince=now;
    use=now-drinkSince>=140;
  }else drinkSince=0;
  if(use){
    if(simulationSession)note("held item use request=%d hand=%d",int(heldItem),itemHand);
    if(heldItem==WheelItem::Medicine){
      if(!sendScan(0x02,true))return false;
      medicineRelease=GetTickCount64()+145;
      use=false;
    }
    clearItem();
  }
  return use;
}
