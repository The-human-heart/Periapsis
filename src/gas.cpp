#include "gas.hpp"
#include "shell.hpp"
#include <QFile>
#include <QDebug>
#include <cstring>
#include <numeric>

void Gas::allocate(int i,int bytes,const void* data){
 glBindBuffer(GL_SHADER_STORAGE_BUFFER,buffers[i]);
 glBufferData(GL_SHADER_STORAGE_BUFFER,bytes,data,GL_DYNAMIC_DRAW);
 if(!data)clear(i);
}
void Gas::clear(int i){
 glBindBuffer(GL_SHADER_STORAGE_BUFFER,buffers[i]);
 glClearBufferData(GL_SHADER_STORAGE_BUFFER,GL_R32UI,GL_RED_INTEGER,GL_UNSIGNED_INT,nullptr);
}
void Gas::bind(){
 for(int i=0;i<8;i++)glBindBufferBase(GL_SHADER_STORAGE_BUFFER,i,buffers[i]);
}
// Depth-first BVH. Each node stores a skip address for stackless traversal.
void Gas::hull(){

 Shell shell;
 std::vector<QVector4D> tris;
 unsigned firstVertex=0;
 for(QString name:{"ship","flange"}){
  QFile file("assets/"+name+".mesh");if(!file.open(QIODevice::ReadOnly))qFatal("Missing collision mesh");
  auto data=qUncompress(file.readAll());
  unsigned size[2];memcpy(size,data.constData(),8);
  auto vertex=[&](unsigned index){
   unsigned id;memcpy(&id,data.constData()+8+52*size[0]+4*index,4);
   float xyz[3];memcpy(xyz,data.constData()+8+52*id,12);
   return V(xyz[0],xyz[1],xyz[2]-(name=="flange"?6.84f:0.f));
  };
  for(unsigned i=0;i<size[1];i+=3){
   V a=vertex(i),b=vertex(i+1),c=vertex(i+2);
   if(V::crossProduct(b-a,c-a).lengthSquared()<1e-14f)continue;
   // Exported vertex channels: linear colour, roughness and surface type.
   unsigned id;memcpy(&id,data.constData()+8+52*size[0]+4*i,4);
   float style[5];memcpy(style,data.constData()+8+52*id+32,20);
   unsigned material=style[4]==4?4:style[4]==1?1:
     (std::abs(style[0]-.474f)<.005f&&style[2]<.08f)?3:2;
   shell.add(a,b,c,material);
   int part=Hardware::hullIds.at(firstVertex+id);
   tris.emplace_back(a,Hardware::specs[part].owner);tris.emplace_back(b-a,part);tris.emplace_back(c-a,0);
  }
  firstVertex+=size[0];
 }
 static_assert(sizeof(Shell::Cell)==48&&sizeof(Shell::Node)==96);
 nodes=shell.occupied.size();
 allocate(4,Shell::count*48,shell.field.data());
 allocate(6,nodes*96,shell.occupied.data());
 propulsion::Plant reference;
 for(int k=0;k<16;k++){
  float best=1.e10;
  for(auto& node:shell.occupied){
   int h=node.normal[3];
   V p=V(h%96-47.5,h/96%64-31.5,h/6144-63.5)*.125f;
   float d=(reference.jets[k].mount-p).lengthSquared();
   if(d<best){mountCells[k]=h;best=d;}
  }
 }
 std::vector<unsigned> order(tris.size()/3);
 std::iota(order.begin(),order.end(),0);
 std::vector<QVector4D> bounds,sorted;
 auto build=[&](auto& self,int start,int end)->void{
  V lo(100,100,100),hi=-lo;
  for(int i=start;i<end;i++){
   auto t=&tris[order[i]*3];
   for(int k=0;k<3;k++){
    float a=t[0][k],b=a+t[1][k],c=a+t[2][k];
    lo[k]=std::min({lo[k],a,b,c});hi[k]=std::max({hi[k],a,b,c});
   }
  }
  int node=bounds.size();
  bounds.emplace_back(lo,0);bounds.emplace_back(hi,0);
  if(end-start<=6){
   bounds[node+1].setW(sorted.size()+1);
   for(int i=start;i<end;i++){
    auto t=&tris[order[i]*3];sorted.insert(sorted.end(),t,t+3);
   }
   bounds[node].setW(sorted.size());
  }else{
   V extent=hi-lo;
   int axis=extent.x()>extent.y()?0:1;
   if(extent.z()>extent[axis])axis=2;
   auto key=[&](unsigned i){return 3*tris[i*3][axis]+tris[i*3+1][axis]+tris[i*3+2][axis];};
   int mid=(start+end)/2;
   std::nth_element(order.begin()+start,order.begin()+mid,order.begin()+end,[&](unsigned i,unsigned j){return key(i)<key(j);});
   self(self,start,mid);self(self,mid,end);
   bounds[node].setW(bounds.size());
  }
 };
 build(build,0,order.size());
 allocate(2,bounds.size()*16,bounds.data());allocate(3,sorted.size()*16,sorted.data());
}
void Gas::init(){
 if(!initializeOpenGLFunctions())qFatal("Periapsis requires OpenGL 4.3 Core");
 auto make=[](QOpenGLShaderProgram& p,QString name){
  auto read=[](QString path){
   QFile file("shaders/"+path);
   if(!file.open(QIODevice::ReadOnly))qFatal("Missing shader");
   return file.readAll();
  };
  auto source=read(name+".comp");
  for(QByteArray include:{"physics.glsl","intersect.glsl"})
   source.replace("#include \""+include+"\"",read(include));
  if(!p.addShaderFromSourceCode(QOpenGLShader::Compute,source)||!p.link())qFatal("%s",qPrintable(p.log()));
 };
 make(move,"transport");make(pair,"collide");make(thermal,"thermal");make(mechanics,"mechanics");make(shards,"debris");
 if(!dots.addShaderFromSourceFile(QOpenGLShader::Vertex,"shaders/gas.vert")||
    !dots.addShaderFromSourceFile(QOpenGLShader::Fragment,"shaders/gas.frag")||!dots.link())qFatal("%s",qPrintable(dots.log()));
 if(!chips.addShaderFromSourceFile(QOpenGLShader::Vertex,"shaders/chips.vert")||
    !chips.addShaderFromSourceFile(QOpenGLShader::Fragment,"shaders/chips.frag")||!chips.link())qFatal("%s",qPrintable(chips.log()));
 glGenVertexArrays(1,&vao);glGenBuffers(8,buffers);
 allocate(7,16+1024*32);
 allocate(0,count*48);allocate(1,48*48*48*8);hull();
 allocate(5,sizeof(Stats));
 bind();enabled=true;
}
void Gas::diffuse(bool wipe){
 thermal.bind();
 thermal.setUniformValue("layer",layer);
 thermal.setUniformValue("resetWall",int(wipe));
 glDispatchCompute((nodes+127)/128,1,1);
 glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT|GL_BUFFER_UPDATE_BARRIER_BIT);
 layer=wipe?0:1-layer;
 thermal.release();
}
bool Gas::testDiffusion(){
 // Pulse one actual hull cell. Verify neighbour heating and the energy
 // balance including radiation, then restore a cold surface.
 prepare();
 std::vector<Shell::Cell> grid(Shell::count);
 glBindBuffer(GL_SHADER_STORAGE_BUFFER,buffers[4]);
 glGetBufferSubData(GL_SHADER_STORAGE_BUFFER,0,grid.size()*48,grid.data());
 int h=0;
 while(h<Shell::count-1&&(grid[h].solid!=1||h%96==95||!grid[h+1].solid))++h;
 if(h>=Shell::count-1)return false;
 grid[h].temperature[layer]=100.f;
 glBufferSubData(GL_SHADER_STORAGE_BUFFER,h*48,48,&grid[h]);
 diffuse(false);
 glGetBufferSubData(GL_SHADER_STORAGE_BUFFER,0,grid.size()*48,grid.data());
 double sum=0;
 const double capacities[]={0,24.3*900,31.2*500,26.88*385,41*460};
 for(auto& c:grid)sum+=c.temperature[layer]*capacities[c.solid]/capacities[1];
 double expected=100.-.82*5.6703744e-8*(std::pow(393.15,4)-std::pow(293.15,4))/(120*2700*900*.009);
 qInfo()<<"Thermal pulse K: source, neighbour, sum, expected"<<grid[h].temperature[layer]<<grid[h+1].temperature[layer]<<sum<<expected;
 bool ok=grid[h+1].temperature[layer]>0&&grid[h].temperature[layer]<100&&std::abs(sum-expected)<.00001;
 // Melt half the aluminium cell, remove the latent heat and verify
 // that it refreezes but retains the permanent set.
 auto pulse=[&](int joules){
  grid[h].joules=joules;
  glBufferSubData(GL_SHADER_STORAGE_BUFFER,h*48,48,&grid[h]);
  diffuse(false);
  glGetBufferSubData(GL_SHADER_STORAGE_BUFFER,h*48,48,&grid[h]);
 };
 grid[h].temperature[layer]=600.f;
 pulse(74040);
 float molten=grid[h].melt[layer];
 ok=ok&&std::abs(molten-.5f)<.002f&&std::abs(grid[h].temperature[layer]-600)<.01f;
 pulse(-75000);
 ok=ok&&grid[h].melt[layer]==0&&grid[h].damage[layer]>.3f;
 qInfo()<<"Fusion, refrozen, permanent damage"<<molten<<grid[h].melt[layer]<<grid[h].damage[layer];
 reset();prepare();
 // A single off-axis projectile in a non-accelerating ship frame. Compare
 // the integrated contact impulse to the measured loss of fragment momentum.
 for(float mass:{.008f,.08f}){
  Flight bench;
  struct Body {QVector4D p,v;};
  Body entries[5]={{{.51f,3.2f,.25f,0},{0,-210,0,mass}}};
  glBindBuffer(GL_SHADER_STORAGE_BUFFER,buffers[7]);
  unsigned head=1;
  glBufferSubData(GL_SHADER_STORAGE_BUFFER,0,4,&head);
  glBufferSubData(GL_SHADER_STORAGE_BUFFER,16,sizeof(Body),entries);
  stats.fragments=1;world=bench.here;
  Impact reaction=step(bench);
  glBindBuffer(GL_SHADER_STORAGE_BUFFER,buffers[7]);
  glGetBufferSubData(GL_SHADER_STORAGE_BUFFER,16,sizeof(entries),entries);
  V expectedJ=V(0,-210,0)*mass;
  V expectedL=V::crossProduct(V(.51f,3.2f,.25f),expectedJ);
  float released=0;
  for(int n=0;n<5;n++){
   V momentum=entries[n].v.toVector3D()*entries[n].v.w();
   expectedJ-=momentum;
   expectedL-=V::crossProduct(entries[n].p.toVector3D(),momentum);
   if(n)released+=entries[n].v.w();
  }
  qInfo()<<"Shard kg, hits, released kg, impulse error Ns, angular error Nms"
         <<mass<<stats.collisions<<released<<(reaction.impulse-expectedJ).length()<<(reaction.angular-expectedL).length();
  ok=ok&&stats.collisions>0&&stats.hitEnergy>0&&stats.peakStress>0&&
     (mass<.01f?stats.peak>0:stats.holes==1)&&std::abs(reaction.lostMass-released)<.00051f&&
     (reaction.impulse-expectedJ).length()<.003&&(reaction.angular-expectedL).length()<.012;
  reset();prepare();
 }
 return ok;
}
void Gas::prepare(){
 bind();
 if(!invalid)return;
 clear(0);clear(1);clear(5);clear(7);diffuse(true);
 totalHits=0;stats={};world=-1;invalid=false;tail=0;cursor=serial=0;carry=0;
}
Impact Gas::step(const Flight& f){
 if(!enabled)return {};
 prepare();
 if(world!=f.here||f.phase==Flight::Warp){
  if(world!=f.here||stats.fragments)clear(7);
  if(tail){clear(0);clear(1);}
  world=f.here;tail=0;carry=0;
 }
 constexpr int steps=6;
 interval=Flight::dt;
 if(f.plant.flow>.0005&&f.phase!=Flight::Warp)tail=3;
 if(f.crash.energy==0&&!tail&&!stats.heated&&!stats.hits&&!stats.holes&&!stats.warped&&!stats.fragments&&stats.peakStress<.01f){stats={};return {};}
 clear(5);
 if(tail){
  --tail;
  std::array<QVector4D,16> exits,axes;
  float total=0;
  for(int k=0;k<16;k++){
   const auto& j=f.plant.jets[k];
   total+=j.mean*j.maxForce/j.exhaustSpeed;
   exits[k]=QVector4D(j.exit(),j.size*.84f);
   axes[k]=QVector4D(j.axis*j.exhaustSpeed,total);
  }
  move.bind();
  std::array<GLuint,64> missing{};
  for(int id:f.frame.hardware.debris)missing[id/32]|=1u<<(id%32);
  glUniform1uiv(move.uniformLocation("loose"),64,missing.data());
  move.setUniformValueArray("exitR",exits.data(),16);
  move.setUniformValueArray("axisCDF",axes.data(),16);
  move.setUniformValue("omega",f.omega);move.setUniformValue("sampleMass",weight);
  move.setUniformValue("layer",layer);move.setUniformValue("missingParts",int(f.frame.mask));
  float expected=total*Flight::dt/(steps*weight);
  for(int i=0;i<steps;i++){
   move.bind();
   move.setUniformValue("base",int(cursor));
   move.setUniformValue("seed",int(++serial&0x7fffffff));
   carry+=expected;
   int emitted=std::min(2048,int(carry));
   carry-=emitted;
   move.setUniformValue("emitCount",emitted);
   move.setUniformValue("finalStep",int(i==steps-1));
   glDispatchCompute(count/128,1,1);
   glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
   cursor=(cursor+2048)%count;
   pair.bind();pair.setUniformValue("sampleMass",weight);glDispatchCompute(count/128,1,1);
   glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
  }
 }
 solve(f);
 thermal.bind();thermal.setUniformValue("time",float(f.time));
 diffuse(false);
 glBindBuffer(GL_SHADER_STORAGE_BUFFER,buffers[5]);glGetBufferSubData(GL_SHADER_STORAGE_BUFFER,0,sizeof(stats),&stats);
 totalHits+=stats.collisions;
 auto impulse=[](const int* a){return V(a[0],a[1],a[2])*.001f;};
 Impact result{impulse(stats.impulse),impulse(stats.torque)};
 result.lostMass=.001f*stats.grams;
 result.lostInertia=V(stats.inertia[0],stats.inertia[1],stats.inertia[2])*.001f;
 result.breaches=stats.core;
 for(int i=0;i<4;i++)result.branch[i]=std::min(1.f,stats.sectors[i]/32000.f);
 return result;
}
void Gas::draw(const QMatrix4x4& m,bool inspect){
 if(!enabled||!stats.active)return;
 glEnable(GL_PROGRAM_POINT_SIZE);glBindVertexArray(vao);
 dots.bind();dots.setUniformValue("mvp",m);dots.setUniformValue("inspect",int(inspect));
 glDrawArrays(GL_POINTS,0,count);
 glDisable(GL_PROGRAM_POINT_SIZE);dots.release();
}

