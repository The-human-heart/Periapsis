#version 430 core
struct Ejection {vec4 origin; vec4 velocity;};
layout(std430,binding=7) readonly buffer Fragments {uint cursor;Ejection chips[];};
uniform mat4 vp;

uniform float time;
out vec3 tint;
const vec3 shape[4]=vec3[4](vec3(-1.,-.7,-.14),vec3(.8,-.4,.09),vec3(.4,.96,-.12),vec3(-.2,.3,.28));
const int tri[12]=int[12](0,1,2,0,3,1,1,3,2,2,3,0);
void main(){
 int group=gl_InstanceID;
 Ejection event=chips[group];
 float age=time-event.origin.w;
 if(event.velocity.w==0.||age<0.||age>2.5){gl_Position=vec4(2.,2.,2.,1.);tint=vec3(0);return;}
 float seed=float(gl_InstanceID)*37.13;
 vec3 axis=normalize(vec3(cos(seed),sin(seed*.71),cos(seed*1.72)));
 float angle=seed+age*(9.+7.*sin(seed));
 vec3 a=shape[tri[gl_VertexID]];
 a=a*cos(angle)+cross(axis,a)*sin(angle)+axis*dot(axis,a)*(1.-cos(angle));
 vec3 offset=event.origin.xyz;
 gl_Position=vp*vec4(offset+a*(.036+.018*cos(seed)),1.);
 tint=vec3(.09,.065,.044)+vec3(3.1,.65,.08)*exp(-age*1.8)*(.74+.26*cos(seed));
}
