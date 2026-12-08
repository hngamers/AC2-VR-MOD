#pragma once
// AC1 climb_drive.js supportDrive.references, remapped to OpenXR Y-up.
// AC2 consumes a direction and a bounded native input rather than a root warp.
struct PullReference {
  float baseX=0,baseY=0,x=0,y=0;
  unsigned long long tick=0;
  void reset(float px,float py,unsigned long long now){
    baseX=x=px;baseY=y=py;tick=now;
  }
  void sample(float px,float py,unsigned long long now){
    if(!tick || now<tick || now-tick>150){reset(px,py,now);return;}
    float gain=1.f-std::exp(-float(now-tick)/45.f);
    x+=(px-x)*gain;y+=(py-y)*gain;tick=now;
  }
  float across() const{return baseX-x;}
  float up() const{return (baseY-y)*1.12f;}
};
// Blend by measured travel, so a supporting hand cannot halve a solo pull.
// Equal travel retains equal weight. Opposing pulls cancel at equal load.
inline float rightPullWeight(float lx,float ly,float rx,float ry){
  float left=lx*lx+ly*ly,right=rx*rx+ry*ry;
  return left+right>.0001f ? right/(left+right) : .5f;
}
struct SwingFeedback {
  bool armed=true;
  unsigned long long last=0;
  bool update(float speed,unsigned long long now){
    if(speed<.48f)armed=true;
    if(!armed || speed<1.3f || !std::isfinite(speed) || (last && now-last<115))return false;
    armed=false;last=now;return true;
  }
};
// AC1 handTravel rejects discontinuities before accumulating a pull.
struct GripTravel {
  float x=0,y=0,z=0;
  unsigned long long tick=0;
  bool continuous(float nx,float ny,float nz,unsigned long long now){
    float dx=nx-x,dy=ny-y,dz=nz-z;
    auto elapsed=now-tick;
    float limit=.072f+.0042f*float(elapsed);
    bool ok=tick && elapsed<=150 && dx*dx+dy*dy+dz*dz<=limit*limit;
    x=nx;y=ny;z=nz;tick=now;
    return ok;
  }
};