void Gas::debris(const Flight& f,const QMatrix4x4& vp){
 if(!stats.holes||f.phase==Flight::Warp)return;
 glBindVertexArray(vao);chips.bind();
 QMatrix4x4 ship=vp;ship.rotate(f.q);chips.setUniformValue("vp",ship);
 chips.setUniformValue("time",float(f.time));
 glDrawArraysInstanced(GL_TRIANGLES,0,12,256*4);
 chips.release();
}

void Gas::solve(const Flight& f){
 auto setup=[&](QOpenGLShaderProgram& p){
  p.bind();
  p.setUniformValue("layer",layer);
  p.setUniformValue("acceleration",f.plant.force/f.hullMass);
  p.setUniformValue("spinAccel",f.plant.moment/f.hullInertia);
  p.setUniformValue("omega",f.omega);
 };
 if(stats.holes||stats.fragments){
  setup(shards);shards.setUniformValue("missingParts",int(f.frame.mask));shards.setUniformValue("time",float(f.time));
  std::array<GLuint,64> missing{};
  for(int id:f.frame.hardware.debris)missing[id/32]|=1u<<(id%32);
  glUniform1uiv(shards.uniformLocation("loose"),64,missing.data());
  glDispatchCompute(8,1,1);glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
 }
 setup(mechanics);
 mechanics.setUniformValue("strike",QVector4D(f.crash.point,f.phase==Flight::Free?f.crash.energy:0));
 mechanics.setUniformValue("strikeImpulse",f.crash.impulse);
 std::array<QVector4D,16> loads;
 for(int k=0;k<16;k++){
  auto& j=f.plant.jets[k];
  loads[k]=QVector4D(-j.axis*(j.mean*j.maxForce),mountCells[k]);
 }
 mechanics.setUniformValueArray("mounts",loads.data(),16);
 for(int i=0;i<4;i++){
  mechanics.setUniformValue("iteration",i);
  glDispatchCompute((nodes+127)/128,1,1);
  glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
 }
}

