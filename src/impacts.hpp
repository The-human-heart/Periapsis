#pragma once
#include <vector>
struct Rock {
 V pos;float r=0;V velocity{};float strength=1,spin=.53f;int generation=0;
 float mass()const{return 4.18879f*r*r*r*2150;}
};
struct Section {V offset;float radius,joules;const char* name;};
inline const Section modules[]={
 {{0,0,-4.55},1.95,29e6,"Носовой отсек"},{{0,0,-1.45},2.12,57e6,"Корпус"},
 {{0,0,1.8},2.12,57e6,"Корпус"},{{0,0,4.2},1.8,41e6,"Корма"},
 {{-3.06,0,-1},1.28,19e6,"Левый блок"},{{3.06,0,-1},1.28,19e6,"Правый блок"},
 {{-3.06,0,1.2},1.28,19e6,"Левая магистраль"},{{3.06,0,1.2},1.28,19e6,"Правая магистраль"},
 {{-3.06,0,3.55},1.32,21e6,"Левый двигатель"},{{3.06,0,3.55},1.32,21e6,"Правый двигатель"},
 {{-3.06,0,5.55},1.08,13e6,"Левое сопло"},{{3.06,0,5.55},1.08,13e6,"Правое сопло"},
 {{0,0,-6.79},.78,8e6,"Стыковочный узел"}};
