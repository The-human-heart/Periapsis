#include "audio.hpp"
#include "render.hpp"
#include <QApplication>
#include <QOpenGLWidget>
#include <QPainter>
#include <QTimer>
#include <QElapsedTimer>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QSet>
#include <QDebug>
#include <QOpenGLFunctions>
const QColor ink(4,12,22,214),ice("#a6ecff"),amber("#ffb35f"),white("#f0f7ff"),muted("#adc2d4"),line(160,207,238,79);
QString num(double n,int k=1){return QString::number(n,'f',k);}
int key(int k){
 QString ru="ЙЦУКЕНГШЩЗХЪФЫВАПРОЛДЖЭЯЧСМИТЬБЮ",en="QWERTYUIOP[]ASDFGHJKL;'ZXCVBNM,.";
 int i=k<65536?ru.indexOf(QChar(k).toUpper()):-1;return i<0?k:en[i].unicode();
}
class Game:public QOpenGLWidget{
 Render gpu;
 Audio audio;
 Flight f;
 Camera camera;
 QTimer timer;
 QElapsedTimer clock;
 QSet<int> held;
 bool monitor=false,previousNav=false,lab=false;
 Camera prior;
 bool nav=true,paused=false,help=false,clean=false,stats=false,drag=false,qa=false;
 int sector=0,frames=0;
 double debt=0,fps=0,interval=0;
 QPointF last,mouse;
 struct Hit{QRectF r;int action;};
 std::vector<Hit> hits;
 float scale()const{return std::min(width()/1440.f,height()/850.f);}
 QPointF logical(QPointF p)const{return p/scale();}
 void initializeGL()override{gpu.init();clock.start();}
 void advance(Input in={}){
  if(QOpenGLContext::currentContext()!=context())makeCurrent();
  for(auto& d:f.events)if(d.disrupted&&d.site.star==f.site.star&&!f.training)gpu.gas.hydro(d,Flight::dt*.34f);
  f.tick(in,[this](const Flight& state){return gpu.gas.step(state);});
 }
 void tick(){
  double delta=clock.nsecsElapsed()*1e-9;clock.restart();
  if(paused||qa){audio.update(0,0,0);return;}
  auto axis=[&](int a,int b){return int(held.contains(a))-int(held.contains(b));};
  Input in{V(axis('D','A'),axis('R','F'),axis('S','W')),V(axis(Qt::Key_Up,Qt::Key_Down),axis(Qt::Key_Left,Qt::Key_Right),axis('Q','E')),held.contains(Qt::Key_Space)};
  if(held.contains(Qt::Key_Shift)){in.thrust*=.17;in.turn*=.24;}
  // Bound catch-up work on slow GPUs, keeping the simulation step fixed.
  debt+=std::min(delta*(gpu.structural?.2:1.),4*Flight::dt);
  while(debt>=Flight::dt){
   auto was=f.phase;advance(in);debt-=Flight::dt;
   if(was!=f.phase){
    lab=false;

    if(f.phase==Flight::Warp||was==Flight::Warp||f.phase==Flight::Capture||f.phase==Flight::Locked)
      audio.update(0,0,0,.92);
    if(was==Flight::Warp){sector=f.here/4;held.clear();nav=f.direct;}
    if(f.phase==Flight::Capture){camera.cockpit=false;camera.close=true;}
   }
   camera.flash=std::max(0.f,camera.flash-.012f);
  }
  if(QOpenGLContext::currentContext()==context())doneCurrent();
  audio.update(f.plant.peak,f.phase==Flight::Charge?f.elapsed/1.8:0,f.phase==Flight::Warp);
  interval+=delta;
  if(interval>=1.){fps=frames/interval;frames=0;interval=0;}
  update();
 }
 void reset(bool station,bool near=false){
  gpu.structural=false;gpu.materials=false;gpu.inspect=false;gpu.gas.reset();monitor=false;f.reset(station,near);camera={};camera.close=near;nav=!station;sector=f.here/4;
  lab=paused=help=clean=false;held.clear();debt=0;clock.restart();
 }
 void action(int k){
  if(k==Qt::Key_F9&&!f.training&&f.phase==Flight::Free&&!paused){
   lab=!lab;held.clear();nav=false;clean=false;return;
  }
  if(lab&&!paused&&f.phase==Flight::Free){
   if(k==Qt::Key_Escape){lab=false;return;}
   if(k>='1'&&k<='4'){
    if(k<='2'){
     if(!f.trigger(k=='2'))return;
     V d=f.q.conjugated().rotatedVector(f.events.back().axis);
     camera={};camera.yaw=std::atan2(-d.x(),-d.z());camera.pitch=-std::asin(clamp(d.y(),-1.f,1.f));
     camera.distance=38;
    }else{
     float speed=k=='3'?46:185;
     f.rocks.push_back({f.p+f.q.rotatedVector({k=='3'?1.7f:0.f,0,-speed*1.35f-16}),8,
                         f.v+f.q.rotatedVector({0,0,speed})});
     camera={};camera.yaw=k=='3'?-1.38:1.28;camera.pitch=.32;camera.distance=k=='3'?39:48;
    }
    monitor=gpu.inspect=false;gpu.materials=0;lab=false;return;
   }
  }
  if(k==Qt::Key_F10){gpu.structural=!gpu.structural;nav=false;return;}
  if(k==Qt::Key_F4){audio.toggle();return;}
  if(k==Qt::Key_F11){isFullScreen()?showNormal():showFullScreen();return;}
  if(k==Qt::Key_F1){help=!help;paused=help;held.clear();return;}
  if(k==Qt::Key_Escape&&f.jumping()&&f.phase!=Flight::Warp&&!paused){f.cancel();nav=true;return;}
  if(k=='P'||k==Qt::Key_Escape){paused=!paused;help=false;held.clear();clock.restart();return;}
  if(k==Qt::Key_Backspace){reset(f.training);return;}
  if(paused)return;
  if(k==Qt::Key_F2){clean=!clean;return;}
  if(k==Qt::Key_F3){stats=!stats;return;}
  if(f.phase==Flight::Warp)return;
  if(k=='M'&&!f.training)nav=!nav;
  if(k=='C'){camera.cockpit=!camera.cockpit;camera.close=false;}
  if(k=='G'&&f.training){camera.close=!camera.close;camera.cockpit=false;}
  if(k==Qt::Key_F7||k==Qt::Key_F8){
   if(!gpu.inspect)action(Qt::Key_F6);
   int view=k==Qt::Key_F8?2:1;
   gpu.materials=gpu.materials==view?0:view;
   return;
  }
  if(k==Qt::Key_F6||k==Qt::Key_F5){
   gpu.materials=false;
   bool gasView=k==Qt::Key_F6;
   if((gasView&&monitor)||(!gasView&&gpu.inspect)){
    monitor=false;gpu.inspect=false;nav=previousNav;camera=prior;
   }
   if(gasView){
    gpu.inspect=!gpu.inspect;
    if(gpu.inspect){previousNav=nav;nav=false;prior=camera;camera={};camera.yaw=1.94;camera.pitch=.46;camera.distance=16;}
    else{nav=previousNav;camera=prior;}
    return;
   }
   monitor=!monitor;
   if(monitor){previousNav=nav;nav=false;prior=camera;camera={};camera.yaw=2.08;camera.pitch=.66;camera.distance=19;}
   else{nav=previousNav;camera=prior;}
  }
  if(k==Qt::Key_Tab&&!f.training&&f.phase==Flight::Free){
   f.choose({f.site.star,f.site.body<0?0:-1});nav=true;return;
  }
  if(k==Qt::Key_Home){monitor=false;gpu.inspect=false;gpu.materials=0;camera={};}
  if(k=='X'&&f.phase==Flight::Free)f.aim({0,0,-1});
  if(k=='T')reset(!f.training);
  if(k=='L'&&f.training)reset(true,true);
  if(k=='J'){
   if(f.training&&f.phase==Flight::Free){f.automatic=!f.automatic;f.steering=false;}
   else if(f.jumping()){f.cancel();nav=true;}
   else if(f.jump()){monitor=false;gpu.inspect=false;gpu.materials=0;held.clear();nav=false;camera={};camera.yaw=0;camera.pitch=.18f;camera.distance=31;}
  }
  if(k==900&&f.phase==Flight::Free){f.cancel();f.braking=true;}
  if(f.phase!=Flight::Free)return;
  if(k==1300){f.direct=false;sector=f.here/4;nav=true;return;}
  if(k>=1200&&k<=1206){f.choose({f.destination.star,k-1201});return;}
  if(k>=1000&&k<1112)f.direct=false;
  if(k>=1000&&k<1003){sector=k-1000;f.target=4*sector+(4*sector==f.here);}
  if(k>=1100&&k<1112)f.target=k-1100;
 }
 void keyPressEvent(QKeyEvent*e)override{if(!e->isAutoRepeat()){int k=key(e->key());action(k);if(!paused)held.insert(k);update();}}
 void keyReleaseEvent(QKeyEvent*e)override{if(!e->isAutoRepeat())held.remove(key(e->key()));}
 void focusOutEvent(QFocusEvent*)override{held.clear();drag=false;if(!qa){paused=true;update();}}
 void mousePressEvent(QMouseEvent*e)override{
  last=logical(e->position());
  for(auto b:hits)if(b.r.contains(last)){action(b.action);update();return;}
  if(e->button()==Qt::RightButton&&!paused&&!f.training&&f.phase==Flight::Free){
   auto pt=e->position();
   Site found=gpu.pick(f,pt.x()/width()*2-1,1-pt.y()/height()*2,float(width())/height());
   if(found.star>=0){f.choose(found);nav=true;update();}
   return;
  }
  drag=true;
 }
 void mouseReleaseEvent(QMouseEvent*)override{drag=false;}
 void mouseMoveEvent(QMouseEvent*e)override{
  mouse=logical(e->position());bool over=false;for(auto b:hits)over|=b.r.contains(mouse);
  setCursor(over?Qt::PointingHandCursor:Qt::ArrowCursor);
  if(drag){auto d=mouse-last;camera.yaw-=d.x()*.005;camera.pitch=clamp(float(camera.pitch+d.y()*.005),-1.48f,1.48f);last=mouse;}
  update();
 }
 void wheelEvent(QWheelEvent*e)override{camera.distance=clamp(camera.distance*float(exp(-e->angleDelta().y()*.001)),11.f,115.f);update();}
 void mouseDoubleClickEvent(QMouseEvent*e)override{
  if(!paused&&f.phase==Flight::Free&&!f.training){
   auto pt=e->position();V ray(pt.x()/width()*2-1,1-pt.y()/height()*2,0);
   Mat inv=gpu.vp.inverted();f.aim(inv.map(ray)-inv.map(ray-V(0,0,1)));camera.yaw=0;camera.pitch=.1;
  }
 }
 QString range(Site s){
  if(s==f.site&&!f.jumping())return "Вы здесь";
  double d=(s.position(f.time)-f.position()).length();
  if(d>ly*.001)return num(d/ly,3)+" св. лет";
  if(d>1.e9)return num(d/1.e9,2)+" млн км";
  return num(d/1000.,0)+" км";
 }
 QString distance(int i){return range(original(i));}
 void paintGL()override{
  frames++;
  gpu.paint(f,camera,width()*devicePixelRatioF(),height()*devicePixelRatioF(),defaultFramebufferObject());
  hits.clear();if(clean&&!paused)return;
  QPainter p(this);p.setRenderHint(QPainter::Antialiasing);p.scale(scale(),scale());
  const int w=width()/scale(),h=height()/scale(),cx=w/2;
  auto txt=[&](QRect r,QString s,int size,QColor col=white,int align=Qt::AlignLeft,bool mono=false){
   QFont font(mono?"DejaVu Sans Mono":"DejaVu Sans");font.setPixelSize(size);
   if(!mono)font.setWeight(QFont::DemiBold);
   p.setFont(font);p.setPen(col);p.drawText(r,align|Qt::AlignVCenter,s);
  };
  auto box=[&](QRect r,QColor bg,QColor edge=line){
   p.setPen(edge);p.setBrush(bg);p.drawRoundedRect(r,4,4);
  };
  auto btn=[&](QRect r,QString name,int k,bool active=false){
   hits.push_back({r,k});box(r,active?amber:r.contains(mouse.toPoint())?QColor("#325066"):ink,active?amber:line);
   txt(r,name,15,active?QColor("#07101c"):white,Qt::AlignCenter);
  };
  QLinearGradient g(0,0,0,h);g.setColorAt(0,QColor(1,6,14,192));g.setColorAt(.19,Qt::transparent);g.setColorAt(.71,Qt::transparent);g.setColorAt(1,QColor(1,6,14,206));p.fillRect(0,0,w,h,g);
  p.setPen(QPen(amber,4));p.setBrush(Qt::NoBrush);
  p.drawPolyline(QPolygonF{{36,66},{56,36},{76,66},{56,56},{36,66}});
  p.drawPolyline(QPolygonF{{36,76},{56,66},{76,76}});
  txt({94,29,235,48},"П Е Р И Ц Е Н Т Р",22);
  p.fillRect(327,32,1,44,line);
  txt({351,25,400,29},f.training?"Узел А-01":f.phase==Flight::Warp?"Перелёт":f.site.name(),20);
  txt({352,55,460,24},(f.phase==Flight::Warp?f.destination:f.site).system().toUpper()+"   /   "+QString::number((f.phase==Flight::Warp?f.destination:f.site).count())+" ПЛАНЕТ",14,ice);
  btn({w-522,33,150,42},audio.active?"Звук вкл   F4":"Звук выкл   F4",Qt::Key_F4);
  btn({w-360,33,178,42},"Управление   F1",Qt::Key_F1);
  btn({w-172,33,134,42},"Пауза   P",'P');
  if(!f.training&&f.direct&&(f.phase==Flight::Free||f.jumping())){
   auto goal=f.destination;
   if(goal!=f.site){
    auto pt=gpu.vp*QVector4D((goal.position(f.time)-f.position()).dir(),0);
    if(pt.w()>0){
     QPointF mark(cx*(1+pt.x()/pt.w()),h*.5*(1-pt.y()/pt.w()));
     p.setBrush(Qt::NoBrush);p.setPen(QPen(amber,1.5));p.drawEllipse(mark,13,13);
     txt({int(mark.x()+19),int(mark.y()-12),190,24},goal.name(),14,amber);
    }
   }
  }
  if(!f.training&&!f.jumping()&&nav&&f.direct){
   int x=w-373,y=122;
   Site goal=f.destination;
   box({x,y,335,492},QColor(4,13,24,227));p.fillRect(x,y,335,2,ice);
   txt({x+18,y+10,256,30},goal.system().toUpper()+"    /    "+QString::number(goal.count())+" ПЛАНЕТ",16,ice);
   btn({x+275,y+9,43,33},"M",'M');
   for(int i=-1;i<goal.count();i++){
    Site item{goal.star,i};int k=y+49+(i+1)*43;QRect r(x+14,k,307,42);
    hits.push_back({r,1201+i});
    if(goal==item||r.contains(mouse.toPoint())){p.fillRect(r,QColor(100,190,255,40));p.fillRect(x+14,k,2,42,ice);}
    QColor tint=i<0?amber:QColor(planets[item.type()].tint);
    QRadialGradient ball(x+33,k+16,20);ball.setColorAt(0,white);ball.setColorAt(.42,tint);ball.setColorAt(1,QColor("#060f19"));
    p.setBrush(ball);p.setPen(Qt::NoPen);p.drawEllipse(QPointF(x+38,k+21),11,11);
    txt({x+58,k,125,42},i<0?"Звезда":item.name(),14,item==f.site?ice:white);
    txt({x+173,k,138,42},range(item),13,muted,Qt::AlignRight);
   }
   txt({x+18,y+354,300,30},goal.body<0?"Звезда   ·   "+goal.name():QString(planets[goal.type()].type)+"   ·   "+num(goal.radius()/1000,0)+" км",14,ice);
   btn({x+17,y+390,301,35},"Каталог маршрутов",1300);
   bool ready=goal!=f.site&&f.cool<=0;
   btn({x+17,y+433,301,43},ready?"Взять курс    J":goal==f.site?"Вы здесь":"Охлаждение",'J',ready);
  }else if(!f.training&&!f.jumping()&&nav){
   int x=w-373,y=122;
   box({x,y,335,492},QColor(4,13,24,222));p.fillRect(x,y,335,2,ice);
   txt({x+18,y+12,265,30},"НАВИГАЦИЯ",16,ice);
   btn({x+275,y+9,43,33},"M",'M');
   for(int i=0;i<3;i++){
    QRect r(x+15+i*102,y+52,101,39);hits.push_back({r,1000+i});
    if(i==sector||r.contains(mouse.toPoint()))p.fillRect(r,QColor(168,214,255,24));
    txt(r,galaxies[i],16,i==sector?amber:muted,Qt::AlignCenter);
    p.fillRect(r.x(),r.bottom(),101,2,i==sector?amber:line);
   }
   for(int j=0;j<4;j++){
    int i=sector*4+j,k=y+130+j*49+(j/2)*36;
    if(j%2==0)txt({x+22,k-31,270,29},"✦   "+QString(systems[i/2]).toUpper(),13,muted);
    QRect r(x+15,k,305,47);hits.push_back({r,1100+i});
    if(i==f.target||r.contains(mouse.toPoint())){p.fillRect(r,QColor(121,204,245,34));p.fillRect(r.x(),k,2,47,ice);}
    QRadialGradient ball(x+33,k+16,27);ball.setColorAt(0,white);ball.setColorAt(.37,QColor(planets[i].tint));ball.setColorAt(.95,QColor("#060f19"));
    p.setBrush(ball);p.setPen(Qt::NoPen);p.drawEllipse(QPointF(x+40,k+23),15,15);
    txt({x+66,k,116,47},planets[i].name,16);
    txt({x+167,k,142,47},distance(i),13,original(i)==f.site?QColor("#8cedc9"):muted,Qt::AlignRight);
   }
   p.fillRect(x+17,y+370,300,1,line);
   txt({x+20,y+375,310,28},QString(planets[f.target].name)+"   ·   "+planets[f.target].type,14);
   txt({x+20,y+402,304,23},QString(galaxies[f.target/4])+"   /   "+systems[f.target/2]+"    "+distance(f.target),13,muted);
   bool ready=f.cool<=0&&f.site!=original(f.target);
   QString jump=f.duration()==6?"Гиперпрыжок":f.duration()>4?"Прыжок":"Варп";
   btn({x+17,y+433,301,43},ready?jump+"    J":f.cool>0?"Охлаждение  "+num(f.cool)+" с":"На орбите",'J',ready);
  }else if(!f.training&&!f.jumping())btn({w-221,105,183,43},"Навигация    M",'M');
  if(!f.training&&f.phase==Flight::Free){
   if(nav)btn({w-356,621,301,36},"Моя система    Tab",Qt::Key_Tab);
   if(!gpu.gas.stats.warped&&!gpu.gas.stats.holes)txt({cx-320,84,640,25},"ПКМ по звезде или планете    ·    J  Перелёт    ·    Tab  Система",14,ice,Qt::AlignCenter);
  }
  if(gpu.structural){
   box({cx-275,h-184,550,39},ink);
   txt({cx-270,h-182,540,34},"F10    ×0,2     Красный — деформация     Жёлтый — отрыв",15,ice,Qt::AlignCenter);
  }
  if(f.phase==Flight::Free||f.ruptured){
   const auto& hit=f.crash;
   if(hit.section>=0||f.frame.hole>0){
    int x=gpu.inspect||monitor?w/2-146:36,top=gpu.inspect||monitor?h-358:h-386;
    box({x,top-52,292,191},ink);
    txt({x+14,top-49,270,24},"Детали   "+QString::number(f.frame.hardware.debris.size())+"   ·   Болты   "+QString::number(f.frame.hardware.bolts),14,ice);
    txt({x+14,top-25,270,24},"Пик пласт. деформации   "+num(f.frame.volume.peak*100,1)+" %",14,ice);
    txt({x+14,top+3,263,27},"Корпус   "+num(100*hit.integrity,0)+" %     Разбито   "+QString::number(hit.broken),14,amber);
    txt({x+14,top+30,263,26},hit.section<0?"Пробоина":QString(modules[hit.section].name)+(hit.gone[hit.section]?"   ·   Отрыв":"   "+num(100*(1-hit.wear[hit.section]),0)+" %"),14,white);
    txt({x+14,top+79,265,24},"Разрывов   "+QString::number(f.frame.broken)+"     Отделено   "+QString::number(f.frame.separated),14);
    txt({x+14,top+106,265,24},"Кабина    "+num(f.frame.pressure,1)+" кПа"+(f.frame.hole>0?"    ·    Утечка":""),14,f.frame.hole>0?amber:ice);
    p.fillRect(x+14,top+68,262,6,line);p.fillRect(x+14,top+68,int(262*hit.integrity),6,amber);
   }
  }
  int y=h-188;
  box({36,y,292,154},ink);p.fillRect(36,y,3,154,ice);
  txt({55,y+9,240,26},f.phase==Flight::Warp?"ПЕРЕХОД":"СКОРОСТЬ",14,muted);
  txt({53,y+32,270,51},f.phase==Flight::Warp?num(100*f.elapsed/f.duration(),0)+" %":num(f.v.length(),f.training?2:1)+" м/с",32,white,Qt::AlignLeft,true);
  for(int j=0;j<36;j++)p.fillRect(56+j*7,y+87,5,6,j<f.plant.peak*36?amber:line);
  txt({55,y+97,256,26},f.braking||held.contains(Qt::Key_Space)?"Торможение":f.plant.peak>.01?"Пик ДУ  "+num(f.plant.peak*100,0)+" %":"Инерция",15,ice);
  txt({55,y+121,268,24},f.phase==Flight::Warp?range(f.destination):f.training?"До узла   "+num(f.gap().length(),2)+" м":"Высота   "+num((f.center()-f.p).length()/1000-f.site.radius()/1000,0)+" км",14,muted);
  if(f.jumping()){
   box({cx-217,h-194,434,86},ink);
   QString stage=f.phase==Flight::Align?"Наведение":f.phase==Flight::Charge?"Зарядка":"Перелёт";
   txt({cx-209,h-189,418,44},stage+"   /   "+f.destination.name(),20,ice,Qt::AlignCenter);
   float pct=f.phase==Flight::Warp?f.elapsed/f.duration():f.phase==Flight::Charge?f.elapsed/1.8:0;
   p.fillRect(cx-190,h-139,380,3,line);p.fillRect(cx-190,h-139,380*pct,3,amber);
   txt({cx-195,h-134,390,23},f.phase==Flight::Warp?range(f.destination):"Esc   Отменить",13,muted,Qt::AlignCenter);
  }else{
   btn({cx-260,h-110,145,45},"Камера   C",'C');
   btn({cx-104,h-110,208,45},f.training?"Свободный полёт   T":"Стыковка   T",'T');
   btn({cx+115,h-110,145,45},"Торможение",900);
   txt({cx-360,h-56,720,33},"W S   Тяга       A D   Сдвиг       R F   Высота       Стрелки   Поворот       Q E   Крен",14,muted,Qt::AlignCenter);
  }
  if(f.training){
   if(f.phase==Flight::Free)btn({w-303,109,265,43},f.automatic?"Ручной режим   J":"Автостыковка   J",'J',f.automatic);
   btn({w-303,160,265,43},"Финальный подход   L",'L');
   btn({w-303,211,265,43},"Камера стыка   G",'G');
   auto gap=f.gap();
   QString status=f.phase==Flight::Locked?"Стыковка завершена":f.phase==Flight::Capture?"Стягивание  ·  Замки "+QString::number(f.locks())+" / 8":"Смещение  "+num(std::hypot(gap.x(),gap.y()),2)+" м";
   txt({cx-246,106,492,50},status,19,ice,Qt::AlignCenter);
   auto t=gpu.vp.map(f.dock-f.p);
   if(!camera.close&&std::abs(t.x())<1&&std::abs(t.y())<1&&t.z()<1){
    p.setBrush(Qt::NoBrush);p.setPen(QPen(amber,2));p.drawEllipse(QPointF(cx*(1+t.x()),h*.5*(1-t.y())),13,13);
   }
  }
  if(gpu.inspect){
   auto& g=gpu.gas;
   auto& a=g.stats;
   int t=115;
   box({36,t,292,418},ink);p.fillRect(36,t,292,2,ice);
   if(gpu.materials==2){
    txt({51,t+9,265,24},"НАПРЯЖЕНИЯ    /    F8",15,ice);
    QLinearGradient scale(51,0,311,0);
    scale.setColorAt(0,QColor("#184789"));scale.setColorAt(.4,QColor("#31d3f0"));
    scale.setColorAt(.75,QColor("#ffb83b"));scale.setColorAt(1,QColor("#ff3919"));
    p.fillRect(51,t+34,260,3,scale);
    txt({51,t+39,265,23},"Пик по Мизесу    "+num(a.peakStress)+" МПа",14,white);
    txt({51,t+65,265,22},"Текучесть    "+QString::number(a.yielded)+" ячеек",14,amber);
    txt({51,t+91,265,22},"Расплав    "+num(a.peakSpeed,2)+" м/с",14,ice);
    txt({51,t+117,265,22},"Перенос    "+num(a.flowMg*.001,2)+" г за шаг",14,ice);
    txt({51,t+143,265,22},"Обломков вблизи    "+QString::number(a.fragments),14);
    txt({51,t+169,265,22},"Ударов обломков    "+QString::number(g.totalHits),14,amber);
   }else if(gpu.materials){
    txt({51,t+9,265,24},"МАТЕРИАЛЫ    /    F7",15,ice);
    txt({51,t+44,265,24},"●  Алюминиевые панели",14,QColor("#72c2ff"));
    txt({51,t+73,265,24},"●  Стальной каркас",14,QColor("#c1c6d1"));
    txt({51,t+102,265,24},"●  Медные магистрали",14,QColor("#ff965b"));
    txt({51,t+131,265,24},"●  Никелевый сплав сопел",14,QColor("#8ffcab"));
    txt({51,t+168,265,24},"F7    Вернуться к нагреву",14,muted);
   }else{
   txt({51,t+9,265,24},"ГАЗ   /   F6      "+num(g.interval*1000,1)+" мс",15,ice);
   txt({51,t+40,265,22},"●   Из сопел",14,ice);
   txt({51,t+63,265,22},"●   После удара о корпус",14,amber);
   txt({51,t+92,265,22},"Частиц в потоке    "+QString::number(a.active),14);
   txt({51,t+117,265,22},"Столкновений в газе    "+QString::number(a.pairs),14);
   txt({51,t+142,265,22},"Ударов о корпус    "+QString::number(a.hits),14);
   txt({51,t+169,265,26},"Тепло за шаг    "+num(a.loss*.001,2)+" кДж",14,amber);
   }
   p.fillRect(51,t+201,260,1,line);
   txt({51,t+210,265,24},"Пик обшивки    "+num(20+a.peak)+" °C",15,amber);
   txt({51,t+240,265,24},"Сила ударов    "+num(f.contact.impulse.length()*.12,2)+" кН",14);
   txt({51,t+268,265,24},"Момент    "+num(f.contact.angular.length()*.12,2)+" кН·м",14);
   p.fillRect(51,t+298,260,1,line);
   txt({51,t+307,265,22},"Деформ.  "+QString::number(a.warped)+"    Расплав  "+QString::number(a.molten),14,a.molten?amber:white);
   txt({51,t+333,265,22},"Потеря массы    "+num(a.grams*.001,2)+" кг",14,a.holes?amber:white);
   txt({51,t+359,265,22},"Пробоины корпуса    "+num(a.core*.015625,3)+" м²",14,a.core?amber:white);
   btn({48,t+385,125,27},"Сплавы F7",Qt::Key_F7);
   btn({179,t+385,136,27},"Нагрузка F8",Qt::Key_F8);
  }
  if(monitor){
   const auto& plant=f.plant;
   int x=36,y=128;
   box({x,y,292,342},ink);p.fillRect(x,y,292,2,ice);
   txt({x+15,y+9,260,30},"ДАВЛЕНИЕ, %    /    F5",15,ice);
   txt({x+14,y+42,265,24},"                   ЛЕВ.    ПРАВ.",13,muted,Qt::AlignLeft,true);
   const char* labels[]={"Маршевое","Тормозное","Нос   ·   вбок","Нос   ·   вниз","Нос   ·   вверх","Корма · вбок","Корма · вниз","Корма · вверх"};
   for(int i=0;i<8;i++){
    int row=y+69+i*28;
    txt({x+14,row,131,24},labels[i],14);
    for(int k=0;k<2;k++){
     auto& j=plant.jets[i+k*8];
     int left=x+149+68*k;
     p.fillRect(left,row+2,59,19,QColor("#203342"));
     p.fillRect(left,row+2,int(j.pressure*59),19,QColor("#227187"));
     if(j.marker>.004)p.fillRect(left+int(j.marker*56),row+21,3,3,amber);
     txt({left,row,59,23},j.pressure>.0005?num(j.pressure*100,1):"—",13,j.pressure>.0005?white:muted,Qt::AlignCenter,true);
    }
   }
   txt({x+14,y+300,262,32},"Расход   "+num(plant.flow,2)+" кг/с",16,amber);
  }else if(!f.training&&!f.jumping()){
   btn({36,h-237,151,39},"Двигатели   F5",Qt::Key_F5);
   btn({195,h-237,133,39},gpu.inspect?"Выйти   F6":"Газ   F6",Qt::Key_F6);
  }
  if(stats)txt({36,86,810,29},gpu.device+"   /   "+num(fps,0)+" FPS   /   CPU 120 Hz",14,ice);
  if(f.phase!=Flight::Lost&&(gpu.gas.stats.molten||gpu.gas.stats.holes||gpu.gas.stats.warped)){
   float left=std::min(f.plant.jets[0].capacity,f.plant.jets[1].capacity);
   float right=std::min(f.plant.jets[8].capacity,f.plant.jets[9].capacity);
   box({cx-225,105,450,62},ink);
   txt({cx-220,108,440,24},gpu.gas.stats.molten?"ПЛАВЛЕНИЕ ОБШИВКИ":gpu.gas.stats.holes?"ПРОБОИНА В ОБШИВКЕ":"ДЕФОРМАЦИЯ ОБШИВКИ",15,amber,Qt::AlignCenter);
   txt({cx-220,134,440,24},"Предел тяги   ·   Слева "+num(100*left,0)+" %     Справа "+num(100*right,0)+" %",14,white,Qt::AlignCenter);
  }
  if(!f.training&&f.phase==Flight::Free&&!nav&&!lab)
   btn({w-221,157,183,39},"Испытания    F9",Qt::Key_F9);
  if(!f.events.empty()&&!f.jumping()&&!lab){
   auto& e=f.events.back();
   if(e.site.star==f.site.star){
    box({36,126,292,132},ink);
    txt({50,136,260,25},e.stellar?"СТОЛКНОВЕНИЕ ЗВЁЗД":"СТОЛКНОВЕНИЕ ПЛАНЕТ",15,amber);
    txt({50,166,260,24},e.disrupted?"Частиц SPH    "+QString::number(e.cloud.size()):"Сближение",14);
    txt({50,194,260,24},"Плотность до  "+num(e.peakDensity*e.M/(e.R*e.R*e.R),0)+" кг/м³",14);
    txt({50,222,260,24},"Время модели    "+num(e.age*e.unit/60)+" мин",14,ice);
   }
  }
  if(f.frame.cabinLost&&!f.ruptured){
   box({cx-230,176,460,43},ink);
   txt({cx-225,180,450,34},"Разгерметизация   ·   Потеря управления",16,amber,Qt::AlignCenter);
  }
  if(!f.training&&nav&&f.phase==Flight::Free)btn({w-356,664,301,36},"Испытания    F9",Qt::Key_F9);
  if(lab){
   hits.clear();
   int t=h/2-184;box({cx-264,t,528,368},QColor(3,12,23,248),ice);
   txt({cx-240,t+15,480,34},"ИСПЫТАНИЯ    /    F9",19,ice,Qt::AlignCenter);
   txt({cx-240,t+53,480,25},"События изменят текущий полёт",15,amber,Qt::AlignCenter);
   QStringList rows={"1    Столкновение планет","2    Столкновение звёзд","3    Удар астероида   ·   46 м/с","4    Удар астероида   ·   185 м/с"};
   for(int i=0;i<4;i++){
    QRect row(cx-232,t+93+i*54,464,44);
    if((i==0&&(f.site.body<0||f.event(f.site)))||(i==1&&f.event({f.site.star,-1})))
     txt(row,rows[i]+"    ·    Недоступно",14,muted,Qt::AlignCenter);
    else btn(row,rows[i],'1'+i);
   }
   txt({cx-240,t+316,480,30},"Esc    Закрыть      ·      Backspace    Сброс полёта",14,muted,Qt::AlignCenter);
  }
  if(f.phase==Flight::Lost){
   box({cx-225,105,450,78},QColor(21,12,10,237),amber);
   txt({cx-220,113,440,29},f.ruptured?"РАЗРУШЕНИЕ КОРПУСА":"АВАРИЯ",18,amber,Qt::AlignCenter);
   txt({cx-220,145,440,26},"Backspace    /    Повторить полёт",15,white,Qt::AlignCenter);
  }
  if(paused){
   hits.clear();p.fillRect(0,0,w,h,QColor(0,6,14,162));
   int top=h/2-237;box({cx-340,top,680,474},ink);
   txt({cx-290,top+22,580,52},help?"Управление полётом":"Пауза",26,white,Qt::AlignCenter);
   QStringList rows={"W S  /  A D  /  R F     Тяга по трём осям","Стрелки и Q E     Поворот и крен    ·    Shift     Точно","ЛКМ     Обзор    ·    Двойной щелчок     Взять курс","Колесо     Масштаб    ·    Home     Сброс камеры","ПКМ   Цель     Tab   Система     M   Карта     J   Перелёт     Esc   Отмена","Пробел     Торможение    ·    Backspace     Перезапуск","F5–F8   Диагностика     F9   Удары     F10   Деформация ×0,2","T     Стыковка    ·    J     Автомат    ·    G     Стыковочный узел"};
   for(int i=0;i<rows.size();i++)txt({cx-297,top+83+37*i,603,34},rows[i],16,muted);
   btn({cx-140,top+400,280,48},"Продолжить    P",'P',true);
  }
 }
public:
 Game(bool test):qa(test){
  setWindowTitle("Periapsis   /   Перицентр");resize(1440,850);setMinimumSize(900,540);
  setFocusPolicy(Qt::StrongFocus);setMouseTracking(true);
  connect(&timer,&QTimer::timeout,this,[this]{tick();});timer.setTimerType(Qt::PreciseTimer);timer.start(8);
 }
 int fractureCheck(){
  QDir().mkpath("preview");
  auto snap=[&](QString tag){return grabFramebuffer().save("preview/"+tag+".png");};
  for(int mode=1;mode<=4;mode++){
   reset(false);action(Qt::Key_F9);
   if(mode==1&&!snap("lab"))return 81;
   action('0'+mode);
   float maxPressure=0;
   for(int i=0;i<(mode<3?470:213);i++){
    advance();
    if(mode<3)maxPressure=std::max(maxPressure,f.events.back().peakPressure);
    if(mode<3&&i==120&&!snap(mode==1?"planet-approach":"star-approach"))return 82;
    if(mode>=3&&i==179&&!snap(mode==3?"split":"wreck"))return 83;
   }
   if(mode<3){
    auto& e=f.events.back();
    for(auto& c:e.cloud)if(!(c.density>0&&c.u>=0&&std::isfinite(c.x.length()+c.v.length()+c.u)))return 91;
    qInfo()<<"Body"<<mode<<e.disrupted<<e.cloud.size()<<e.massSum()<<e.ratio<<e.peakDensity<<e.peakPressure<<(e.momentum()-e.initialMomentum).length();
    if(maxPressure<.5f||!e.disrupted||e.steps<100||e.peakPressure<=0||!std::isfinite(e.momentum().length())||(e.momentum()-e.initialMomentum).length()>.001||std::abs(e.massSum()-1.34)>.001||!snap(mode==1?"planet-break":"star-break"))return 84;
   }else{
    auto& hw=f.frame.hardware;
    double kg=f.hullMass+f.contact.lostMass+21.5f-f.frame.air;
    for(int k=0;k<13;k++)if(f.frame.parts[k].free)kg+=f.frame.remaining(k);
    for(int id:hw.debris){
     kg+=Hardware::specs[id].mass;
     if(!std::isfinite(hw.items[id].v.length()))return 89;
    }
    qInfo()<<"Mass residual kg"<<kg-propulsion::mass;
    if(std::abs(kg-propulsion::mass)>.1f)return 90;
    if(f.frame.hardware.bolts<1||f.frame.volume.peak<=0||!std::isfinite(f.frame.volume.peak))return 87;
    qInfo()<<"FEM"<<f.frame.volume.peak<<"released"<<f.frame.hardware.debris.size()<<"bolts"<<f.frame.hardware.bolts<<"hits"<<f.frame.hardware.contacts;
    qInfo()<<"Ship"<<mode<<f.frame.separated<<f.frame.pressure<<f.frame.contacts<<f.ruptured;
    if((mode==4)!=f.ruptured||!f.frame.contacts||!snap(mode==3?"leak":"wreckage")||!f.frame.separated||f.frame.pressure>=101.3)return 85;
    action(Qt::Key_F10);camera.distance=mode==3?23:34;
    if(!snap(mode==3?"strain":"hardware"))return 88;
   }
  }
  makeCurrent();return context()->functions()->glGetError()?86:0;
 }
 int voyageCheck(){
  QDir().mkpath("preview");
  auto snap=[&](QString tag){return grabFramebuffer().save("preview/"+tag+".png");};
  if(!snap("departure"))return 50;
  camera.yaw=-.55;camera.pitch=.1;grabFramebuffer();
  Site picked{-1,-1};
  for(int i=6;i<int(catalog().size());i++){
   auto pt=gpu.vp*QVector4D((catalog()[i].pos-f.position()).dir(),0);
   if(pt.w()<=0||std::abs(pt.x()/pt.w())>.31||pt.y()/pt.w()<.18||pt.y()/pt.w()>.6)continue;
   picked=gpu.pick(f,pt.x()/pt.w(),pt.y()/pt.w(),float(width())/height());
   if(picked.star==i)break;
  }
  if(picked.star<6)return 51;
  f.choose(picked);if(!snap("target"))return 52;
  action('J');
  for(int i=0;i<2000&&f.phase!=Flight::Warp;i++)advance();
  if(f.phase!=Flight::Warp)return 53;
  for(int i=0;i<1030;i++)advance();
  if(!snap("approach"))return 54;
  while(f.jumping())advance();
  if(f.site!=picked)return 55;
  nav=true;if(!snap("system"))return 56;
  for(int i=0;i<130;i++)advance();
  action(1201);action('J');
  for(int i=0;i<2000&&f.jumping();i++)advance();
  nav=true;
  if(f.site.star!=picked.star||f.site.body!=0||!snap("planet"))return 57;
  qInfo()<<"Reached"<<f.site.name()<<f.site.count()<<"planets";
  reset(false);nav=false;
  f.rocks={{{0,0,-15.58},8}};f.v={0,0,-26};
  for(int i=0;i<25;i++)advance();
  qInfo()<<"Collision"<<f.crash.integrity<<f.crash.broken<<f.rocks.size()<<gpu.gas.stats.warped;
  if(!snap("collision-rock")||f.crash.integrity>=1||!f.crash.broken||!gpu.gas.stats.warped)return 58;
  reset(true);f.p={172,5,-506};f.v={0,0,-53};camera.distance=100;
  for(int i=0;i<15;i++)advance();
  if(!f.crash.missing[1]||!snap("wheel-impact"))return 60;
  makeCurrent();return context()->functions()->glGetError()?59:0;
 }
 int check(){
  QDir().mkpath("preview");auto shot=[&](QString name){auto img=grabFramebuffer();return !img.isNull()&&img.save("preview/"+name+".png");};
  action(Qt::Key_F4);action(Qt::Key_F4);
  if(!shot("orbit"))return 1;
  makeCurrent();
  if(!gpu.gas.testDiffusion())return 25;
  // A stale active texture unit in the HUD pass used to smear all columns.
  auto image=grabFramebuffer();
  int changes=0;
  for(int x=image.width()/5;x<image.width()*3/5;x+=4)
   if(image.pixel(x,image.height()/2)!=image.pixel(x+4,image.height()/2))changes++;
  if(changes<20)return 13;
  clean=true;camera.yaw=1.03;camera.distance=12.8;camera.pitch=.32;
  if(!shot("hull"))return 9;
  for(int i=0;i<350;i++)advance({{0,0,-1},{}});
  camera.yaw=1.06;camera.pitch=.41;camera.distance=23;
  if(!shot("exhaust"))return 10;
  for(int i=0;i<60;i++)advance();
  camera.yaw=.36;camera.distance=12.9;
  if(!shot("cooling"))return 11;
  reset(false);action(Qt::Key_F5);
  f.v={0,0,-42};
  for(int i=0;i<32;i++)advance({{},{},true});
  if(!shot("braking"))return 14;
  action(Qt::Key_F6);
  if(!shot("gas"))return 20;
  auto g=gpu.gas.stats;
  qInfo()<<"GPU gas: emitted, alive, pairs, hits, J, bounce limit"<<g.emitted<<g.active<<g.pairs<<g.hits<<g.loss<<g.overflow;
  if(!g.active||!g.pairs||!g.hits||!g.loss||g.peak<=0||f.contact.impulse.isNull()||f.contact.angular.isNull())return 21;
  makeCurrent();
  QElapsedTimer plumeTime;plumeTime.start();
  for(int i=0;i<24;i++){
   advance({{},{},true});advance({{},{},true});
   gpu.paint(f,camera,width()*devicePixelRatioF(),height()*devicePixelRatioF(),defaultFramebufferObject());
  }
  context()->functions()->glFinish();
  qInfo()<<"GPU frames/s, gas braking"<<24000./plumeTime.elapsed();
  if(!shot("impact"))return 23;
  auto peak=gpu.gas.stats.peak;
  qInfo()<<"Peak C, force N, torque Nm"<<20+peak<<f.contact.impulse.length()/Flight::dt<<f.contact.angular.length()/Flight::dt;
  // Let the stabilizer cancel angular recoil and the valves close.
  for(int i=0;i<240;i++)advance();
  qInfo()<<"After settling"<<gpu.gas.stats.active<<f.omega<<f.plant.flow;
  grabFramebuffer();
  if(gpu.gas.stats.active||!f.contact.impulse.isNull()||!f.contact.angular.isNull())return 22;
  float hot=gpu.gas.stats.peak;
  for(int i=0;i<120;i++)advance();
  if(!(gpu.gas.stats.peak>0&&gpu.gas.stats.peak<hot)||!shot("thermal"))return 24;
  qInfo()<<"Cooling K above equilibrium"<<hot<<gpu.gas.stats.peak;
  action(Qt::Key_F7);
  if(!shot("materials"))return 26;
  action(Qt::Key_F7);
  bool melted=false,broken=false,flowing=false,hit=false;
  for(int i=0;i<1100&&f.phase!=Flight::Lost;i++){
   advance({{0,0,1},{}});
   auto a=gpu.gas.stats;
   if(a.balance!=0||!std::isfinite(a.peakStress))return 32;
   if(!flowing&&a.flowMg>0&&a.molten>=8){
    flowing=true;action(Qt::Key_F8);if(!shot("stress"))return 33;action(Qt::Key_F8);
   }
   if(!hit&&a.collisions){
    hit=true;action(Qt::Key_F8);if(!shot("collision"))return 34;action(Qt::Key_F8);
   }
   if(!melted&&a.molten){melted=true;if(!shot("melting"))return 27;}
   if(!broken&&a.holes>=6){broken=true;if(!shot("breach"))return 28;}
   if(i%120==0)qInfo()<<"stress"<<i<<a.peakStress<<a.flowMg<<gpu.gas.totalHits<<a.peak<<a.molten<<a.holes<<a.core<<f.hullMass<<f.plant.jets[1].capacity<<f.plant.jets[9].capacity;
   if(broken&&a.holes>30&&camera.distance>12){
    camera.distance=11.8;camera.pitch=.32;camera.yaw=2.37;
    if(!shot("damage"))return 30;
   }
  }
  qInfo()<<"Final hull"<<gpu.gas.stats.core<<f.hullMass<<f.ruptured<<f.plant.jets[1].capacity<<f.plant.jets[9].capacity;
  if(!flowing||!melted||!broken||f.hullMass>=propulsion::mass||f.plant.jets[1].capacity>=1)return 29;
  qInfo()<<"Total debris contacts"<<gpu.gas.totalHits;
  if(f.ruptured&&!shot("rupture"))return 31;
  reset(false);action(Qt::Key_F5);
  for(int i=0;i<20;i++)advance({{},{1,0,0}});
  if(gpu.gas.totalHits||!shot("pitch")||!gpu.gas.stats.active||gpu.gas.stats.holes||f.hullMass!=propulsion::mass||f.ruptured)return 15;
  clean=true;if(!shot("maneuver"))return 19;clean=false;
  for(int i=0;i<10;i++)advance();
  if(!shot("counter"))return 16;
  reset(false);action(Qt::Key_F5);
  for(int i=0;i<19;i++)advance({{},{0,1,0}});
  if(!shot("yaw"))return 17;
  reset(false);action(Qt::Key_F5);
  for(int i=0;i<19;i++)advance({{},{0,0,1}});
  if(!shot("roll"))return 18;
  reset(false);makeCurrent();QElapsedTimer testTime;testTime.start();
  for(int i=0;i<60;i++){
   camera.yaw+=.002;
   gpu.paint(f,camera,width()*devicePixelRatioF(),height()*devicePixelRatioF(),defaultFramebufferObject());
  }
  context()->functions()->glFinish();
  qInfo()<<"GPU frames/s, orbit"<<60000./testTime.elapsed()<<width()<<height();
  if(auto error=context()->functions()->glGetError()){qWarning()<<"GL error"<<error;return 8;}
  camera={};
  action(1001);action('J');
  for(int i=0;i<2000&&f.phase!=Flight::Warp;i++)advance();
  if(f.phase!=Flight::Warp)return 2;
  for(int i=0;i<300;i++)advance();
  if(!shot("warp"))return 3;
  while(f.jumping())advance();
  for(int i=0;i<100;i++)advance({{0,0,-1},{}});
  if(f.here!=4||!shot("burn"))return 4;
  f.reset();f.here=1;f.field();camera.yaw=.27;if(!shot("giant"))return 7;
  f.here=2;f.field();if(!shot("lava"))return 12;
  reset(true);if(!shot("station"))return 5;
  reset(true,true);for(int i=0;i<2700;i++)advance();
  if(!shot("locks")||f.locks()!=8)return 6;
  return 0;
 }
};
int main(int argc,char**argv){
 QSurfaceFormat fmt;fmt.setVersion(4,3);fmt.setProfile(QSurfaceFormat::CoreProfile);fmt.setDepthBufferSize(24);fmt.setSwapInterval(1);QSurfaceFormat::setDefaultFormat(fmt);
 QApplication app(argc,argv);QDir::setCurrent(QCoreApplication::applicationDirPath());
 bool voyage=app.arguments().contains("--voyage-test");
 bool fracture=app.arguments().contains("--fracture-test");
 bool qa=fracture||voyage||app.arguments().contains("--self-test");
 Game game(qa);game.show();
 if(qa)QTimer::singleShot(300,&game,[&]{app.exit(fracture?game.fractureCheck():voyage?game.voyageCheck():game.check());});
 return app.exec();
}
