#version 330 core
layout(location=0)in vec4 source;
layout(location=1)in vec3 tint;
uniform mat4 vp;
uniform vec4 disks[7];
uniform float resolution;
out vec3 power;
void main(){
 gl_Position=vp*vec4(source.xyz,0.);
 gl_Position.z=gl_Position.w;
 for(int i=0;i<7;i++){
  vec4 disk=disks[i];
  if(disk.w>0.&&dot(source.xyz,disk.xyz)>0.&&length(cross(source.xyz,disk.xyz))<disk.w)
   gl_Position=vec4(2,2,2,1);
 }
 gl_PointSize=clamp((3.5+source.w*1.65)*resolution,3.,15.);
 power=tint*source.w;
}