struct Collision {
 std::array<bool,13> gone{};
 std::array<float,std::size(modules)> wear{};
 int section=-1,broken=0;
 float integrity=1,energy=0,notice=0;
 int missing[2]{};
 std::array<float,48> stationWear{};
 // Cylindrical hub and rotating ring, split into 24 replaceable sectors each.
 void station(V& p,V& v,V& omega,Q q,float mass,V inertia,float time,float dt){
  notice=std::max(0.f,notice-dt);energy=0;impulse={};
  if((p-V(12,5,-540)).lengthSquared()>230*230)return;
  for(int k=0;k<int(std::size(modules));k++){
   if(gone[k])continue;
   auto m=modules[k];V local=p+q.rotatedVector(m.offset)-V(12,5,-540);
   float rho=std::hypot(local.x(),local.y());
   bool ring=rho>85;
   float gap=ring?std::abs(rho-160)-25:rho-36;
   float axial=ring?std::abs(local.z())-27:std::max(local.z()-50,-129-local.z());
   float penetration=m.radius-std::max(gap,axial);
   if(penetration<=0)continue;
   float angle=std::atan2(local.y(),local.x())-(ring?time*.51f*pi/180:0);
   int sector=int(std::floor((angle+pi)/(2*pi)*24))%24;
   if(sector<0)sector+=24;
   if(missing[ring]&(1<<sector))continue;
   V n=axial>gap?V(0,0,local.z()>(ring?0:-39.5)?1:-1):
      V(local.x(),local.y(),0).normalized()*(ring&&rho<160?-1:1);
   V bn=q.conjugated().rotatedVector(n),arm=m.offset-bn*m.radius;
   V rel=q.conjugated().rotatedVector(v-(ring?V(-local.y(),local.x(),0)*(.51f*pi/180):V()))+V::crossProduct(omega,arm);
   p+=n*(penetration+.002f);
   float speed=-V::dotProduct(rel,bn);
   if(speed<=0)continue;
   V lever=V::crossProduct(arm,bn);
   float j=1.09f*speed/(1/mass+V::dotProduct(lever,lever/inertia));
   v+=n*(j/mass);omega+=lever*j/inertia;
   float loss=.455f*j*speed;
   float& panel=stationWear[sector+24*ring];panel+=loss/(ring?8.e6f:25.e6f);
   if(panel>=1){missing[ring]|=1<<sector;broken++;}
   wear[k]=std::min(1.f,wear[k]+.6f*loss/m.joules);
   integrity=std::max(0.f,integrity-.6f*loss/105e6f);
   if(loss>energy){energy=loss;section=k;point=arm;impulse=bn*j;notice=3;}
  }
 }
 V point{},impulse{};
 float capacity(int side,bool aft)const{
  return std::max(0.f,1-std::max(wear[6+side],aft?std::max(wear[8+side],wear[10+side]):wear[4+side]));
 }
 void resolve(std::vector<Rock>& rocks,V old,V& p,V& v,V& omega,Q q,float mass,V inertia,float dt){
  notice=std::max(0.f,notice-dt);energy=0;impulse={};
  auto inv=q.conjugated();
  for(auto& a:rocks){
   V start=a.pos-old;
   a.pos+=a.velocity*dt;
   V path=a.pos-p-start;
   if(a.generation&&start.lengthSquared()<62500.f){
    float d=std::max(a.r+1.f,start.length());
    V kick=start*(6.67430e-11f*dt/(d*d*d));
    v+=kick*a.mass();a.velocity-=kick*mass;
   }
   if(start.length()>a.r+10+path.length())continue;
   float tMin=2;int index=-1;V n;
   for(int k=0;k<int(std::size(modules));k++){
    const auto& m=modules[k];if(gone[k])continue;
    V d=start-q.rotatedVector(m.offset);
    float radius=a.r+m.radius,c=d.lengthSquared()-radius*radius,t=0;
    if(c>0){
     float b=V::dotProduct(d,path),A=path.lengthSquared(),disc=b*b-A*c;
     if(b>=0||disc<0||A<1.e-14f)continue;
     t=c/(-b+std::sqrt(disc));
    }
    if(t>1||t>=tMin)continue;
    n=-(d+path*t).normalized();index=k;tMin=t;
   }
   if(index<0)continue;
   const auto& m=modules[index];
   V bn=inv.rotatedVector(n),arm=m.offset-bn*m.radius;
   V rel=inv.rotatedVector(v-a.velocity)+V::crossProduct(omega,arm);
   float incoming=-V::dotProduct(rel,bn);
   float overlap=m.radius+a.r+V::dotProduct(a.pos-p-q.rotatedVector(m.offset),n);
   float mr=a.mass();
   if(overlap>0){p+=n*((overlap+.002f)*mr/(mass+mr));a.pos-=n*((overlap+.002f)*mass/(mass+mr));}
   if(incoming<.01f)continue;
   auto inverse=[&](V axis){
    V l=V::crossProduct(arm,axis);
    return 1/mass+1/mr+V::dotProduct(l,l/inertia);
   };
   float restitution=.035f+.19f*std::exp(-incoming/6.f);
   float j=(1+restitution)*incoming/inverse(bn);
   V tangent=rel+incoming*bn,dir=tangent.normalized();
   float friction=std::min(.34f*j,tangent.length()/inverse(dir));
   V J=bn*j-dir*friction;
   V torque=V::crossProduct(arm,J);
   float dissipated=-V::dotProduct(J,rel)-.5f*(J.lengthSquared()*(1/mass+1/mr)+V::dotProduct(torque,torque/inertia));
   if(dissipated<0){J=bn*j;torque=V::crossProduct(arm,J);dissipated=.5f*j*incoming*(1-restitution);}
   v+=q.rotatedVector(J)/mass;a.velocity-=q.rotatedVector(J)/mr;omega+=torque/inertia;
   if(dissipated>energy){energy=dissipated;section=index;point=arm;impulse=J;notice=3;}
   wear[index]=std::min(1.f,wear[index]+.62f*dissipated/m.joules);
   integrity=std::max(0.f,integrity-.62f*dissipated/105e6f);
   a.strength-=.38f*dissipated/(45000.f*a.r*a.r);
  }
  // Only moving fragments interact with the local asteroid field.
  for(size_t i=0;i<rocks.size();i++)if(rocks[i].generation){
   Rock& a=rocks[i];
   for(size_t k=0;k<rocks.size();k++){
    Rock& b=rocks[k];if(i==k||(b.generation&&k<i))continue;
    V d=b.pos-a.pos;
    float len=d.length(),limit=a.r+b.r;
    if(len<.0001f||len>limit+250)continue;
    V n=d/len;float ma=a.mass(),mb=b.mass(),total=ma+mb;
    V g=n*(6.6743e-11f*dt/std::max(len*len,limit*limit));
    a.velocity+=g*mb;b.velocity-=g*ma;
    if(len>=limit)continue;
    float rel=V::dotProduct(b.velocity-a.velocity,n);
    if(rel<0){
     V kick=n*(1.16f*rel/total);a.velocity+=kick*mb;b.velocity-=kick*ma;
     float loss=.4872f*(ma/total)*mb*rel*rel;
     a.strength-=loss/(90000*a.r*a.r);b.strength-=loss/(90000*b.r*b.r);
    }
    V move=n*((limit-len)*.5f/total);a.pos-=move*mb;b.pos+=move*ma;
   }
  }
  size_t end=rocks.size();
  for(size_t k=0;k<end;k++){
   Rock a=rocks[k];if(a.strength>0)continue;
   ++broken;rocks[k].r=0;
   if(a.generation>=3||a.r<1||rocks.size()>490)continue;
   float r=a.r*.629960525f;
   for(V axis:{V(1,1,1),V(1,-1,-1),V(-1,1,-1),V(-1,-1,1)}){
    axis.normalize();
    rocks.push_back({a.pos+axis*(r*1.24f),r,a.velocity+axis*std::sqrt(2.f/a.r),1,axis.y()*2,a.generation+1});
   }
  }
  std::erase_if(rocks,[](const Rock& a){return a.r<=0;});
 }
};
