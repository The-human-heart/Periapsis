#include "render.hpp"
#include <QImage>
#include <QOpenGLContext>
#include <QFile>
#include <QColor>
#include <QDebug>
#include <cstring>
#include <QTextStream>
static QByteArray file(QString name){
 QFile f(name);if(!f.open(QIODevice::ReadOnly))qFatal("Missing %s",qPrintable(name));
 return f.readAll();
}
void Render::load(QString name){
 auto data=qUncompress(file("assets/"+name+".mesh"));
 unsigned meta[2];if(data.size()<8)qFatal("Invalid mesh");memcpy(meta,data.constData(),8);
 auto len=meta[0]*52u;
 if(data.size()!=8+len+4*meta[1])qFatal("Mesh size");
 auto& m=meshes[name];m.count=meta[1];
 glGenVertexArrays(1,&m.vao);glBindVertexArray(m.vao);
 glGenBuffers(1,&m.vbo);glBindBuffer(GL_ARRAY_BUFFER,m.vbo);
 glBufferData(GL_ARRAY_BUFFER,len,data.constData()+8,GL_STATIC_DRAW);
 glGenBuffers(1,&m.ebo);glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,m.ebo);
 glBufferData(GL_ELEMENT_ARRAY_BUFFER,meta[1]*4,data.constData()+8+len,GL_STATIC_DRAW);
 if(name=="ship"||name=="flange"||name=="arm"||name=="rod"||name=="head"){
  QFile parts("assets/"+name+".parts");
  if(!parts.open(QIODevice::ReadOnly))qFatal("Missing mechanical metadata");
  std::vector<int> ids(meta[0],-1);
  for(int copy=0;copy<(name=="arm"?8:1);copy++){
   parts.seek(0);QTextStream in(&parts);
   Mat mount;
   if(name!="ship")mount.translate(0,0,-6.84);
   if(name=="head")mount.translate(0,0,-1.68);
   if(name=="arm"){mount.rotate(copy*45,0,0,1);mount.translate(1.535,0,.285);mount.rotate(-60,0,1,0);}
   int cursor=0;
   while(!in.atEnd()){
    QString line=in.readLine();if(line.isEmpty())continue;
    int first,n,sides;QString type;QTextStream row(&line);row>>first>>n>>type>>sides;
    if(first!=cursor||n<=0||first+n>int(meta[0]))qFatal("Part range mismatch");
    V lo(100,100,100),hi=-lo;
    for(int i=first;i<first+n;i++){
     float xyz[3];memcpy(xyz,data.constData()+8+52*i,12);
     for(int k=0;k<3;k++){lo[k]=std::min(lo[k],xyz[k]);hi[k]=std::max(hi[k],xyz[k]);}
     if(!copy)ids[i]=Hardware::specs.size();
    }
    V center=mount.map((lo+hi)*.5f),dim=hi-lo;
    int owner=name=="ship"?zone(center):12;
    bool bolt=type=="CylinderGeometry"&&sides==6;
    float r=clamp(.42f*std::cbrt(dim.x()*dim.y()*dim.z()),.009f,.62f);
    float kg=bolt?.085f:clamp(r*r*58,.035f,22.f);
    Hardware::specs.push_back({center,r,kg,owner,bolt,mount});
    cursor+=n;if(name=="arm"&&!copy)armCount++;
   }
   if(cursor!=int(meta[0]))qFatal("Incomplete part geometry");
  }
  if(name=="ship"||name=="flange")Hardware::hullIds.insert(Hardware::hullIds.end(),ids.begin(),ids.end());
  GLuint attr;glGenBuffers(1,&attr);glBindBuffer(GL_ARRAY_BUFFER,attr);
  glBufferData(GL_ARRAY_BUFFER,ids.size()*4,ids.data(),GL_STATIC_DRAW);
  glEnableVertexAttribArray(5);glVertexAttribIPointer(5,1,GL_INT,4,nullptr);
  glBindBuffer(GL_ARRAY_BUFFER,m.vbo);
 }
 int widths[]={3,3,2,3,2};
 for(int i=0,k=0;i<5;k+=widths[i++]){glEnableVertexAttribArray(i);glVertexAttribPointer(i,widths[i],GL_FLOAT,GL_FALSE,52,(void*)(uintptr_t)(k*4));}
}
void Render::init(){
 initializeOpenGLFunctions();
 device=(const char*)glGetString(GL_RENDERER);qInfo()<<"GPU"<<device;
 auto shader=[](Program&p,QString vert,QString frag){
  if(!p.addShaderFromSourceCode(QOpenGLShader::Vertex,file("shaders/"+vert+".vert"))||
     !p.addShaderFromSourceCode(QOpenGLShader::Fragment,frag.isEmpty()?QByteArray("#version 330 core\nvoid main(){}"):file("shaders/"+frag+".frag"))||
     !p.link())qFatal("%s",qPrintable(p.log()));
 };
 shader(plasma,"plasma","plasma");shader(fragments,"fragment","fragment");shader(mist,"mist","mist");
 shader(stellar,"catalog","catalog");
 glGenVertexArrays(1,&skyVao);glBindVertexArray(skyVao);
 glGenBuffers(1,&skyVbo);glBindBuffer(GL_ARRAY_BUFFER,skyVbo);
 glEnableVertexAttribArray(0);glVertexAttribPointer(0,4,GL_FLOAT,GL_FALSE,28,nullptr);
 glEnableVertexAttribArray(1);glVertexAttribPointer(1,3,GL_FLOAT,GL_FALSE,28,(void*)16);
 shader(scene,"quad","space");shader(matter,"mesh","mesh");shader(post,"quad","post");shader(depth,"mesh","shadow");shader(plume,"plume","plume");
 Hardware::specs.clear();Hardware::hullIds.clear();armCount=0;
 glGenBuffers(1,&partBuffer);glGenBuffers(1,&volumeBuffer);
 for(QString n:{"ship","flange","port","wheel","rock","rod","head","arm"})load(n);
 // No CAD fastener schedule is available. Match each hex head to the
 // nearest larger component of the same assembly.
 if(Hardware::specs.size()>2048)qFatal("Part mask capacity exceeded");
 for(auto& bolt:Hardware::specs)if(bolt.bolt){
  float best=.52f;
  for(size_t j=0;j<Hardware::specs.size();j++){
   auto& m=Hardware::specs[j];if(m.bolt||m.owner!=bolt.owner||m.radius<bolt.radius)continue;
   float gap=std::abs((m.center-bolt.center).length()-m.radius);
   if(gap<best){best=gap;bolt.bracket=int(j);}
  }
  if(bolt.bracket>=0)Hardware::specs[bolt.bracket].fasteners++;
 }
 float totals[13]{};
 for(auto& s:Hardware::specs)totals[s.owner]+=s.mass;
 for(auto& s:Hardware::specs)s.mass*=std::min(1.f,.32f*Structure::weight[s.owner]/totals[s.owner]);
 qInfo()<<"Mechanical parts"<<Hardware::specs.size();
 gas.init();
 glGenVertexArrays(1,&empty);
 glGenTextures(7,tex);
 QStringList paths={"sky","planet","panels","rock","hull","clouds","giant"};
 for(int i=0;i<7;i++){
  QImage img=QImage("assets/"+paths[i]+".png").convertToFormat(QImage::Format_RGBA8888);
  if(img.isNull())qFatal("Missing texture");
  glBindTexture(GL_TEXTURE_2D,tex[i]);glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,img.width(),img.height(),0,GL_RGBA,GL_UNSIGNED_BYTE,img.bits());
  if(QOpenGLContext::currentContext()->hasExtension("GL_EXT_texture_filter_anisotropic")){
   GLfloat maxAniso=1;glGetFloatv(0x84ff,&maxAniso);glTexParameterf(GL_TEXTURE_2D,0x84fe,std::min(8.f,maxAniso));
  }
  glGenerateMipmap(GL_TEXTURE_2D);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR);
 }
 glGenFramebuffers(1,&shadow);glBindFramebuffer(GL_FRAMEBUFFER,shadow);
 glGenTextures(1,&shadowTex);glBindTexture(GL_TEXTURE_2D,shadowTex);
 glTexImage2D(GL_TEXTURE_2D,0,GL_DEPTH_COMPONENT24,2048,2048,0,GL_DEPTH_COMPONENT,GL_UNSIGNED_INT,nullptr);
 glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_COMPARE_MODE,GL_COMPARE_REF_TO_TEXTURE);
 glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
 glFramebufferTexture2D(GL_FRAMEBUFFER,GL_DEPTH_ATTACHMENT,GL_TEXTURE_2D,shadowTex,0);
 glDrawBuffer(GL_NONE);glReadBuffer(GL_NONE);
 if(glCheckFramebufferStatus(GL_FRAMEBUFFER)!=GL_FRAMEBUFFER_COMPLETE)qFatal("Shadow buffer");
 glGenFramebuffers(1,&resolved);glGenRenderbuffers(1,&multisample);glGenFramebuffers(1,&hdr);glGenTextures(1,&frame);glGenTextures(1,&depthMap);glGenRenderbuffers(1,&zbuf);
}
void Render::resize(int w,int h){
 if(width==w&&height==h)return;
 width=w;height=h;
 glBindFramebuffer(GL_FRAMEBUFFER,resolved);
 glBindTexture(GL_TEXTURE_2D,frame);glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA16F,w,h,0,GL_RGBA,GL_FLOAT,nullptr);
 glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR);
 for(int k:{GL_TEXTURE_WRAP_S,GL_TEXTURE_WRAP_T})glTexParameteri(GL_TEXTURE_2D,k,GL_CLAMP_TO_EDGE);
 glFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,frame,0);
 glBindTexture(GL_TEXTURE_2D,depthMap);
 glTexImage2D(GL_TEXTURE_2D,0,GL_DEPTH_COMPONENT24,w,h,0,GL_DEPTH_COMPONENT,GL_UNSIGNED_INT,nullptr);
 for(int k:{GL_TEXTURE_MIN_FILTER,GL_TEXTURE_MAG_FILTER})glTexParameteri(GL_TEXTURE_2D,k,GL_NEAREST);
 for(int k:{GL_TEXTURE_WRAP_S,GL_TEXTURE_WRAP_T})glTexParameteri(GL_TEXTURE_2D,k,GL_CLAMP_TO_EDGE);
 glFramebufferTexture2D(GL_FRAMEBUFFER,GL_DEPTH_ATTACHMENT,GL_TEXTURE_2D,depthMap,0);
 if(glCheckFramebufferStatus(GL_FRAMEBUFFER)!=GL_FRAMEBUFFER_COMPLETE)qFatal("Resolve buffer");
 glBindFramebuffer(GL_FRAMEBUFFER,hdr);
 glBindRenderbuffer(GL_RENDERBUFFER,multisample);glRenderbufferStorageMultisample(GL_RENDERBUFFER,4,GL_RGBA16F,w,h);
 glFramebufferRenderbuffer(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_RENDERBUFFER,multisample);
 glBindRenderbuffer(GL_RENDERBUFFER,zbuf);glRenderbufferStorageMultisample(GL_RENDERBUFFER,4,GL_DEPTH_COMPONENT24,w,h);
 glFramebufferRenderbuffer(GL_FRAMEBUFFER,GL_DEPTH_ATTACHMENT,GL_RENDERBUFFER,zbuf);
 if(glCheckFramebufferStatus(GL_FRAMEBUFFER)!=GL_FRAMEBUFFER_COMPLETE)qFatal("HDR buffer");
}
void Render::draw(Program& p,QString name,const Mat& m){
 auto& obj=meshes.at(name);p.setUniformValue("model",m);glBindVertexArray(obj.vao);
 glDrawElements(GL_TRIANGLES,obj.count,GL_UNSIGNED_INT,nullptr);
}
void Render::paint(const Flight& f,Camera c,int w,int h,GLuint target){
 glDisable(GL_SCISSOR_TEST);glDisable(GL_BLEND);glDisable(GL_CULL_FACE);glDepthMask(GL_TRUE);
 glActiveTexture(GL_TEXTURE0);resize(w,h);
 gas.prepare();
 D3 observer=f.position();int system=f.visibleSystem();
 D3 relative=catalog()[system].pos-observer;
 if(f.phase!=Flight::Warp)relative=wide(f.center()-f.p)-f.site.orbit(f.time);
 float time=f.time;
 bool jumping=f.phase==Flight::Warp;
 float progress=f.elapsed/f.duration();
 float warp=jumping?std::pow(std::sin(pi*progress),4.f):0;
 V sun=relative.dir();
 auto destroyed=[&](Site s){
  for(const auto& e:f.events)if(s==e.site&&e.disrupted)return true;
  return false;
 };
 bool dark=destroyed({system,-1});
 Mat ship;ship.rotate(f.q);
 Mat camera=ship;
 if(!c.cockpit){
  camera.rotate(c.yaw*57.2958,0,1,0);camera.rotate(-c.pitch*57.2958,1,0,0);
  camera.translate(0,0,c.distance);camera.rotate(5.8,1,0,0);
 }else camera.translate(0,2.1,-7.2);
 if(c.close&&f.training){
  Mat view;V point=f.dock-f.p+V(0,0,.4);
  view.lookAt(point+V(4.5,1.2,1.1),point,{0,1,0});camera=view.inverted();
 }
 V eye=camera.map(V());eyePosition=eye;float aspect=float(w)/h,fov=53+warp*19,half=tan(fov*pi/360);
 Mat projection;projection.perspective(fov,aspect,.075,6500);vp=projection*camera.inverted();
 Mat light;light.ortho(-10,10,-10,10,1,100);light.lookAt(sun*48,{},V(0,1,0));
 // One transform per exported component, shared between colour and shadow passes.
 struct Pose{float m[16];QVector4D offset;};
 static_assert(sizeof(Pose)==80);
 std::vector<Pose> poses(Hardware::specs.size());
 std::array<QVector4D,65*13> field{};
 for(int k=0;k<13;k++){
  auto& block=f.frame.volume.blocks[k];
  field[k*65]=QVector4D(block.origin,block.dx);
  for(int j=0;j<64;j++)field[k*65+1+j]=QVector4D(block.nodes[j].u,block.nodes[j].damage);
 }
 for(size_t i=0;i<poses.size();i++){
  auto& spec=Hardware::specs[i];auto& base=f.frame.parts[spec.owner];
  auto* item=f.frame.hardware.items.empty()?nullptr:&f.frame.hardware.items[i];
  Mat m;
  if(item&&item->loose){
   m.translate(item->x-f.p);m.rotate(item->rot);m.translate(-spec.center);m*=spec.mount;
   poses[i].offset=QVector4D(0,0,0,-1);
  }else{
   if(base.free){m.translate(base.x-f.p);m.rotate(base.rot);m.translate(-modules[spec.owner].offset);}
   else{m=ship;m.translate(base.flex);}
   poses[i].offset=QVector4D(item?item->x:V(),spec.owner);
  }
  memcpy(poses[i].m,m.constData(),64);
 }
 auto upload=[&](GLuint id,int slot,int size,const void* ptr){
  glBindBuffer(GL_SHADER_STORAGE_BUFFER,id);
  glBufferData(GL_SHADER_STORAGE_BUFFER,size,ptr,GL_STREAM_DRAW);
  glBindBufferBase(GL_SHADER_STORAGE_BUFFER,slot,id);
 };
 upload(partBuffer,2,poses.size()*sizeof(Pose),poses.data());
 upload(volumeBuffer,3,sizeof(field),field.data());
 auto objects=[&](Program& p){
  p.setUniformValue("partOffset",-1);
  if(!c.cockpit||&p==&depth){
   p.setUniformValue("partOffset",0);
   p.setUniformValue("onShell",1);
   draw(p,"ship",Mat());
   p.setUniformValue("onShell",2);Mat flange;flange.translate(0,0,-6.84);draw(p,"flange",flange);
   p.setUniformValue("onShell",0);
   float length=f.phase==Flight::Capture||f.phase==Flight::Locked?1.68-1.12*f.pull():1.68;
   Mat rod=flange;rod.scale(1,1,length/1.68);draw(p,"rod",rod);
   Mat head=flange;head.translate(0,0,-length);draw(p,"head",head);
   for(int i=0;i<8;i++){
    Mat arm=flange;arm.rotate(i*45,0,0,1);arm.translate(1.535,0,.285);
    float k=(f.phase==Flight::Capture||f.phase==Flight::Locked)?f.lock(i):0;
    arm.rotate(-60*(1-k),0,1,0);p.setUniformValue("partOffset",armCount*i);draw(p,"arm",arm);
   }
   p.setUniformValue("partOffset",-1);
  }
  if(f.training){
   p.setUniformValue("missingSectors",f.crash.missing[0]);
   Mat port;port.translate(V(12,5,-540)-f.p);draw(p,"port",port);
   p.setUniformValue("missingSectors",f.crash.missing[1]);
   port.rotate(time*.51,0,0,1);draw(p,"wheel",port);
   p.setUniformValue("missingSectors",0);
  }
  if(&p==&depth||f.training)return;
  bool incoming=jumping&&progress>.5;
  float fieldScale=jumping?std::max(0.f,1.f-std::min(progress,1.f-progress)*10.f):1.f;
  V origin=incoming?V():f.p;
  int i=0;
  for(auto& a:(incoming?f.inbound:f.rocks)){
   if(fieldScale<=0)break;
   V rel=(a.pos-origin)/fieldScale;i++;
   if(V::dotProduct(rel-eye,camera.mapVector({0,0,-1}))<-a.r*1.5)continue;
   Mat m;m.translate(rel);m.rotate(i*139+time*a.spin*30,1,2,.3);m.scale(a.r);draw(p,"rock",m);
  }
 };
 glEnable(GL_DEPTH_TEST);glDepthFunc(GL_LEQUAL);
 glBindFramebuffer(GL_FRAMEBUFFER,shadow);glViewport(0,0,2048,2048);glClear(GL_DEPTH_BUFFER_BIT);
 depth.bind();depth.setUniformValue("layer",gas.layer);depth.setUniformValue("vp",light);objects(depth);
 auto texture=[&](Program& p,const char* name,int i,GLuint id){
  glActiveTexture(GL_TEXTURE0+i);glBindTexture(GL_TEXTURE_2D,id);p.setUniformValue(name,i);
 };
 glBindFramebuffer(GL_FRAMEBUFFER,hdr);glViewport(0,0,w,h);glClear(GL_DEPTH_BUFFER_BIT);
 matter.bind();matter.setUniformValue("vp",vp);matter.setUniformValue("light",light);
 matter.setUniformValue("structural",int(structural));matter.setUniformValue("materials",int(materials));matter.setUniformValue("layer",gas.layer);matter.setUniformValue("inspect",int(inspect));
 matter.setUniformValue("sun",sun);matter.setUniformValue("eye",eye);matter.setUniformValue("warp",warp);
 matter.setUniformValue("engineA",ship.map(V(-3.06,0,7)));matter.setUniformValue("engineB",ship.map(V(3.06,0,7)));
 matter.setUniformValue("thrust",std::max(0.f,-f.drive.z()));
 matter.setUniformValue("heat",f.heat);matter.setUniformValue("time",time);
 matter.setUniformValue("planetDir",(f.center()-f.p).normalized());
 matter.setUniformValue("shipInv",ship.inverted());
 texture(matter,"hull",5,tex[4]);
 texture(matter,"panels",2,tex[2]);texture(matter,"rock",3,tex[3]);texture(matter,"shadow",4,shadowTex);
 // Local radiance at the exits also lights the hardware during short burns.
 std::array<QVector4D,16> lights;
 for(int i=0;i<16;i++){
  const auto& j=f.plant.jets[i];
  lights[i]=QVector4D(j.exit()+j.axis*(j.size*.6f),j.type==propulsion::Main?0.f:j.pressure*j.size*j.size);
 }
 matter.setUniformValueArray("jets",lights.data(),16);
 objects(matter);gas.prepare();gas.debris(f,vp);
 glBindVertexArray(empty);scene.bind();
 scene.setUniformValue("front",camera.mapVector({0,0,-1}));scene.setUniformValue("side",camera.mapVector({aspect*half,0,0}));
 scene.setUniformValue("up",camera.mapVector({0,half,0}));scene.setUniformValue("sun",sun);
 disks={};
 std::array<QVector4D,6> info{},colors{},lightsByBody{};
 if(!dark)disks[0]=QVector4D(sun,float(std::min(1.,catalog()[system].radius/std::max(1.,relative.length()))));
 for(int i=0;i<Site{system,-1}.count();i++){
  Site body{system,i};if(destroyed(body))continue;int id=body.type();
  D3 rel=relative+body.orbit(f.time)-wide(eye);
  lightsByBody[i]=QVector4D(-body.orbit(f.time).dir(),0);
  float ratio=body.radius()/std::max(1.,rel.length());
  if(ratio<.00015f)continue;
  disks[i+1]=QVector4D(rel.dir(),std::min(1.f,ratio));
  info[i]=QVector4D(planets[id].kind,planets[id].kind==2||id==0,id,body.radius());
  QColor tint(planets[id].tint);
  if(system>=6||i>=2)tint=QColor::fromHsvF(std::fmod(std::max(0.,double(tint.hsvHueF()))+.42*sample01(system*41+i),1.),tint.hsvSaturationF(),tint.valueF());
  colors[i]=QVector4D(tint.redF(),tint.greenF(),tint.blueF(),1);
 }
 scene.setUniformValueArray("disks",disks.data(),7);
 scene.setUniformValueArray("planetLight",lightsByBody.data(),6);
 scene.setUniformValue("starDistance",float(relative.length()));
 scene.setUniformValueArray("bodyInfo",info.data(),6);
 scene.setUniformValueArray("bodyColor",colors.data(),6);
 scene.setUniformValue("starTint",catalog()[system].color);
 scene.setUniformValue("drift",f.p*.005f);
 scene.setUniformValue("dust",jumping?0.f:std::min(.28f,f.v.length()/60));
 scene.setUniformValue("time",time);scene.setUniformValue("warp",warp);
 texture(scene,"cloudMap",5,tex[5]);texture(scene,"jupiter",6,tex[6]);
 texture(scene,"stars",0,tex[0]);texture(scene,"earth",1,tex[1]);texture(scene,"rock",3,tex[3]);
 glDepthMask(GL_FALSE);glDrawArrays(GL_TRIANGLES,0,3);
 // Direction vectors use homogeneous w=0 so translation never affects projection.
 struct Point{QVector4D source;V color;};
 static_assert(sizeof(Point)==28);
 static std::vector<Point> list;
 list.clear();
 for(int i=0;i<int(catalog().size());i++){
  if((i==system&&disks[0].w()>.001f)||(!f.events.empty()&&destroyed({i,-1})))continue;
  const Star& entry=catalog()[i];
  D3 delta=entry.pos-observer;
  V direction=delta.dir();
  if(V::dotProduct(direction,camera.mapVector({0,0,-1}))<.5f)continue;
  float scale=clamp(float(33*ly/std::max(1.,delta.length())),.5f,2.f);
  list.push_back({QVector4D(direction,entry.light*scale),entry.color});
 }
 glEnable(GL_BLEND);glBlendFunc(GL_ONE,GL_ONE);glEnable(GL_PROGRAM_POINT_SIZE);
 stellar.bind();stellar.setUniformValue("vp",vp);stellar.setUniformValue("resolution",float(h)/850);
 stellar.setUniformValueArray("disks",disks.data(),7);
 glBindVertexArray(skyVao);glBindBuffer(GL_ARRAY_BUFFER,skyVbo);
 glBufferData(GL_ARRAY_BUFFER,list.size()*sizeof(Point),list.data(),GL_STREAM_DRAW);
 glDrawArrays(GL_POINTS,0,list.size());glDisable(GL_PROGRAM_POINT_SIZE);glDisable(GL_BLEND);
 glBindVertexArray(empty);
 if(!f.events.empty()){
  struct Debris {V rel,tint;float radius,hot,plasma,angle;};
  std::vector<Debris> pieces;
  for(auto& d:f.events)if(d.site.star==system){
   V center=((relative+d.site.orbit(f.time))*(1/d.R)).local();
   int index=0;
   for(auto& a:d.cloud){
    V delta=center+a.x;
    if(a.radius<delta.length()*.00025f)continue;
    pieces.push_back({delta,d.stellar?catalog()[system].color:V(.64,.42,.25),
      a.radius*(d.disrupted?(d.gas?1.48f:.58f):1.f),a.heat,float(d.gas),float(index++*137+d.age*31)});
   }
  }
  std::sort(pieces.begin(),pieces.end(),[](auto& a,auto& b){return a.rel.lengthSquared()>b.rel.lengthSquared();});
  fragments.bind();fragments.setUniformValue("vp",vp);fragments.setUniformValue("sun",sun);
  texture(fragments,"rock",3,tex[3]);
  for(auto& item:pieces){
   if(item.plasma)continue;
   Mat m;m.translate(item.rel);m.scale(item.radius);m.rotate(item.angle,1,.6,.4);
   fragments.setUniformValue("tint",item.tint);fragments.setUniformValue("heat",item.hot);
   draw(fragments,"rock",m);
  }
  glBindVertexArray(empty);
  plasma.bind();plasma.setUniformValue("vp",vp);
  plasma.setUniformValue("rightDir",camera.mapVector({1,0,0}));
  plasma.setUniformValue("upDir",camera.mapVector({0,1,0}));
  texture(plasma,"rock",3,tex[3]);
  glEnable(GL_BLEND);glBlendFunc(GL_ONE,GL_ONE);
  for(auto& item:pieces)if(item.plasma||item.hot>.31f){
   plasma.setUniformValue("origin",item.rel);
   plasma.setUniformValue("radius",item.radius*(item.plasma?1.f:2.4f));
   plasma.setUniformValue("heat",item.hot*(item.plasma?1.f:.54f));
   plasma.setUniformValue("angle",item.angle*.01745329f);
   plasma.setUniformValue("tint",item.tint);
   glDrawArrays(GL_TRIANGLES,0,6);
  }
  glDisable(GL_BLEND);
 }
 if(f.frame.hole>0&&f.frame.pressure>1){
  Mat cabin=ship;
  auto& pod=f.frame.parts[0];
  if(pod.free){cabin.setToIdentity();cabin.translate(pod.x-f.p);cabin.rotate(pod.rot);cabin.translate(-modules[0].offset);}
  mist.bind();mist.setUniformValue("vp",vp*cabin);mist.setUniformValue("axis",f.frame.vent);
  mist.setUniformValue("origin",modules[0].offset+f.frame.vent*1.99f);
  mist.setUniformValue("time",time);mist.setUniformValue("power",std::min(1.f,f.frame.hole*110)*f.frame.pressure/101.f);
  glEnable(GL_BLEND);glBlendFunc(GL_ONE,GL_ONE);glEnable(GL_PROGRAM_POINT_SIZE);
  glDrawArrays(GL_POINTS,0,620);glDisable(GL_PROGRAM_POINT_SIZE);glDisable(GL_BLEND);
 }
 // Clip the ray integral at opaque surfaces, not at the back face of
 // the plume proxy. This keeps jets visible in front of their own hull.
 glBindFramebuffer(GL_DRAW_FRAMEBUFFER,resolved);
 glBlitFramebuffer(0,0,w,h,0,0,w,h,GL_DEPTH_BUFFER_BIT,GL_NEAREST);
 glBindFramebuffer(GL_DRAW_FRAMEBUFFER,hdr);
 glDisable(GL_DEPTH_TEST);glEnable(GL_BLEND);glBlendFunc(GL_ONE,GL_ONE);
 glEnable(GL_CULL_FACE);glCullFace(GL_FRONT);
 plume.bind();plume.setUniformValue("vp",vp);plume.setUniformValue("time",time);
 texture(plume,"solidDepth",7,depthMap);
 for(const auto& j:f.plant.jets){
  if(std::max(j.pressure,j.previous)<.00015f)continue;
  Mat m=ship;m.translate(j.exit());m.rotate(Q::rotationTo({0,0,1},j.axis));
  bool main=j.type==propulsion::Main;
  float radius=j.size*.87f;
  float length=main?16.f:j.type==propulsion::Reverse?10.f:6.7f;
  float spread=main?.235f:j.type==propulsion::Reverse?.33f:.42f;
  float extent=radius+spread*length;
  m.scale(extent,extent,length);
  plume.setUniformValue("dimensions",V(extent,extent,length));
  plume.setUniformValue("seed",j.mount.x()*21+j.mount.z()*4+j.axis.y()*12);
  plume.setUniformValue("mainDrive",float(main));
  plume.setUniformValue("radius",radius);plume.setUniformValue("spread",spread);
  plume.setUniformValue("velocity",j.exhaustSpeed);
  plume.setUniformValue("previous",j.previous);
  plume.setUniformValue("model",m);plume.setUniformValue("origin",m.inverted().map(eye));
  plume.setUniformValue("power",j.pressure*(inspect?.12f:1.f));glDrawArrays(GL_TRIANGLES,0,36);
 }
 glDisable(GL_CULL_FACE);glEnable(GL_DEPTH_TEST);gas.draw(vp*ship,inspect);
 glCullFace(GL_BACK);glDisable(GL_CULL_FACE);glDisable(GL_BLEND);glDisable(GL_DEPTH_TEST);glDepthMask(GL_TRUE);
 glBindFramebuffer(GL_DRAW_FRAMEBUFFER,resolved);
 glBlitFramebuffer(0,0,w,h,0,0,w,h,GL_COLOR_BUFFER_BIT,GL_NEAREST);
 glBindFramebuffer(GL_FRAMEBUFFER,target);post.bind();texture(post,"frame",0,frame);glGenerateMipmap(GL_TEXTURE_2D);
 texture(post,"depthMap",1,depthMap);
 post.setUniformValue("flash",c.flash);glDrawArrays(GL_TRIANGLES,0,3);glBindVertexArray(0);post.release();glActiveTexture(GL_TEXTURE0);
}

Site Render::pick(const Flight& f,float x,float y,float aspect)const{
 auto ray=vp.inverted().map(V(x,y,0))-eyePosition;ray.normalize();
 int system=f.visibleSystem();
 float best=.011f;
 Site found{-1,-1};
 for(int i=6;i>=0;i--){
  V d=disks[i].toVector3D();
  if(disks[i].w()>0&&V::dotProduct(ray,d)>0&&V::crossProduct(ray,d).length()<=disks[i].w())
   return {system,i-1};
 }
 D3 pos=f.position();
 for(int i=0;i<int(catalog().size());i++){
  if(i==system)continue;
  auto t=vp*QVector4D((catalog()[i].pos-pos).dir(),0);
  if(t.w()<=0)continue;
  float r=std::hypot((t.x()/t.w()-x)*aspect,t.y()/t.w()-y);
  if(r<best){best=r;found={i,-1};}
 }
 return found;
}
