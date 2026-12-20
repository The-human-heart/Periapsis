#version 430 core
struct Cell {float temp[2];int joules;uint solid;float melt[2];float damage[2];uint node;int fx,fy,fz;};
layout(std430,binding=4) readonly buffer Surface {Cell wall[];};
uniform int layer,onShell;
in vec3 rest;
uniform int missingSectors;
void main(){
 if(missingSectors!=0){
  int sector=int(floor((atan(rest.y,rest.x)+3.14159265)*3.819718634))%24;
  if((missingSectors&(1<<sector))!=0)discard;
 }
 if(onShell==0)return;
 ivec3 c=clamp(ivec3(floor(rest*8.+.15*sin(rest.yzx*123.+sin(rest.zxy*56.)*3.)))+ivec3(48,32,64),ivec3(0),ivec3(95,63,127));
 if(wall[c.x+96*(c.y+64*c.z)].damage[layer]>=1.)discard;
}
