#pragma once
#include <QMatrix4x4>
// Mesh primitives recovered from the original scene traversal, in export order.
struct Hardware {
 struct Spec {V center;float radius,mass;int owner;bool bolt;QMatrix4x4 mount;int bracket=-1,fasteners=0;};
 static inline std::vector<Spec> specs;
 static inline std::vector<int> hullIds;
 struct State {V x,v,w;Q rot;float fatigue=0,age=0;int stripped=0;bool loose=false;};
 std::vector<State> items;
 std::vector<int> debris;
 std::array<float,13> shed{};
 int bolts=0,contacts=0;
 void shock(V point,V J,float energy){
  if(specs.empty()||energy<100)return;
  items.resize(specs.size());
  for(size_t i=0;i<items.size();i++){
   auto& b=items[i];if(b.loose)continue;
   auto& s=specs[i];V d=s.center-point;
   float load=std::sqrt(energy/1.e6f)/(1+.32f*d.lengthSquared());
   V n=(J.normalized()+.45f*d.normalized()).normalized();
   b.v+=n*std::min(16.f,load*(s.bolt?1.35f:.85f));
  }
 }
 template<class Frame>
 void step(Frame& frame,std::vector<Rock>& rocks,V p,V& v,Q q,V omega,float mass,float dt){
  if(items.empty())return;
  V recoil;float released=0;
  for(size_t i=0;i<items.size();i++){
   auto& b=items[i];if(b.loose)continue;
   auto& s=specs[i];int k=s.owner;auto& base=frame.parts[k];
   auto& block=frame.volume.blocks[k];
   V flex=block.dx?block.at(s.center):V();
   float support=s.fasteners?1.f-.86f*b.stripped/s.fasteners:1.f;
   float stiffness=(s.bolt?15500:8600)*support;
   // Damped mounting with accumulating shear failure.
   b.v-=(b.x*stiffness+b.v*42)*dt;b.x+=b.v*dt;
   float limit=(s.bolt?.008f:.018f)+.04f*s.radius;
   float stress=(b.x.length()+.24f*flex.length())/(limit*std::sqrt(support));
   if(stress>.65f)b.fatigue+=dt*14*(stress-.65f)*(stress-.65f);
   if(b.fatigue<1)continue;
   b.loose=true;debris.push_back(int(i));bolts+=s.bolt;
   Q orient=base.free?base.rot:q;
   V arm=s.center+flex+b.x-(base.free?modules[k].offset:V());
   V r=orient.rotatedVector(arm);
   b.x=(base.free?base.x:p)+r;b.rot=orient;
   V normal=(s.center-modules[k].offset).normalized();
   V release=orient.rotatedVector(b.v+normal*1.6f);
   V spin=base.free?base.w:q.rotatedVector(omega);
   b.w=spin+V::crossProduct(r.normalized(),release)/std::max(.08f,s.radius);
   b.v=(base.free?base.v:v)+V::crossProduct(spin,r)+release;
   if(s.bracket>=0)items[s.bracket].stripped++;
   shed[k]+=s.mass;
   if(base.free)base.v-=(b.v-base.v)*(s.mass/frame.remaining(k));
   else{
    released+=s.mass;frame.lost+=s.mass;recoil+=(b.v-v)*s.mass;
    frame.removedI+=s.mass*(V(1,1,1)*arm.lengthSquared()-arm*arm);
   }
  }
  mass=std::max(3200.f,mass-released);v-=recoil/mass;
  for(size_t j=0;j<debris.size();j++){
   int i=debris[j];auto& a=items[i];auto& s=specs[i];
   a.age+=dt;a.x+=a.v*dt;
   if(a.w.length()>.0001f)a.rot=(Q::fromAxisAndAngle(a.w.normalized(),a.w.length()*dt*180/pi)*a.rot).normalized();
   auto hit=[&](V x,V& u,float radius,float kg){
    V d=a.x-x;float reach=s.radius+radius;
    if(d.lengthSquared()>=reach*reach)return;
    V n=d.normalized();float speed=V::dotProduct(a.v-u,n);
    if(speed>=0)return;
    V impulse=n*(-1.22f*speed/(1/s.mass+1/kg));
    a.v+=impulse/s.mass;u-=impulse/kg;contacts++;
    a.w+=V::crossProduct(n,a.v-u)*.12f;
   };
   for(auto& rock:rocks)hit(rock.pos,rock.velocity,rock.r,rock.mass());
   if(a.age>.065f)for(int k=0;k<13;k++){
    auto& m=frame.parts[k];
    if(m.free)hit(m.x,m.v,modules[k].radius*.69f,frame.remaining(k));
    else hit(p+q.rotatedVector(modules[k].offset),v,modules[k].radius*.69f,mass);
   }
   for(size_t l=0;l<j;l++){
    int t=debris[l];auto& b=items[t];
    hit(b.x,b.v,specs[t].radius,specs[t].mass);
   }
  }
 }
};
