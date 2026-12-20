#version 330 core
uniform mat4 vp,model;
out vec3 local;
void main(){
 const int ids[36]=int[36](0,2,1,1,2,3,4,5,6,6,5,7,0,1,4,4,1,5,2,6,3,3,6,7,0,4,2,2,4,6,1,3,5,5,3,7);
 int i=ids[gl_VertexID];
 local=vec3(float(i&1)*2.-1.,float((i>>1)&1)*2.-1.,float(i>>2));
 gl_Position=vp*model*vec4(local,1.);
}
