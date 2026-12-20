#pragma once
#include "catalog.hpp"
// R, M, sqrt(R^3/GM) of target. Three vec4 records shared with hydro.comp.
struct Disruption {
 static constexpr double G=6.67430e-11;
 struct Clump{V x;float mass;V v;float u;float density,pressure,radius,heat;};
 static_assert(sizeof(Clump)==48);
 Site site;
 std::vector<Clump> cloud;
 double R=0,M=0,unit=0,age=0,ratio=0;
 int shipHits=0,steps=0;
 bool disrupted=false,stellar=false,gas=false;
 V axis,approach,initialMomentum;
 float peakPressure=0,peakDensity=0;
 double speed()const{return R/unit;}
 double massSum()const{double m=0;for(auto& c:cloud)m+=c.mass;return m;}
 V momentum()const{V sum;for(auto& c:cloud)sum+=c.v*c.mass;return sum;}
 void start(Site s,V towards){
  *this=Disruption();site=s;stellar=s.body<0;R=s.radius();
  gas=stellar||planets[s.type()].kind==2;
  M=stellar?1.98847e30*std::pow(R/6.957e8,1.25):
    4.18879020479*R*R*R*(gas?1350.:5050.);
  unit=std::sqrt(R*R*R/(G*M));
  axis=towards.normalized();
  approach=V::crossProduct(axis,std::abs(axis.y())<.85?V(0,1,0):V(1,0,0)).normalized();
  cloud.push_back({approach*3.9f+V::crossProduct(axis,approach)*.28f,.34f,-approach*4.65f,0,0,0,.695f,1});
 }
 void disperse(Clump projectile){
  ratio=.5*projectile.mass/(1+projectile.mass)*projectile.v.lengthSquared()/
    (.6*(1+projectile.mass*projectile.mass/projectile.radius));
  initialMomentum=projectile.v*projectile.mass;
  cloud.clear();disrupted=true;
  // Resolve both bodies before contact. No assigned ejecta velocities.
  auto sphere=[&](V x,V v,float mass,float radius){
   size_t first=cloud.size();
   for(int z=-6;z<6;z++)for(int y=-6;y<6;y++)for(int i=-6;i<6;i++){
    V d=V(i+.5f,y+.5f,z+.5f)/6;
    float s=d.lengthSquared()/(radius*radius);
    if(s>=1)continue;
    // Hydrostatic pressure profile of a uniform sphere.
    float u=.5f*mass/radius*(1-s)/(gas?(stellar?2.f/3:.4f):2.f);
    cloud.push_back({x+d,0,v,u,.239f,0,.103f,gas?.6f:.03f});
   }
   for(size_t i=first;i<cloud.size();i++)cloud[i].mass=mass/(cloud.size()-first);
  };
  sphere({}, {},1,1);sphere(projectile.x,projectile.v,projectile.mass,projectile.radius);
 }
 V gravity(V x)const{
  V a;
  for(auto& c:cloud){
   V d=c.x-x;float r=std::max(c.radius,d.length());
   a+=d*(c.mass/(r*r*r));
  }
  return a;
 }
 void tick(float h){
  age+=h;
  if(disrupted)return;
  auto& a=cloud.front();
  float d=a.x.length();
  a.v-=a.x*(h/(d*d*d));a.x+=a.v*h;
  if(a.x.length()<1.08f+a.radius)disperse(a);
 }
};
