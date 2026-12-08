#include "smoke_points.inc"
static void drawSmoke(Dev *d){
  struct Vertex {float x,y,z;DWORD tint;float u,v;};
  Vertex triangles[3*(std::size(shellFaces)+std::size(fuseFaces))];
  unsigned count=0;
  auto append=[&](const auto &points,const auto &faces,bool fuse){
    for(const auto &face:faces)for(auto index:face){
      const auto &v=points[index];
      float light=std::clamp(.72f+(.5f*v[2]-.22f*v[0]+.18f*v[1])/1228.f,.28f,1.22f);
      DWORD rgb=fuse?0xdfb874:abs(v[2])<12?0xb08346:0x574e40;
      auto tint=[&](int shift){return DWORD(std::min(255.f,((rgb>>shift)&255)*light))<<shift;};
      triangles[count++]={v[0]/32767.f,v[1]/32767.f,v[2]/32767.f,
                          0xff000000|tint(16)|tint(8)|tint(0),0,0};
    }
  };
  append(shellPoints,shellFaces,false);append(fusePoints,fuseFaces,true);
  d->SetTexture(0,nullptr);
  d->SetTextureStageState(0,D3DTSS_COLOROP,D3DTOP_SELECTARG2);
  d->DrawPrimitiveUP(D3DPT_TRIANGLELIST,count/3,triangles,sizeof(Vertex));
}
