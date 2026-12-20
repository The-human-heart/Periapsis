#version 330 core
in vec3 N,P;
in vec2 uv;
out vec4 color;
uniform sampler2D rock;
uniform vec3 sun,tint;
uniform float heat;
void main(){
 vec3 n=normalize(N);
 float light=max(0.,dot(n,sun)),rim=pow(1.-abs(dot(n,normalize(P))),3.);
 float vein=texture(rock,uv*2.).r;
 float fissure=smoothstep(.33,.51,vein+.17*rim);
 vec3 stone=mix(vec3(.33,.27,.25),tint,.29)*(.1+light*1.35)*vein;
 vec3 fire=mix(vec3(1.,.165,.025),vec3(1.,.72,.24),fissure);
 vec3 ash=stone+fire*(.03+fissure*1.35+rim*.38)*heat*heat;
 color=vec4(ash,1.);
}
