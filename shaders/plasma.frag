#version 330 core
uniform sampler2D rock;
uniform float angle,heat;
uniform vec3 tint;
in vec2 uv;
out vec4 color;
void main(){
 float c=cos(angle),s=sin(angle);
 vec2 p=mat2(c,s,-s,c)*uv;
 float r=length(p);
 vec2 flow=p*(.37+.14*r)+vec2(.5,.4);
 float noise=texture(rock,flow).r+.45*texture(rock,flow*3.).g;
 float gas=max(0.,1.-r*r)*smoothstep(.2,.82,noise+.25*(1.-r));
 vec3 fire=mix(vec3(1.,.092,.014),tint,heat*gas*gas);
 color=vec4(fire*(.21*gas*gas+.31*exp(-19.*r*r)*gas)*heat,0.);
}
