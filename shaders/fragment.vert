#version 330 core
layout(location=0)in vec3 pos;
layout(location=1)in vec3 normal;
layout(location=2)in vec2 uv0;
uniform mat4 vp,model;
out vec3 N,P;
out vec2 uv;
void main(){
 vec4 p=model*vec4(pos,1.);
 N=normalize(mat3(model)*normal);P=p.xyz;uv=uv0;
 gl_Position=vp*vec4(p.xyz,0.);
 gl_Position.z=gl_Position.w;
}
