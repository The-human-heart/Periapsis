#version 430 core
in vec3 flux;
out vec4 color;
void main(){
 vec2 d=gl_PointCoord*2.-1.;
 float w=max(0.,1.-dot(d,d));
 color=vec4(flux*w*w,1.);
}
