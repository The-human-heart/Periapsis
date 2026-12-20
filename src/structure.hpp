#pragma once
#include "impacts.hpp"
#include "volume.hpp"
#include "hardware.hpp"
// Central frame, tanks, booms and engine pods. The structural model is
// independent of triangle tessellation; the same indices drive both render passes.
inline int zone(V a){
 if(std::abs(a.x())>2.21f){
  int side=a.x()>0;
  return side+(a.z()<.08?4:a.z()<2.42?6:a.z()<4.25?8:10);
 }
 return a.z()<-5.95?12:a.z()<-3?0:a.z()<.12?1:a.z()<3?2:3;
}
struct Structure {
 Volume volume;Hardware hardware;
 float remaining(int k)const{return weight[k]-hardware.shed[k];}
 static constexpr int count=13;
 static constexpr float weight[]={2900,5550,5850,2600,1050,1050,1450,1450,2200,2200,850,850,800};
 struct Joint {int a,b;float capacity,damage=0;};
 std::array<Joint,16> joints{{
  {12,0,4e6},{0,1,16e6},{1,2,47e6},{2,3,22e6},
  {1,4,10e6},{1,5,10e6},{4,6,6e6},{5,7,6e6},{2,6,13e6},{2,7,13e6},
  {6,8,11e6},{7,9,11e6},{3,8,12e6},{3,9,12e6},{8,10,5e6},{9,11,5e6}
 }};
 struct Body {V x,v,w,flex,rate;Q rot;bool free=false;};
 std::array<Body,count> parts{};
 float air=21.5f,temperature=293.15f,hole=0,pressure=101.325f,lost=0;
 int separated=0,contacts=0,broken=0;
 V vent{0,0,-1},removedI;
 bool cabinLost=false;
 unsigned mask=0;
 void damage(int hit,float energy,V point,V impulse,bool catastrophic=false){
  if(hit<0||energy<1)return;
  hardware.shock(point,impulse,energy);
  volume.impact(hit,weight[hit],point,impulse,energy);
  if(catastrophic)for(int k=0;k<count;k++)if(k!=hit)volume.impact(k,weight[k],modules[k].offset*.7f,modules[k].offset,energy*.012f);
  // Propagate strain energy through surviving load paths. Short, loaded
  // connections take the largest share. Accumulate fatigue across impacts.
  std::array<float,count> wave{};wave[hit]=.58f*energy;
  for(int pass=0;pass<4;pass++){
   std::array<float,count> next{};
   for(int a=0;a<count;a++)if(wave[a]>0&&!parts[a].free){
    float sum=0;
    for(auto& j:joints)if(j.damage<1&&(j.a==a||j.b==a))sum+=1;
    if(!sum)continue;
    for(auto& j:joints)if(j.damage<1&&(j.a==a||j.b==a)){
     int b=j.a==a?j.b:j.a;
     float share=wave[a]/sum;
     V axis=(modules[b].offset-modules[a].offset).normalized();
     float bend=1+.6f*V::crossProduct(axis,impulse.normalized()).length();
     j.damage+=share*bend/j.capacity;
     next[b]+=.34f*share;
    }
   }
   wave=next;
  }
  if(catastrophic)for(auto& j:joints)j.damage=1;
  if(hit==0||hit==1||hit==12||catastrophic){
   float load=energy*(hit==12?.34f:1.f);
   if(load>1.8e6f){
    hole=std::min(.28f,hole+(load-1.8e6f)/4.e8f);
    vent=(point-modules[0].offset).normalized();
    if(vent.isNull())vent={0,0,-1};
   }
  }
  parts[hit].rate+=impulse.normalized()*std::min(5.f,std::sqrt(energy/weight[hit])*.1f);
 }
 void separate(Collision& crash,V p,V& v,Q q,V& omega,float mass,V inertia){
  unsigned live=1u<<1;
  broken=0;for(auto& j:joints)broken+=j.damage>=1;
  if(!broken)return;
  for(int k=0;k<count;k++)for(auto& j:joints)if(j.damage<1){
   unsigned both=(1u<<j.a)|(1u<<j.b);if(live&both)live|=both;
  }
  V recoil,spin;float freed=0;
  for(int k=0;k<count;k++)if(!(live&(1u<<k))&&!parts[k].free){
   auto& b=parts[k];V r=modules[k].offset;
   b.free=true;crash.gone[k]=true;mask|=1u<<k;separated++;
   b.x=p+q.rotatedVector(r+b.flex);b.rot=q;
   V out=r.normalized();
   V release=out*std::min(13.f,.055f*std::sqrt(std::max(0.f,crash.energy)/remaining(k)));
   release+=b.rate*.15f;
   b.v=v+q.rotatedVector(V::crossProduct(omega,r)+release);
   b.w=q.rotatedVector(omega+V::crossProduct(r.normalized(),crash.impulse.normalized())*1.6f+V(.34,.21,-.25));
   freed+=remaining(k);recoil+=remaining(k)*(V::crossProduct(omega,r)+release);spin+=remaining(k)*V::crossProduct(r,release);
   lost+=remaining(k);
   removedI+=remaining(k)*(V(r.lengthSquared(),r.lengthSquared(),r.lengthSquared())-r*r);
   if(k==0||k==12)hole=std::max(hole,k==0?.45f:.018f);
  }
  v-=q.rotatedVector(recoil)/std::max(3200.f,mass-freed);omega-=spin/inertia;
 }
 void step(Collision& crash,std::vector<Rock>& rocks,V p,V& v,Q q,V& omega,float mass,V inertia,float dt){
  volume.step(dt,joints,weight);
  float prior=lost;
  separate(crash,p,v,q,omega,mass,inertia);
  mass=std::max(3200.f,mass-(lost-prior));
  hardware.step(*this,rocks,p,v,q,omega,mass,dt);
  if(hole>0&&air>0){
   // Choked outflow into vacuum. Adiabatic ideal-gas reservoir, gamma=1.4.
   float rate=.76f*hole*pressure*1000*std::sqrt(1.4f/(287.05f*temperature))*std::pow(2.f/2.4f,3.f);
   float dm=std::min(air,rate*dt);
   V jet=-vent*(dm*std::sqrt(1.4f*287.05f*temperature/1.2f));
   if(parts[0].free)parts[0].v+=parts[0].rot.rotatedVector(jet)/remaining(0);
   else {v+=q.rotatedVector(jet)/mass;omega+=V::crossProduct(modules[0].offset,jet)/inertia;}
   air-=dm;temperature=293.15f*std::pow(air/21.5f,.4f);pressure=101.325f*std::pow(air/21.5f,1.4f);
   cabinLost=pressure<30;
  }
  for(int s=0;s<3;s++){
   float h=dt/3;
   for(auto& j:joints)if(j.damage<1){
    Body& a=parts[j.a];Body& b=parts[j.b];
    if(a.free||b.free){
     // A detached assembly retains intact links until overloaded again.
     if(!a.free||!b.free)continue;
     V gap=b.x-a.x;float stretch=gap.length()-(modules[j.a].offset-modules[j.b].offset).length();
     V n=gap.normalized();float speed=V::dotProduct(b.v-a.v,n);
     float reduced=1/(1/remaining(j.a)+1/remaining(j.b));
     if(std::abs(stretch)>.42f){j.damage=1;continue;}
     V force=n*((stretch*3400+speed*60)*reduced*h);
     a.v+=force/remaining(j.a);b.v-=force/remaining(j.b);continue;
    }
    V force=((b.flex-a.flex)*5600+(b.rate-a.rate)*66)*(h*(1-j.damage));
    a.rate+=force;b.rate-=force;
    if((a.flex-b.flex).length()>.052f)j.damage+=h*4;
   }
   for(int i=0;i<count;i++){
    auto& a=parts[i];
    if(!a.free){a.rate-=(a.flex*690+a.rate*21)*h;a.flex+=a.rate*h;continue;}
    a.x+=a.v*h;
    if(a.w.length()>.0001)a.rot=(Q::fromAxisAndAngle(a.w.normalized(),a.w.length()*h*180/pi)*a.rot).normalized();
    auto collide=[&](V x,V& velocity,float r,float otherMass,int parent){
     V gap=a.x-x;float d=gap.length(),depth=modules[i].radius*.69f+r-d;
     if(depth<=0||d<1.e-6)return;
     V n=gap/d;
     V arm=q.conjugated().rotatedVector(x-p),local=q.conjugated().rotatedVector(n);
     V lever=parent>=0?V::crossProduct(arm,local):V();
     float rel=V::dotProduct(a.v-velocity,n)-V::dotProduct(lever,omega);
     a.x+=n*(depth*.62f);
     if(rel>=0)return;
     V J=n*(-1.16f*rel/(1/remaining(i)+1/otherMass+V::dotProduct(lever,lever/inertia)));
     a.v+=J/remaining(i);velocity-=J/otherMass;contacts++;
     if(parent>=0){
      omega-=q.conjugated().rotatedVector(V::crossProduct(x-p,J))/inertia;
      float dissipated=-.42f*rel*J.length();
      if(dissipated>1000){
       damage(parent,dissipated,arm+local*r,-local*J.length());
       crash.wear[parent]=std::min(1.f,crash.wear[parent]+dissipated/modules[parent].joules);
      }
     }
     a.w+=V::crossProduct(n,a.v-velocity)*.04f;
    };
    for(int k=0;k<count;k++)if(k!=i){
     auto& b=parts[k];
     if(b.free){if(k<i)collide(b.x,b.v,modules[k].radius*.69f,remaining(k),-1);}
     else collide(p+q.rotatedVector(modules[k].offset),v,modules[k].radius*.69f,mass,k);
    }
    for(auto& r:rocks)collide(r.pos,r.velocity,r.r,r.mass(),-1);
   }
  }
 }
};
