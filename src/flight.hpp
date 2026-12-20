#pragma once
#include <QQuaternion>
#include <QVector3D>
#include <algorithm>
#include <cmath>
#include <array>
#include <random>
#include <functional>
#include "propulsion.hpp"
using V=QVector3D;
using Q=QQuaternion;
using std::clamp;
constexpr float pi=3.14159265f;
struct Planet{const char* name;const char* type;unsigned tint;int kind,r;};
constexpr const char* galaxies[]={"Лира","Эридан","Ореол"};
constexpr const char* systems[]={"Альциона","Астер","Кайрос","Вега","Мира","Нокс"};
constexpr Planet planets[]={
{"Тефия IV","Океанический мир",0x69b7ff,0,6371},{"Иона","Газовый гигант",0xf3b480,2,49300},
{"Керн","Вулканический мир",0xf87145,1,5480},{"Элан","Ледяной гигант",0x72dfed,2,24890},
{"Осирис","Песчаный мир",0xe8a362,1,7860},{"Левана","Газовый гигант",0xbf9cf8,2,57300},
{"Нерея","Океанический мир",0x48ffd1,0,7040},{"Фарос","Каменный мир",0xff977e,1,4530},
{"Веспер","Газовый гигант",0x94bfff,2,35000},{"Альба","Полярный мир",0xe1eafe,1,4790},
{"Амарис","Океанический мир",0xaa9bff,0,8920},{"Сарос","Газовый гигант",0xe48665,2,62500}};
#include "catalog.hpp"
#include "structure.hpp"
#include "disruption.hpp"
struct Input{V thrust,turn;bool brake=false;};
struct Impact {
 V impulse,angular;
 float lostMass=0;
 V lostInertia{};
 unsigned breaches=0;
 std::array<float,4> branch{};
};
struct Flight{
 Impact contact;
 bool ruptured=false;
 float hullMass=propulsion::mass;
 V hullInertia=propulsion::inertia;
 enum Phase{Free,Align,Charge,Warp,Capture,Locked,Lost};
 Phase phase=Free;
 V p,v,omega,drive;
 propulsion::Plant plant;
 Q q,goal;
 bool steering=false,braking=false,training=false,automatic=false;
 float heat=0;
 double time=0,elapsed=0,cool=0;
 int here=0,target=1;
 static constexpr double dt=1./120;
 static constexpr V dock{12,5,-485};
 std::vector<Rock> rocks,inbound;
 struct Memory {Site site;std::vector<Rock> field;};
 std::vector<Memory> history;
 Collision crash;
 Structure frame;
 std::vector<Disruption> events;
 double wreckAge=0;
 Disruption* event(Site s){
  for(auto& d:events)if(d.site==s)return &d;
  return nullptr;
 }
 bool trigger(bool star){
  Site s{site.star,star?-1:site.body};
  if(training||phase!=Free||event(s)||(!star&&s.body<0))return false;
  events.emplace_back().start(s,(s.position(time)-position()).dir());
  return true;
 }
 void updateMass(){
  hullMass=std::max(3200.f,propulsion::mass-frame.lost-contact.lostMass-(21.5f-frame.air));
  hullInertia=propulsion::inertia-frame.removedI-contact.lostInertia;
  for(int i=0;i<3;i++)hullInertia[i]=std::max(hullInertia[i],propulsion::inertia[i]*.12f);
 }
 void loss(){
  if(phase==Lost)return;
  // Only the residual energy reaching the central truss drives secondary failure.
  frame.damage(1,std::max(1.f,.24f*crash.energy),modules[1].offset,crash.impulse,true);
  frame.separate(crash,p,v,q,omega,hullMass,hullInertia);
  updateMass();
  ruptured=true;phase=Lost;plant.cutoff();frame.volume.engines(plant,Structure::weight);drive={};
 }
 void gravityEvents(V& accel){
  for(auto& d:events){
   if(d.site.star!=site.star||training)continue;
   V ship=(wide(p-center())+site.orbit(time)-d.site.orbit(time)).local()/float(d.R);
   V g=d.gravity(ship);
   if(d.disrupted&&d.site!=site){
    float r=std::max(1.f,ship.length());
    g+=ship/(r*r*r);
   }
   V field=g*float(d.R/(d.unit*d.unit));
   accel+=field;
   // The local rock field and detached sections are in the same free fall.
   for(auto& a:rocks)a.velocity+=field*dt;
   for(auto& b:frame.parts)if(b.free)b.v+=field*dt;
   for(int i:frame.hardware.debris)frame.hardware.items[i].v+=field*dt;
   if(ruptured)continue;
   for(auto& c:d.cloud){
    if((ship-c.x).length()<c.radius){
     d.shipHits++;crash.section=1;crash.energy=1.e10f;
     crash.impulse=q.conjugated().rotatedVector(c.v*float(d.speed())-v)*hullMass;
     loss();return;
    }
   }
  }
 }
 Site site{},destination{0,1};
 bool direct=false;
 V localCenter=V(-.82,.11,-1).normalized()*(6371*2250.f),arrival;
 D3 departure,finish;
 Q departureRotation,arrivalRotation;
 double transit=6;
 V previousP;
 D3 position()const{
  if(phase!=Warp)return site.position(time)-wide(localCenter)+wide(p);
  double u=clamp(elapsed/transit,0.,1.),s=2*std::min(u,1.-u);
  double length=(finish-departure).length();
  double scale=800000.;
  double fraction=scale*std::expm1(std::log1p(.5*length/scale)*s*s*(3-2*s))/std::max(1.,length);
  D3 point=u<.5?departure+(finish-departure)*fraction:finish+(departure-finish)*fraction;
  // Bend a close pass around the limb, without moving either endpoint.
  int system=visibleSystem();
  V along=(finish-departure).dir();
  for(int j=-1;j<Site{system,-1}.count();j++){
   Site body{system,j};
   D3 offset=point-body.position(time);
   double radius=body.radius(),dist=offset.length();
   if(dist>1.8*radius)continue;
   V r=offset.local();
   V side=r-along*V::dotProduct(r,along);
   if(side.length()<.001*radius)side=V::crossProduct(along,std::abs(along.y())<.8?V(0,1,0):V(1,0,0));
   point=point+wide(side.normalized())*(1.8*radius-dist);
  }
  return point;
 }
 int visibleSystem()const{return phase==Warp&&elapsed>transit*.5?destination.star:site.star;}
 void choose(Site s){direct=true;destination=s;}
 Site route()const{return direct?destination:original(target);}
 void beginTransit(){
  departure=position();departureRotation=q;
  V ray=(destination.position(time+transit)-departure).dir();
  arrival=ray*float(destination.radius()*(destination.body<0?5.8:2.45));
  finish=destination.position(time+transit)-wide(arrival);
  arrivalRotation=Q::rotationTo({0,0,-1},ray);
  auto saved=std::find_if(history.begin(),history.end(),[&](auto& m){return m.site==site;});
  if(saved==history.end())history.push_back({site,rocks});else saved->field=rocks;
  inbound=makeField(destination);
  for(auto& cache:history)if(cache.site==destination){inbound=cache.field;break;}
  phase=Warp;elapsed=0;plant.cutoff();drive=omega={};
 }
 Flight(){field();}
 void field(){
  if(!direct&&site.type()!=here){
   site=original(here);localCenter=V(-.82,.11,-1).normalized()*(planets[here].r*2250.f);
  }
  rocks=makeField(site);
 }
 static std::vector<Rock> makeField(Site where){
  std::vector<Rock> rocks(110);
  std::mt19937 rng(281+where.type()+where.star*117+(where.body+1)*743*(where.star>=6||where.body<0));
  std::uniform_real_distribution<float> f(-1,1);
  for(auto& a:rocks){
   do{a.pos={f(rng)*1450,f(rng)*470,f(rng)*1350-650};a.r=4+std::pow(std::abs(f(rng)),3.f)*66;}
   while(a.pos.length()<350||std::hypot(a.pos.x(),a.pos.y())<a.r+70);
  }
  rocks[0]={{-163,-24,-94},15};rocks[1]={{105,-38,-190},29};
  return rocks;
 }
 void reset(bool station=false,bool near=false){
  int location=here;auto where=site;auto origin=localCenter;
  *this=Flight();training=station;
  if(station&&near){p=dock+V(.049,-.025,8.95);v={-.006,.003,-.16};}
  if(!station){here=location;site=where;localCenter=origin;target=here^1;field();}
 }
 float duration()const{return jumping()?transit:route().star==site.star?5:10;}
 bool jumping()const{return phase>=Align&&phase<=Warp;}
 void aim(V d){goal=Q::rotationTo({0,0,-1},d.normalized());steering=true;}
 void cancel(){if(phase==Warp)return;if(jumping())phase=Free;steering=automatic=false;}
 bool jump(){
  if(training||phase!=Free||cool>0||frame.cabinLost||crash.gone[3])return false;
  if(!direct&&site.type()!=here)field();
  destination=route();
  if(destination==site)return false;
  transit=destination.star==site.star?5.:10.;
  aim((destination.position(time+transit)-position()).dir());
  phase=Align;elapsed=0;braking=false;return true;
 }
 V center()const{return localCenter;}
 V gap()const{return p+q.rotatedVector({0,0,-6.84})-dock;}
 float pull()const{float t=clamp(float((elapsed-2.4)/8),0.f,1.f);return t*t*(3-2*t);}
 float lock(int i)const{return clamp(float((elapsed-10.6-(i%4)*.26)/2.15),0.f,1.f);}
 int locks()const{int n=0;for(int i=0;i<8;i++)n+=lock(i)==1;return n;}
 using Feedback=std::function<Impact(const Flight&)>;
 void tick(Input in={},const Feedback& feedback={}){
  if(phase!=Lost)contact={};
  for(auto& d:events)if(d.site.star==site.star&&!training)d.tick(float(dt*.34));
  if(phase==Lost&&ruptured){
   V field;gravityEvents(field);v+=field*dt;
   time+=dt;wreckAge+=dt;
   if(!training)crash.resolve(rocks,previousP,p,v,omega,q,hullMass,hullInertia,dt);
   frame.step(crash,rocks,p,v,q,omega,hullMass,hullInertia,dt);
   updateMass();previousP=p;p+=v*dt;
   if(omega.length()>.0001f)q=(q*Q::fromAxisAndAngle(omega.normalized(),omega.length()*dt*180/pi)).normalized();
   return;
  }
  if(phase>=Warp){
   plant.step({}, {},dt);
   heat=plant.jets[0].heat;
   if(feedback&&phase!=Lost)feedback(*this);
  }
  // During capture and lock the constraint absorbs remaining impacts.
  if(phase==Lost||phase==Locked)return;
  time+=dt;elapsed+=dt;cool=std::max(0.,cool-dt);
  if(phase==Warp){
   q=Q::slerp(departureRotation,arrivalRotation,float(elapsed/transit));
   if(elapsed>=duration()){
    for(auto& b:frame.parts)if(b.free)b.x={1.e7f,0,0};
    for(int id:frame.hardware.debris)frame.hardware.items[id].x={1.e7f+float(id)*5,0,0};
    site=destination;here=site.type();localCenter=arrival;
    target=here^1;phase=Free;cool=1;elapsed=0;
    previousP=p=omega=drive=v={};q=arrivalRotation;steering=false;rocks.swap(inbound);inbound.clear();
   }
   return;
  }
  if(phase==Capture){
   auto e=p-dock-V(0,0,6.84+1.12*(1-pull()));
   v+=(-e*7-v*5)*dt;p+=v*dt;q=Q::slerp(q,Q(),.04);
   if(locks()==8){phase=Locked;v={};p=dock+V(0,0,6.84);}
   return;
  }
  if(frame.cabinLost){in={};braking=false;cancel();}
  if(!in.turn.isNull()||in.brake||(!in.thrust.isNull()&&(jumping()||automatic)))cancel();
  if(!in.thrust.isNull())braking=false;
  if(automatic){goal=Q();steering=true;}
  V rate=in.turn*(training?.21:.78);
  if(steering){
   auto d=q.conjugated()*goal;
   rate=d.vector()*(d.scalar()<0?-5:5);
   if(rate.length()>1.35)rate=rate.normalized()*1.35;
   if(d.vector().length()<.006&&omega.length()<.05){
    if(phase==Align){phase=Charge;elapsed=0;}
    else if(phase==Free)steering=false;
   }
  }
  V alpha=(rate-omega)*12.f;
  if(alpha.length()>2.6f)alpha=alpha.normalized()*2.6f;
  if(rate.isNull()&&omega.length()<.00002f)alpha={};
  if(phase==Charge){in.thrust={0,0,-1};if(elapsed>=1.8){beginTransit();return;}}
  V limits=training?V(.42,.42,2.1):V(14,14,34);
  if(automatic){
   auto e=gap();float z=std::max(0.f,e.z()-1.12f);
   float speed=std::min({15.f,.16f+z*.23f,std::sqrt(z*1.1f+.0256f)});
   if(z<20&&std::hypot(e.x(),e.y())>.18)speed=0;
   V desired(clamp(-e.x()*.36f,-2.f,2.f),clamp(-e.y()*.36f,-2.f,2.f),-speed);
   in.thrust=q.conjugated().rotatedVector((desired-v)*1.8)/limits;
  }
  if(braking||in.brake)in.thrust=q.conjugated().rotatedVector(-v*2)/limits;
  if(in.thrust.length()>1)in.thrust.normalize();
  // Angular momentum in the body frame. The mixer gets the requested
  // moment. Gas impacts add a separate impulse at the point of contact.
  const auto I=hullInertia;
  V gyro=V::crossProduct(omega,I*omega);
  if(frame.cabinLost)plant.cutoff();else plant.step(limits*in.thrust,I*alpha+gyro,dt);
  heat=plant.jets[0].heat;
  if(training)crash.station(p,v,omega,q,hullMass,hullInertia,time,dt);
  else crash.resolve(rocks,previousP,p,v,omega,q,hullMass,hullInertia,dt);
  if(crash.energy>0)frame.damage(crash.section,crash.energy,crash.point,crash.impulse);
  if(feedback)contact=feedback(*this);
  if(contact.breaches>0){
   frame.hole=std::max(frame.hole,contact.breaches*.00055f);
   if(contact.breaches>=48){loss();return;}
  }
  if(crash.integrity<=0||crash.wear[1]>=1||crash.wear[2]>=1){loss();return;}
  if(!Hardware::specs.empty())frame.volume.engines(plant,Structure::weight);
  frame.step(crash,rocks,p,v,q,omega,hullMass,hullInertia,dt);
  updateMass();
  for(auto& jet:plant.jets){
   int zone=(jet.mount.x()<0?0:2)+(jet.mount.z()<1?0:1);
   int side=zone/2;
   bool off=crash.gone[6+side]||(zone%2?(crash.gone[8+side]||(jet.type==propulsion::Main&&crash.gone[10+side])):crash.gone[4+side]);
   jet.capacity=off?0.f:(1-contact.branch[zone])*crash.capacity(side,zone%2);
   if(off)jet.valve=jet.mean=jet.pressure=jet.previous=0;
  }
  if(frame.cabinLost){automatic=steering=false;plant.cutoff();}
  V old=omega;
  omega+=((plant.moment-gyro)*dt+contact.angular)/I;
  V mid=(old+omega)*.5f;
  if(mid.length()>1e-8)q=(q*Q::fromAxisAndAngle(mid.normalized(),mid.length()*dt*180/pi)).normalized();
  V bodyAccel=(plant.force+contact.impulse/dt)/hullMass;
  drive=bodyAccel/limits;
  V accel=q.rotatedVector(bodyAccel);
  if(!training){
   // A local reference follows its orbit. Handover preserves position and
   // velocity when a pilot approaches another body under manual thrust.
   if(p.lengthSquared()>1.e12f){
    D3 relative=wide(center()-p)-site.orbit(time);
    for(int id=-1;id<site.count();id++){
     Site other{site.star,id};if(other==site)continue;
     D3 delta=relative+other.orbit(time);
     if(delta.length()<other.radius()*(id<0?2.:4.)&&delta.length()<(center()-p).length()){
      D3 dv=(site.orbit(time+.5)-site.orbit(time-.5))-(other.orbit(time+.5)-other.orbit(time-.5));
      v+=dv.local();site=other;here=site.type();localCenter=delta.local();
      for(auto& rock:rocks)rock.pos-=p;
      for(auto& part:frame.parts)if(part.free)part.x-=p;
      for(int id:frame.hardware.debris)frame.hardware.items[id].x-=p;
      p=previousP={};break;
     }
    }
   }
   V c=center(),r=c-p;
   float n=std::sqrt(9.8/(c.length()*2.25*2.25));
   V o=V::crossProduct(c,{0,1,0}).normalized()*n;
   gravityEvents(accel);if(phase==Lost)return;
   if(r.length()<site.radius()&&(!event(site)||!event(site)->disrupted)){loss();return;}
   if(!event(site)||!event(site)->disrupted)accel+=(r*std::pow(c.length()/r.length(),3)-c)*(n*n)-2*V::crossProduct(o,v)-V::crossProduct(o,V::crossProduct(o,p));
  }
  previousP=p;
  p+=v*dt+accel*(dt*dt/2);v+=accel*dt;
  if(braking&&v.length()<.005&&plant.peak<.001)braking=false;
  if(training){
   V tip=p+q.rotatedVector({0,0,-8.52})-dock;
   if(tip.z()<=-.56&&tip.z()>-3&&std::hypot(tip.x(),tip.y())<3.2f&&v.z()<0){
    bool ok=std::hypot(tip.x(),tip.y())<=.25&&std::hypot(v.x(),v.y())<=.08&&v.z()<0&&v.z()>=-.3&&q.vector().length()<.02618&&omega.length()<.0175;
    if(ok&&crash.wear[12]<.8f){phase=Capture;elapsed=0;automatic=false;drive=omega={};plant.cutoff();}
    else{
     automatic=steering=false;
     p.setZ(p.z()-.55f-tip.z());
     float loss=.5f*hullMass*v.z()*v.z()*.99f;
     v.setZ(-.1f*v.z());
     crash.section=12;crash.wear[12]=std::min(1.f,crash.wear[12]+loss/8.e6f);
     crash.integrity=std::max(0.f,crash.integrity-loss/105.e6f);
     if(crash.wear[12]>=1){phase=Lost;plant.cutoff();}
    }
   }
  }
 }
};
