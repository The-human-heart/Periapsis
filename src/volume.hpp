#pragma once
#include "impacts.hpp"
// Six linear tetrahedra per Cartesian cell. Local frame follows rigid section.
// Symmetric infinitesimal strain, J2 radial return, lumped node masses.
struct Volume {
 struct Node {V u,v,f,load;float lump=0,damage=0;};
 struct Tet {int id[4];V grad[4];V plastic[3];float hard=0;};
 struct Block{
  std::array<Node,64> nodes{};
  std::vector<Tet> elements;
  float dx=0,weight=0,volume=0,peak=0;
  V origin;
  void build(int k,float kg){
   dx=modules[k].radius*.8f;origin=modules[k].offset-V(1,1,1)*(dx*1.5f);
   volume=dx*dx*dx/6;weight=kg;
   // Kuhn subdivision. Shape gradients are exact for affine displacements.
   for(int z=0;z<3;z++)for(int y=0;y<3;y++)for(int x=0;x<3;x++){
    int p[]={0,1,2};
    do{
     Tet t{};t.id[0]=x+4*y+16*z;
     for(int j=0;j<3;j++){
      t.id[j+1]=t.id[j]+(1<<(2*p[j]));
      t.grad[j][p[j]]=-1/dx;t.grad[j+1][p[j]]=1/dx;
     }
     for(int id:t.id)nodes[id].lump+=kg/(162*4);
     elements.push_back(t);
    }while(std::next_permutation(p,p+3));
   }
  }
  template<class F> void sample(V x,F fn)const{
   V d=(x-origin)/dx;int base=0;
   for(int k=0;k<3;k++){
    d[k]=clamp(d[k],0.f,2.99999f);base+=int(d[k])<<(2*k);d[k]-=int(d[k]);
   }
   // Barycentric coordinates in the same Kuhn simplex as the solver.
   int axis[]={0,1,2};
   if(d[axis[0]]<d[axis[1]])std::swap(axis[0],axis[1]);
   if(d[axis[1]]<d[axis[2]])std::swap(axis[1],axis[2]);
   if(d[axis[0]]<d[axis[1]])std::swap(axis[0],axis[1]);
   float prior=1;
   for(int k:axis){fn(base,prior-d[k]);base+=1<<(2*k);prior=d[k];}
   fn(base,prior);
  }
  V at(V x)const{
   V u;sample(x,[&](int i,float w){u+=nodes[i].u*w;});return u;
  }
  void strike(V x,V dir,float energy){
   // Remove rigid translation: only the relative modes receive strain energy.
   std::array<float,64> w{};float inv=0;
   sample(x,[&](int i,float a){w[i]=a;});
   for(int i=0;i<64;i++){w[i]=w[i]/nodes[i].lump-1/weight;inv+=w[i]*w[i]*nodes[i].lump;}
   V J=dir.normalized()*std::sqrt(2*energy/std::max(inv,1.e-6f));
   for(int i=0;i<64;i++)nodes[i].v+=J*w[i];
  }
  void solve(float h){
   // Effective stiffness of a hollow truss homogenised over its envelope.
   float mu=weight/(162*volume)*1600,lambda=1.5f*mu;
   for(auto& t:elements){
    V grad[3]{},dev[3]{};
    for(int a=0;a<4;a++)for(int i=0;i<3;i++)grad[i]+=t.grad[a]*nodes[t.id[a]].u[i];
    float tr=grad[0][0]+grad[1][1]+grad[2][2],ss=0;
    for(int i=0;i<3;i++)for(int j=0;j<3;j++){
     float e=.5f*(grad[i][j]+grad[j][i])-t.plastic[i][j]-(i==j?tr/3:0);
     dev[i][j]=e;ss+=e*e;
    }
    float eq=std::sqrt(2.f/3*ss),yield=.014f+.04f*t.hard;
    float excess=std::max(0.f,eq-yield);
    if(excess>0){
     t.hard+=excess;
     for(int i=0;i<3;i++){V dp=dev[i]*(excess/eq);t.plastic[i]+=dp;dev[i]-=dp;}
    }
    float damage=clamp((t.hard-.03f)/.22f,0.f,.97f);
    peak=std::max(peak,t.hard);
    for(int i=0;i<3;i++){
     dev[i]*=2*mu;dev[i][i]+=(lambda+2*mu/3)*tr;
    }
    for(int a=0;a<4;a++){
     auto& n=nodes[t.id[a]];n.damage=std::max(n.damage,damage);
     for(int i=0;i<3;i++)n.f[i]-=V::dotProduct(dev[i],t.grad[a])*volume*(1-damage);
    }
   }
   for(auto& n:nodes){
    n.v=(n.v+(n.f+n.load)*(h/n.lump))*std::exp(-13*h);n.f={};
    n.u+=n.v*h;
    if(n.u.length()>.48f*dx){n.u=n.u.normalized()*(.48f*dx);n.v*=.4f;}
   }
  }
 };
 std::array<Block,13> blocks;
 int active=0;
 float peak=0;
 void impact(int k,float kg,V x,V dir,float joules){
  auto& b=blocks[k];
  if(!b.dx)b.build(k,kg);
  b.strike(x,dir,std::min(joules*.018f,kg*7.f));active=240;
 }
 // Remove the rigid acceleration of each mount from its nodal loading.
 void engines(const propulsion::Plant& plant,const float* mass){
  if(!active&&plant.peak<.0005f)return;
  for(auto& b:blocks)if(b.dx)for(auto& n:b.nodes)n.load={};
  if(plant.peak<.0005f)return;
  for(auto& jet:plant.jets)if(jet.mean>.0005f){
   int k=(jet.mount.x()>0)+(jet.mount.z()<0?4:8);
   auto& b=blocks[k];if(!b.dx)b.build(k,mass[k]);
   V force=-jet.axis*(jet.mean*jet.maxForce);
   // Only the differential thrust across the elastic envelope acts here.
   // The rigid frame carries the mean thrust and the rotational moment.
   for(int i=0;i<64;i++){
    V local=V(i%4-1.5f,(i/4)%4-1.5f,i/16-1.5f);
    auto& n=b.nodes[i];
    n.load+=force*(.045f*V::dotProduct(local,jet.axis)*n.lump/b.weight);
   }
   active=std::max(active,120);
  }
 }
 template<class Links> void step(float dt,Links& joints,const float* mass){
  if(!active)return;
  --active;
  for(int k=0;k<13;k++)if(!blocks[k].dx)blocks[k].build(k,mass[k]);
  for(int sub=0;sub<8;sub++){
   // Distribute equal and opposite joint tractions over the interface nodes.
   for(auto& j:joints)if(j.damage<1){
    V x=(modules[j.a].offset+modules[j.b].offset)*.5f;
    auto& a=blocks[j.a];auto& b=blocks[j.b];
    V gap=b.at(x)-a.at(x);
    float stiffness=2300.f/(1/a.weight+1/b.weight);
    V force=gap*(stiffness*(1-j.damage));
    a.sample(x,[&](int i,float w){a.nodes[i].f+=force*w;});
    b.sample(x,[&](int i,float w){b.nodes[i].f-=force*w;});
    if(gap.length()>.045f)j.damage+=dt*.125f*gap.lengthSquared()*16;
   }
   for(auto& b:blocks){
    b.solve(dt/8);
    peak=std::max(peak,b.peak);
   }
  }
 }
};
