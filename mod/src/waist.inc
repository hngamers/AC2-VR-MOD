// AC2 Ezio equipment sections. Check the native vertex data as well as draw size.
struct WaistSection {UINT n,t;uint64_t a,b;};
static constexpr WaistSection waistSections[]={
  {143,100,0x7fff0021ffe7025aULL,0x004fe5b900f4a699ULL}, // CU_Ezio_Knives_5_LOD0
  {413,280,0x201fffcaff640227ULL,0x008cbd11000f5157ULL}, // CU_Ezio_Knives_5_LOD0
  {272,200,0x7fffff33001fffd4ULL,0x005adb300044b9deULL}, // CU_Ezio_Knives_10_LOD0
  {843,560,0x06860026ff8f0045ULL,0x0027bec1002a2365ULL}, // CU_Ezio_Knives_10_LOD0
  {200,304,0x7fff0099fff4fff8ULL,0xff469f12ffc1eb7cULL}, // CU_Ezio_PouchOfEden_LOD0
  {524,460,0x7fff0054ff87000fULL,0xff8a440effca27b4ULL}, // CU_Ezio_PouchOfEden_LOD0
  {109,164,0x7fff00a00072fcd2ULL,0xff74ce1cff85e1ceULL}, // CU_Ezio_SmokeBombPouch_LOD0
  {85,126,0x7fff007f00a4fb28ULL,0xff639d06ff72f8a0ULL}, // CU_Ezio_FireCrackerPouch_LOD0
  {194,290,0x7fff007f00a4fb28ULL,0xff639d06ff72f8a0ULL}, // CU_Ezio_SmokeCrackerPouch_LOD0
};
static int waistSection(Dev *dev,UINT n,UINT t){
  for(int i=0;i<int(std::size(waistSections));i++){
    auto &part=waistSections[i];
    if(n!=part.n || t!=part.t)continue;
    auto *m=rig::mesh(dev,n);
    if(m && m->signature[0]==part.a && m->signature[1]==part.b)return i;
  }
  return -1;
}
struct BeltPose {
  bool ready=false;
  rig::Palette pose{};
  XMMATRIX fromWorld{};
};
static BeltPose belt[std::size(waistSections)];
static void resetBelt(){for(auto &section:belt)section.ready=false;}
static bool fitBelt(Dev* dev,int index,int reg,StereoPass &pass,XMMATRIX &view){
  if(reg<0 || reg+int(rig::bones*3)>256 ||
     FAILED(dev->GetVertexShaderConstantF(reg,&pass.saved.row[0].x,rig::bones*3)))return false;
  auto &part=belt[index];
  if(!part.ready){
    if(torsoFrame!=drawFrame)return false;
    part.pose=pass.saved;part.fromWorld=torsoFromWorld;
    part.ready=true;
    if(simulationSession)note("waist anchored section=%d vertices=%u",index,waistSections[index].n);
  }
  if(FAILED(dev->SetVertexShaderConstantF(reg,&part.pose.row[0].x,rig::bones*3)))return false;
  view=part.fromWorld*rig::shoulderFrame();
  pass.trackedSkin=true;return true;
}