void Gas::hydro(Disruption& d,float dt){
 if(!d.disrupted)return;
 if(!fluid.isLinked()){
  if(!fluid.addShaderFromSourceFile(QOpenGLShader::Compute,"shaders/hydro.comp")||!fluid.link())
   qFatal("%s",qPrintable(fluid.log()));
  glGenBuffers(3,flowBuffers);
 }
 int n=int(d.cloud.size()),bytes=n*sizeof(Disruption::Clump);
 for(int i=0;i<3;i++){
  glBindBuffer(GL_SHADER_STORAGE_BUFFER,flowBuffers[i]);
  glBufferData(GL_SHADER_STORAGE_BUFFER,i==2?n*16:bytes,i==0?d.cloud.data():nullptr,GL_STREAM_DRAW);
  glBindBufferBase(GL_SHADER_STORAGE_BUFFER,i,flowBuffers[i]);
 }
 fluid.bind();fluid.setUniformValue("count",n);
 fluid.setUniformValue("kind",d.stellar?2:d.gas?1:0);
 fluid.setUniformValue("dt",dt);
 for(int pass=0;pass<2;pass++){
  fluid.setUniformValue("passIndex",pass);
  glDispatchCompute((n+63)/64,1,1);
  glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT|GL_BUFFER_UPDATE_BARRIER_BIT);
 }
 glBindBuffer(GL_SHADER_STORAGE_BUFFER,flowBuffers[1]);
 glGetBufferSubData(GL_SHADER_STORAGE_BUFFER,0,bytes,d.cloud.data());
 bind();d.steps++;
 d.peakDensity=d.peakPressure=0;
 for(auto& b:d.cloud){
  d.peakDensity=std::max(d.peakDensity,b.density);
  d.peakPressure=std::max(d.peakPressure,b.pressure);
 }
}
