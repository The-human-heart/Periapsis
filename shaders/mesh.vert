#version 430 core
layout(location=0)in vec3 pos;
layout(location=1)in vec3 normal;
layout(location=2)in vec2 uv0;
layout(location=3)in vec3 paint;
layout(location=4)in vec2 style;
layout(location=5)in int componentId;
struct Pose {mat4 frame;vec4 offset;};
layout(std430,binding=2) readonly buffer Hardware {Pose pose[];};
layout(std430,binding=3) readonly buffer Volume {vec4 field[];};
uniform int partOffset;
out float strainLevel;
vec3 displacement(int k,vec3 p){
 int start=k*65;
 vec4 root=field[start];
 if(root.w<=0.)return vec3(0);
 vec3 d=clamp((p-root.xyz)/root.w,vec3(0),vec3(2.99999));
 ivec3 cell=ivec3(d);
 int base=start+1+cell.x+4*cell.y+16*cell.z;
 vec3 t=fract(d);
 ivec3 axes=ivec3(0,1,2);
 if(t[axes.x]<t[axes.y])axes.xy=axes.yx;
 if(t[axes.y]<t[axes.z])axes.yz=axes.zy;
 if(t[axes.x]<t[axes.y])axes.xy=axes.yx;
 vec4 sampleU=vec4(0);
 float prior=1.;
 for(int i=0;i<3;i++){
  int k=axes[i];
  sampleU+=(prior-t[k])*field[base];
  prior=t[k];base+=1<<(2*k);
 }
 sampleU+=prior*field[base];
 strainLevel=sampleU.w;
 vec3 u=sampleU.xyz;
 return u;
}
uniform mat4 vp,model,light;
uniform int onShell,layer;
struct Cell {float temp[2];int joules;uint solid;float melt[2];float damage[2];uint node;int fx,fy,fz;};
struct Node {vec4 u[2];vec4 flow,history,normal;int stock,delta,heat,impact;};
layout(std430,binding=6) readonly buffer List {Node nodes[];};
layout(std430,binding=4) readonly buffer Surface {Cell wall[];};
out vec3 P,N,B,S,rest;
out vec2 UV,M;
void main(){
 rest=pos+vec3(0,0,onShell==2?-6.84:0.);
 vec3 shift=vec3(0);
 if(onShell!=0){
  ivec3 cell=clamp(ivec3(floor(rest*8.))+ivec3(48,32,64),ivec3(0),ivec3(95,63,127));
  int h=cell.x+96*(cell.y+64*cell.z);
  uint mat=wall[h].solid;
  if(mat!=0u){
   float alpha=vec4(23.,12.,17.,13.)[mat-1u]*1.e-6;
   float strain=alpha*wall[h].temp[layer];
   float buckle=wall[h].damage[layer];
   vec3 radial=vec3(rest.xy,0.);
   if(abs(rest.x)>2.24)radial.x-=sign(rest.x)*3.06;
   float wave=sin(10.*rest.z+3.*rest.x)*cos(8.*rest.y+2.*rest.x);
   shift=nodes[wall[h].node].u[0].xyz+radial*strain*.35+radial/max(.1,length(radial))*(.095*wave-.055)*buckle;
  }
 }
 strainLevel=-2.;
 mat4 transform=model;
 vec3 local=pos+shift;
 if(partOffset>=0){
  Pose body=pose[componentId+partOffset];
  strainLevel=-1.;transform=body.frame;
  if(body.offset.w>=0.){
   strainLevel=0.;vec3 anchor=(model*vec4(pos,1)).xyz;
   transform=body.frame*model;
   local=pos+inverse(mat3(model))*(shift+body.offset.xyz+displacement(int(body.offset.w),anchor));
  }
 }
 vec4 p=transform*vec4(local,1.);
 P=p.xyz;N=normalize(mat3(transform)*normal);B=paint;UV=vec2(uv0.x,1.-uv0.y);M=style;
 S=(light*p).xyz*.5+.5;
 gl_Position=vp*p;
}
