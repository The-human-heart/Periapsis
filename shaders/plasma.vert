#version 330 core
uniform mat4 vp;
uniform vec3 origin,rightDir,upDir;
uniform float radius;
out vec2 uv;
void main(){
 const vec2 quad[6]=vec2[](vec2(-1,-1),vec2(1,-1),vec2(1,1),vec2(-1,-1),vec2(1,1),vec2(-1,1));
 uv=quad[gl_VertexID];
 gl_Position=vp*vec4(origin+radius*(uv.x*rightDir+uv.y*upDir),0.);
 gl_Position.z=gl_Position.w;
}
