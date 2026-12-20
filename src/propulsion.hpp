#pragma once
#include <QVector3D>
#include <array>
#include <cmath>
#include <algorithm>
namespace propulsion {
using V=QVector3D;
// Periapsis performance envelope. Values are game design estimates, in SI.
// The two lateral stations straddle the centre of mass at the local origin.
constexpr float mass=28800,fore=-1.12f,aft=3.17f,lever=3.06f;
constexpr V inertia(mass*11,mass*14,mass*7);
enum Family{Main,Reverse,Side,Vertical};
struct Jet{
 V mount,axis; // axis points down the exhaust, opposite to the force
 float size,maxForce,exhaustSpeed;
 Family type;
 float valve=0,pressure=0,previous=0,mean=0,heat=0;
 float marker=0,hold=0; // Short peak hold for the instrument only.
 double impulse=0;
 float capacity=1;
 V exit()const{return mount+axis*(size*2.06f);}
 void step(float dt){
  previous=pressure;
  float tau=type==Main?(valve>pressure?.084f:.061f):
            type==Reverse?(valve>pressure?.047f:.034f):(valve>pressure?.018f:.013f);
  float response=-std::expm1(-dt/tau);
  mean=valve+(previous-valve)*(tau*response/dt);
  pressure+=(valve-previous)*response;
  if(pressure<1e-7f&&valve==0)pressure=0;
  if(pressure>=marker){marker=pressure;hold=.28f;}
  else if(hold>0)hold-=dt;
  else marker=std::max(pressure,marker-3*dt);
  heat+=(mean-heat)*(-std::expm1(-dt/(mean>heat?.85f:3.6f)));
  impulse+=double(mean)*maxForce*dt;
 }
};
struct Plant{
 std::array<Jet,16> jets{};
 V force,moment;
 float flow=0,peak=0;
 double expelled=0;
 Plant(){
  int i=0;
  for(float s:{-1.f,1.f}){
   jets[i++]={{s*lever,0,4.03f},{0,0,1},1.17f,mass*17,3400,Main};
   jets[i++]={{s*lever,0,-1.88f},{0,0,-1},.49f,mass*8,3050,Reverse};
   for(float z:{fore,aft}){
    jets[i++]={{s*4.12f,0,z},{s,0,0},.238f,mass*10.5f,2650,Side};
    for(float h:{-1.f,1.f})jets[i++]={{s*lever,h*1.12f,z},{0,h,0},.215f,mass*5.25f,2650,Vertical};
   }
  }
 }
 // Analytic inverse of the thruster layout. Split the transverse load
 // between stations to cancel unwanted pitch/yaw. Roll is a couple across pods.
 void step(V accel,V requestedMoment,float dt){
  V m=requestedMoment/mass;
  float scale=1;
  for(auto& j:jets){
   float z=j.mount.z(),other=z==fore?aft:fore;
   float load=0;
   switch(j.type){
    case Main:case Reverse:load=-j.axis.z()*accel.z()*.5f;break;
    case Side:load=-j.axis.x()*(m.y()-other*accel.x())/(z-other);break;
    case Vertical:{
     float total=(-m.x()-other*accel.y())/(z-other);
     load=-j.axis.y()*(total*.5f+m.z()/(4*j.mount.x()));
     break;
    }
   }
   j.valve=std::max(0.f,load*mass/j.maxForce);
   if(j.type>=Side)scale=std::max(scale,j.valve);
  }
  force=moment={};flow=peak=0;
  for(auto& j:jets){
   j.valve=j.type>=Side?j.valve/scale:std::min(j.valve,1.f);
   j.valve*=j.capacity;
   j.step(dt);
   V thrust=-j.axis*(j.maxForce*j.mean);
   force+=thrust;moment+=V::crossProduct(j.mount,thrust);
   flow+=j.mean*j.maxForce/j.exhaustSpeed;
   peak=std::max(peak,j.pressure);
  }
  expelled+=flow*dt;
 }
 void cutoff(){
  for(auto& j:jets)j.previous=j.valve=j.pressure=j.mean=0;
  force=moment={};peak=flow=0;
 }
};
}
