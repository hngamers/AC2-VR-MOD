// One candidate per controller across all draw passes. A skinned mesh
// identifies a surface only. Never treat its buffer or palette as an actor.
struct Impact {
  int sample=0;
  float gap=0;
  XMFLOAT3 point{},drawOrigin{},paletteOrigin{};
  unsigned triangle=0,vertices=0,motionToken=0;
  unsigned long long observedFrame=0,observedMs=0;
  bool ambiguous=false,sharedJoint=false;
  XMFLOAT3 torso{},travel{};
  unsigned long long meshKey=0,actorKey=0;
  bool hasTorso=false;
  bool current(unsigned long long frame,unsigned long long now)const{
    // Present advances the frame once between sampling and consumption.
    return motionToken && !ambiguous && observedFrame && frame>observedFrame &&
      frame-observedFrame==1 && now>=observedMs && now-observedMs<350;
  }
  bool earlier(int k,float d) const {
    return !sample || k<sample || (k==sample && d<gap);
  }
  void offer(int k,float d,XMVECTOR p,unsigned tri){
    if(k<=0 || !std::isfinite(d) || d<0 || !earlier(k,d) ||
       XMVector3IsNaN(p) || XMVector3IsInfinite(p))return;
    sample=k;gap=d;triangle=tri;XMStoreFloat3(&point,p);
  }
  void merge(const Impact &local,const XMMATRIX &toWorld,unsigned count){
    bool tie=sample && local.sample==sample && local.gap==gap;
    if(!local.sample || (!tie && !earlier(local.sample,local.gap)))return;
    auto p=XMVector3TransformCoord(XMLoadFloat3(&local.point),toWorld);
    if(XMVector3IsNaN(p) || XMVector3IsInfinite(p))return;
    if(tie){
      if(local.ambiguous || actorKey!=local.actorKey || motionToken!=local.motionToken || observedFrame!=local.observedFrame){
        ambiguous=true;motionToken=0;actorKey=0;
      }
      if(local.observedMs<observedMs)observedMs=local.observedMs;
      return;
    }
    *this=local;vertices=count;XMStoreFloat3(&point,p);
  }
};
// Between two adjacent poses the moving segment spans a narrow quad.
// Test its boundaries and the mesh edges, keeping a point on the mesh.
static bool sweepCrossing(XMVECTOR p,XMVECTOR q,XMVECTOR r,XMVECTOR s,
                          XMVECTOR a,XMVECTOR b,XMVECTOR c,XMVECTOR& point){
  auto lo=XMVectorMin(XMVectorMin(p,q),XMVectorMin(r,s));
  auto hi=XMVectorMax(XMVectorMax(p,q),XMVectorMax(r,s));
  auto outside=XMVectorOrInt(XMVectorLess(hi,XMVectorMin(a,XMVectorMin(b,c))),
                            XMVectorGreater(lo,XMVectorMax(a,XMVectorMax(b,c))));
  if(!XMVector3EqualInt(outside,XMVectorZero()))return false;
  auto cross=[&](XMVECTOR x,XMVECTOR y,XMVECTOR u,XMVECTOR v,XMVECTOR w){
    auto d=y-x;
    float len=XMVectorGetX(XMVector3Length(d)),t;
    if(!(len>1e-6f) || !std::isfinite(len))return false;
    auto n=XMVector3Cross(v-u,w-u);
    if(!(dot3(n,n)>1e-14f))return false;
    auto dir=d/len;
    if(!TriangleTests::Intersects(x,dir,u,v,w,t) || !(t>=0 && t<=len))return false;
    point=x+dir*t;return true;
  };
  auto edge=[&](XMVECTOR x,XMVECTOR y){
    return cross(x,y,p,q,s) || cross(x,y,p,s,r);
  };
  return cross(p,r,a,b,c) || cross(q,s,a,b,c) ||
         edge(a,b) || edge(b,c) || edge(c,a);
}

// Closest point on a non-degenerate triangle, including edges and corners.
static XMVECTOR surfacePoint(XMVECTOR p,XMVECTOR a,XMVECTOR b,XMVECTOR c){
  auto ab=b-a,ac=c-a;
  float d1=dot3(ab,p-a),d2=dot3(ac,p-a);
  if(d1<=0 && d2<=0)return a;
  float d3=dot3(ab,p-b),d4=dot3(ac,p-b);
  if(d3>=0 && d4<=d3)return b;
  float vc=d1*d4-d3*d2;
  if(vc<=0 && d1>=0 && d3<=0)return a+ab*(d1/(d1-d3));
  float d5=dot3(ab,p-c),d6=dot3(ac,p-c);
  if(d6>=0 && d5<=d6)return c;
  float vb=d5*d2-d1*d6;
  if(vb<=0 && d2>=0 && d6<=0)return a+ac*(d2/(d2-d6));
  float va=d3*d6-d5*d4;
  if(va<=0 && d4>=d3 && d5>=d6)return b+(c-b)*((d4-d3)/((d4-d3)+(d5-d6)));
  return a+(ab*vb+ac*vc)/(va+vb+vc);
}
// AC1 animus_reentry/engine.js: swordDamage, damageRemaining and
// takeContactCounter. Values are requests in AC1 units, never health proof.
namespace ac1Contact {
inline int swordDamage(float speed){
  if(!std::isfinite(speed) || speed<=.25f)return 10;
  return 10+int(std::round(12.f*std::fmin(1.f,(speed-.25f)/2.75f)));
}
inline int damageRemaining(int before,int after,int requested){
  if(after<=0 || after>before || requested<=before-after)return 0;
  return requested-(before-after);
}
struct Counter {
  unsigned actor=0;
  unsigned long long until=0;
  bool take(unsigned target,unsigned long long now){
    if(!target || actor!=target || now>=until)return false;
    actor=0;until=0;return true;
  }
};
}
struct ContactGate {
  bool held=false;
  unsigned long long last=0;
  bool update(bool overlap,bool moving,unsigned long long now){
    if(!overlap){
      if(now-last>=120)held=false;
      return false;
    }
    last=now;
    if(held || !moving)return false;
    held=true;return true;
  }
};
