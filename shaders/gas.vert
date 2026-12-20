#version 430 core
struct Packet {vec4 p,v;uvec4 tag;};
layout(std430,binding=0) readonly buffer Gas {Packet gas[];};
uniform mat4 mvp;
uniform int inspect;
out vec3 flux;
void main(){
 Packet m=gas[gl_VertexID];
 if(m.p.w<=0.){gl_Position=vec4(2,2,2,1);gl_PointSize=1.;flux=vec3(0);return;}
 gl_Position=mvp*vec4(m.p.xyz,1.);
 bool scattered=m.v.w>.5;
 gl_PointSize=clamp((scattered?115.:74.)/max(.1,gl_Position.w),1.5,10.);
 flux=(scattered?vec3(5.,1.7,.28):vec3(.17,.83,1.35))*(inspect!=0?1.:.074)*smoothstep(0.,5.,m.p.w);
}
