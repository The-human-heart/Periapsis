#pragma once
#include "flight.hpp"
#include <vector>

// Thin sheet embedded in a 12.5 cm grid. Only cells intersecting a
// triangle participate. Separating-axis tests reject empty space.
struct Shell {
 struct Cell {float temperature[2]{};int joules=0;unsigned solid=0;float melt[2]{},damage[2]{};unsigned node=0;int force[3]{};};
 static constexpr int count=96*64*128;
 std::vector<Cell> field=std::vector<Cell>(count);
 struct Node {
  float displacement[8]{},flow[4]{},history[4]{},normal[4]{};
  int stock=0,delta=0,heat=0,impact=0;
 };
 std::vector<Node> occupied;
 void add(V a,V b,V c,unsigned material){
  V offset(48,32,64);
  a=a*8+offset;b=b*8+offset;c=c*8+offset;
  int lo[3],hi[3],dim[]={96,64,128};
  for(int i=0;i<3;i++){
   lo[i]=std::max(0,int(std::floor(std::min({a[i],b[i],c[i]})-.0001f)));
   hi[i]=std::min(dim[i]-1,int(std::floor(std::max({a[i],b[i],c[i]})+.0001f)));
  }
  V axes[10]={V::crossProduct(b-a,c-a)};
  int n=1;
  for(auto edge:{b-a,c-b,a-c})for(int i=0;i<3;i++){
   V unit;unit[i]=1;axes[n++]=V::crossProduct(edge,unit);
  }
  for(int z=lo[2];z<=hi[2];z++)for(int y=lo[1];y<=hi[1];y++)for(int x=lo[0];x<=hi[0];x++){
   int h=x+96*(y+64*z);
   if(field[h].solid)continue;
   V mid(x+.5,y+.5,z+.5);
   bool hit=true;
   for(auto axis:axes){
    float r=.5001f*(std::abs(axis.x())+std::abs(axis.y())+std::abs(axis.z()));
    float p=V::dotProduct(a-mid,axis),q=V::dotProduct(b-mid,axis),s=V::dotProduct(c-mid,axis);
    if(std::min({p,q,s})>r||std::max({p,q,s})<-r){hit=false;break;}
   }
   if(hit){
    field[h].solid=material;field[h].node=occupied.size();
    V n=axes[0].normalized();
    Node entry;entry.normal[0]=n.x();entry.normal[1]=n.y();entry.normal[2]=n.z();entry.normal[3]=h;
    occupied.push_back(entry);
   }
  }
 }
};
