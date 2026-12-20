#version 330 core
in vec3 power;
out vec4 color;
void main(){
 vec2 d=gl_PointCoord*2.-1.;
 float r=dot(d,d);
 color=vec4(power*(exp(-r*13.)+.055*exp(-r*3.)),1.);
}
