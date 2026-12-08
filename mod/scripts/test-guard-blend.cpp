#include <algorithm>
#include <cmath>
#include <cassert>
#include <cstdio>
#include <DirectXMath.h>
using namespace DirectX;
namespace rig {XMVECTOR vec(float x,float y,float z){return XMVectorSet(x,y,z,0);}}
#include "../src/guard_blend.inc"
struct Actor {
  XMFLOAT3 pos{},axis{1,0,0},landing{};
  float turn=.3f,strength=.5f,restPitch=0;
  bool damaged=true,lethal=false,interrupted=false;
  GuardPose from{};
};
float same(XMFLOAT4 a,XMFLOAT4 b){return fabsf(XMVectorGetX(XMQuaternionDot(XMLoadFloat4(&a),XMLoadFloat4(&b))));}
int main(){
 for(float speed:{.5f,.9f}){
  Actor a;a.strength=speed;
  auto recoil=sampleGuard(a,85.f);
  assert(recoil.shift.y<-.14f && fabsf(recoil.root.x)>.08f);
  Actor nextHit=a;nextHit.interrupted=true;nextHit.from=recoil;
  auto initial=sampleGuard(nextHit,0);
  assert(same(initial.root,recoil.root)>.99999f);
  assert(fabsf(initial.shift.y-recoil.shift.y)<.00001f);
  GuardPose prev{};float low=1;
  for(unsigned ms=0;ms<=reactionDuration(speed);ms++){
   auto cur=sampleGuard(a,float(ms));
   assert(same(cur.spine,prev.spine)>.999f);
   assert(fabsf(same(cur.spine,cur.spine)-1)<.00001f);
   low=std::min(low,same(cur.spine,GuardPose{}.spine));
   if(ms==250 || ms==reactionDuration(speed)-150){
    Actor next=a;next.from=cur;next.interrupted=true;next.lethal=true;next.axis={0,1,0};
    auto start=sampleGuard(next,0);
    assert(same(start.root,cur.root)>.99999f && same(start.spine,cur.spine)>.99999f && same(start.knee,cur.knee)>.99999f);
    auto end=sampleGuard(next,1600);
    assert(fabsf(end.shift.z-.14f)<.001f);
    assert(same(end.knee,GuardPose{}.knee)<.995f);
    auto rest=sampleGuard(next,6000);
    assert(same(rest.spine,end.spine)>.99999f && same(rest.knee,end.knee)>.99999f);
   }
   prev=cur;
  }
  assert(low<.995f && same(prev.spine,GuardPose{}.spine)>.99999f);
  printf("PASS recoil, recovery and death interruption over %u ms\n",reactionDuration(speed));
 }
}
