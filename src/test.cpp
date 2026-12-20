#include "flight.hpp"
#include <iostream>
int main(){
 // Compare time-integrated physical nozzle impulses with both changes
 // of momentum. Use separate positive/negative requests on all six axes.
 using namespace propulsion;
 // Every plotted point has stable coordinates, a primary and reachable planets.
 for(int i=0;i<int(catalog().size());i++){
  Site star{i,-1};double orbit=0.;
  if(star.count()<3||star.count()>6)return 24;
  for(int j=0;j<star.count();j++){
   Site body{i,j};
   double r=body.orbit(100.).length();
   if(r<=orbit+body.radius()||!std::isfinite(r)||body.name().isEmpty())return 25;
   orbit=r+body.radius();
  }
 }
 Flight trip;
 trip.rocks.front().strength=.37f;
 for(Site to:{Site{31999,-1},Site{31999,1},Site{0,0}}){
  trip.choose(to);trip.cool=0;
  if(!trip.jump())return 26;
  for(int n=0;n<1500&&trip.phase!=Flight::Warp;n++)trip.tick();
  if(trip.phase!=Flight::Warp)return 27;
  auto finish=trip.finish;
  double prev=(trip.position()-finish).length();
  while(trip.phase==Flight::Warp){
   trip.tick();
   double now=(trip.position()-finish).length();
   if(now>prev+512||!std::isfinite(now))return 28;
   prev=now;
  }
  if(trip.site!=to||prev>512)return 29;
 }
 if(trip.rocks.front().strength!=.37f)return 30;
 Flight collision;collision.rocks={{{0,0,-15.58},8}};
 collision.v={0,0,-26};
 for(int i=0;i<12;i++)collision.tick();
 if(!collision.crash.broken||collision.rocks.size()!=4||collision.crash.integrity>=1||collision.v.length()>10)return 31;
 float kgAfter=0;V momentum=collision.hullMass*collision.v;
 for(int k=0;k<Structure::count;k++)if(collision.frame.parts[k].free)
  momentum+=Structure::weight[k]*collision.frame.parts[k].v;
 for(auto& stone:collision.rocks){kgAfter+=stone.mass();momentum+=stone.velocity*stone.mass();}
 if(std::abs(kgAfter-Rock{{},8}.mass())>4||(momentum-V(0,0,-26*mass)).length()>100)return 32;
 Flight impact;impact.rocks={{{-3.06f,0,9.7f},3}};impact.v={0,0,33};
 for(int i=0;i<8;i++)impact.tick();
 if(impact.plant.jets[0].capacity>=1||impact.plant.jets[8].capacity!=1||impact.omega.length()<.01)return 33;
 Flight fatal;fatal.rocks={{{0,0,-38},18}};fatal.v={0,0,-220};
 for(int i=0;i<24;i++)fatal.tick();
 if(!fatal.ruptured||fatal.phase!=Flight::Lost)return 34;
 std::cout<<"32000 systems, return route, fracture, momentum, asymmetric damage and fatal impact passed\n";
 // Debris mass and linear momentum must survive collisions and coalescence.
 for(int body:{0,-1}){
  Disruption e;e.start({0,body},{0,0,-1});
  auto projectile=e.cloud.front();
  auto expected=projectile.v*projectile.mass;
  e.disperse(projectile);
  for(int n=0;n<480;n++)e.tick(.0028f);
  V sum;
  for(auto& b:e.cloud)sum+=b.mass*b.v;
  if(e.cloud.size()<1000||!e.disrupted||std::abs(e.massSum()-1.34)>1.e-5||
     !std::isfinite(sum.length())||(sum-expected).length()>.0001f)return 36;
  projectile.v={};e.disperse(projectile);e.tick(.0028f);
  if(e.cloud.size()<1000||e.ratio>=1||!e.disrupted)return 37;
 }
 Flight strike;strike.trigger(false);
 auto& impactor=strike.events.front();
 V atShip=(strike.p-strike.center())/float(impactor.R);
 impactor.cloud.front().x=atShip+V(0,0,2);
 V accel;strike.gravityEvents(accel);
 if(accel.z()<=0||strike.ruptured)return 38;
 impactor.cloud.front().x=atShip;strike.gravityEvents(accel);
 if(!strike.ruptured||impactor.shipHits!=1||strike.frame.separated!=12)return 39;
 Flight leak;leak.rocks.clear();leak.frame.hole=.018f;
 for(int n=0;n<1200;n++)leak.tick();
 if(!leak.frame.cabinLost||leak.frame.pressure>=30||leak.jump()||leak.frame.air<=0)return 40;
 Flight nozzle;nozzle.rocks.clear();nozzle.frame.joints[14].damage=1;nozzle.tick();
 if(!nozzle.crash.gone[10]||nozzle.plant.jets[0].capacity!=0||nozzle.plant.jets[8].capacity!=1)return 41;
 if(nozzle.hullMass!=mass-Structure::weight[10])return 42;
 std::cout<<"Debris gravity, initial SPH momentum, pressure and disconnected engine passed\n";
 Structure trial;
 trial.volume.impact(1,Structure::weight[1],V(0,0,-3.1),V(0,0,1),2.e6f);
 for(int n=0;n<250;n++)trial.volume.step(Flight::dt,trial.joints,Structure::weight);
 float residual=0,coupling=0;
 for(auto& node:trial.volume.blocks[1].nodes)residual+=node.u.lengthSquared();
 for(auto& node:trial.volume.blocks[0].nodes)coupling+=node.u.lengthSquared();
 if(!(residual>1.e-6f&&coupling>0&&trial.volume.peak>0&&trial.volume.peak<5))return 43;
 for(auto& block:trial.volume.blocks){
  float kg=0;for(auto& node:block.nodes)kg+=node.lump;
  if(block.elements.size()!=162||std::abs(kg-block.weight)>.02)return 44;
 }
 std::cout<<"Tetrahedra: mass, plastic residual and load transfer passed "<<residual<<" "<<coupling<<std::endl;
 Structure burn;propulsion::Plant load;
 load.peak=load.jets[0].mean=1;
 burn.volume.engines(load,Structure::weight);
 burn.volume.step(Flight::dt,burn.joints,Structure::weight);
 V totalLoad;float motion=0;
 for(auto& node:burn.volume.blocks[8].nodes){totalLoad+=node.load;motion+=node.u.lengthSquared();}
 if(totalLoad.length()>.5f||motion<=0)return 45;
 for(int i=0;i<240;i++)burn.volume.step(Flight::dt,burn.joints,Structure::weight);
 if(burn.volume.peak>.001f)return 46;
 Flight wheel;wheel.reset(true);wheel.p={172,5,-506};wheel.v={0,0,-53};
 for(int i=0;i<15;i++)wheel.tick();
 if(!wheel.crash.missing[1]||wheel.crash.integrity>=1||wheel.v.z()<=0)return 35;
 Flight damaged;damaged.training=true;
 Impact fault;fault.lostMass=12;fault.lostInertia=V(50,60,70);fault.branch[0]=.6f;
 auto reply=[&](const Flight&){return fault;};
 damaged.tick({},reply);
 for(int i=0;i<15;i++)damaged.tick({{0,0,1},{}},reply);
 if(damaged.hullMass!=mass-12||damaged.hullInertia.y()!=inertia.y()-60||
    damaged.omega.y()>=-.0001||damaged.plant.jets[1].pressure>=damaged.plant.jets[9].pressure)return 21;
 fault.breaches=48;damaged.tick({},reply);
 if(!damaged.ruptured||damaged.phase!=Flight::Lost||damaged.plant.flow!=0)return 22;
 damaged.reset();
 if(damaged.ruptured||damaged.hullMass!=mass||damaged.plant.jets[1].capacity!=1)return 23;
 Flight recoil;recoil.training=true;
 recoil.q=Q::fromAxisAndAngle({0,1,0},90);
 V impulse(0,0,-mass),angular(inertia.x()*.1f,0,0);
 int calls=0;
 recoil.tick({},[&](const Flight&){calls++;return Impact{impulse,angular};});
 if(calls!=1||(recoil.v-V(-1,0,0)).length()>.001f||
    (recoil.omega-V(.1,0,0)).length()>1.e-5)return 19;
 recoil.tick();
 if(!recoil.contact.impulse.isNull()||!recoil.contact.angular.isNull())return 20;
 for(int axis=0;axis<3;axis++)for(float sign:{-1.f,1.f}){
  V unit;unit[axis]=sign;
  for(bool rotate:{false,true}){
   Plant plant;
   V forceImpulse,momentImpulse;
   for(int i=0;i<120;i++){
    plant.step(rotate?V():unit*3,rotate?inertia*unit:V(),Flight::dt);
    forceImpulse+=plant.force*Flight::dt;
    momentImpulse+=plant.moment*Flight::dt;
    if(rotate&&plant.force.length()>1)return 10;
    if(!rotate&&plant.moment.length()>1)return 11;
   }
   V linear,angular;
   double kg=0;
   for(auto& jet:plant.jets){
    auto impulse=-jet.axis*jet.impulse;
    linear+=impulse;angular+=V::crossProduct(jet.mount,impulse);
    kg+=jet.impulse/jet.exhaustSpeed;
   }
   if((forceImpulse-linear).length()>3||(momentImpulse-angular).length()>3||
      std::abs(plant.expelled-kg)>.001)return 12;
   if(V::dotProduct(unit,rotate?angular:linear)<=0)return 13;
  }
  Flight turn;
  for(int i=0;i<20;i++)turn.tick({{},unit});
  if(V::dotProduct(turn.omega,unit)<.15)return 14;
  for(int i=0;i<10;i++)turn.tick();
  if(V::dotProduct(turn.plant.moment,unit)>=0)return 15;
  for(int i=0;i<180;i++)turn.tick();
  if(turn.omega.length()>.001||turn.v.length()>.001)return 16;
 }
 Flight stop;
 stop.v={0,0,-40};
 for(int i=0;i<32;i++)stop.tick({{},{},true});
 for(auto& j:stop.plant.jets)
  if((j.type==Reverse)!=(j.pressure>.01))return 17;
 stop.braking=true;
 for(int i=0;i<1200;i++)stop.tick();
 if(stop.v.length()>.01||stop.braking)return 18;
 std::cout<<"Nozzle impulses, mass flow, 6 axes, counter-thrust and retro braking passed\n";
 Flight f;
 for(int i=0;i<120;i++)f.tick({{0,0,-1},{}});
 float hot=f.heat;
 if(hot<.5f||hot>1.f)return 6;
 for(int i=0;i<120;i++)f.tick();
 if(f.heat<=0||f.heat>=hot||f.drive.length()>.001)return 7;
 if(f.v.z()>-33)return 1;
 f.braking=true;for(int i=0;i<600;i++)f.tick();
 if(f.v.length()>.05)return 2;
 for(int a=0;a<12;a++)for(int b=0;b<12;b++)if(a!=b){
  f.here=a;f.target=b;f.cool=0;if(!f.jump())return 3;
  for(int n=0;n<2000&&f.jumping();n++)f.tick();
  if(f.here!=b||f.phase!=Flight::Free||f.jump())return 4;
 }
 std::cout<<"132 routes passed\n";
 for(bool near:{false,true}){
  f.reset(true,near);f.automatic=!near;
  for(int i=0;i<30000&&f.phase!=Flight::Locked&&f.phase!=Flight::Lost;i++)f.tick();
  std::cout<<"Dock "<<f.time<<" "<<f.gap().z()<<" "<<f.v.z()<<" "<<f.locks()<<std::endl;
  if(f.phase!=Flight::Locked)return 5;
 }
}
