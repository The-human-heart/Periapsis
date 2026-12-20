#version 330 core
in float opacity;
out vec4 color;
void main(){
 vec2 d=gl_PointCoord*2.-1.;
 color=vec4(vec3(.63,.85,1.)*opacity*exp(-dot(d,d)*4.),1.);
}
