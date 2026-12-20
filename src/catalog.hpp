#pragma once
#include <vector>
#include <QString>
// Galactic positions in metres. Convert to float only after rebasing.
struct D3 {
 double x=0,y=0,z=0;
 D3 operator+(D3 b)const{return {x+b.x,y+b.y,z+b.z};}
 D3 operator-(D3 b)const{return {x-b.x,y-b.y,z-b.z};}
 D3 operator*(double s)const{return {x*s,y*s,z*s};}
 double length()const{return std::sqrt(x*x+y*y+z*z);}
 V local()const{return V(x,y,z);}
 V dir()const{return (*this*(1./std::max(1.,length()))).local();}
};
inline D3 wide(V p){return {p.x(),p.y(),p.z()};}
constexpr double ly=9.46073047258e15;
inline unsigned scramble(unsigned x){
 x^=x>>16;x*=0x7feb352du;x^=x>>15;x*=0x846ca68bu;return x^(x>>16);
}
inline double sample01(unsigned i){return scramble(i)/4294967296.;}
struct Star {D3 pos;float light;V color;double radius;};
inline const std::vector<Star>& catalog(){
 static const auto data=[]{
  std::vector<Star> stars;
  for(unsigned i=0;i<32000;i++){
   double a=6.283185307*sample01(7*i+1),y=2*sample01(7*i+2)-1,r=std::sqrt(1-y*y);
   double distance=i?ly*(1.7+62*std::cbrt(sample01(7*i+3))):0.;
   float temp=sample01(7*i+4);
   V tint=temp<.5f?V(1,.51+temp*.94,.25+temp*1.5):V(1.38-.81*temp,1.22-.50*temp,1);
   stars.push_back({D3{r*cos(a),y,r*sin(a)}*distance,float(.22+2.7*pow(sample01(7*i+5),4)),tint,3.8e8+6.e8*temp});
  }
  return stars;
 }();
 return data;
}
struct Site {
 int star=0,body=0; // -1 is the stellar approach
 bool operator==(const Site&)const=default;
 int count()const{return 3+int(scramble(star+701)%4);}
 int type()const{return body<0?0:star<6&&body<2?star*2+body:int(scramble(star*31+body+355)%12);}
 double radius()const{return body<0?catalog()[star].radius:planets[type()].r*1000.*(star<6&&body<2?1.:.74+.54*sample01(star*31+body+258));}
 QString system()const{return star<6?QString(systems[star]):QString("PS-%1").arg(star,5,10,QChar('0'));}
 QString name()const{return body<0?system():star<6&&body<2?QString(planets[type()].name):system()+" "+QChar('b'+body);}
 D3 orbit(double time)const{
  if(body<0)return {};
  double R=catalog()[star].radius;
  double a=R*(3.25+2.25*body+.48*sample01(23*star+body+44));
  double angle=sample01(star*19+body+97)*6.283185307+time*std::sqrt(1.327e20/(a*a*a));
  double tilt=.41*std::sin(star*1.43)+.11*std::cos(body*2.7);
  return D3{cos(angle),sin(angle)*sin(tilt),sin(angle)*cos(tilt)}*a;
 }
 D3 position(double time)const{return catalog()[star].pos+orbit(time);}
};
inline Site original(int i){return {i/2,i%2};}
