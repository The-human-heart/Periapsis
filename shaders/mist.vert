#version 330 core
uniform mat4 vp;
uniform vec3 origin,axis;
uniform float time,power;
out float opacity;
float h(float p){return fract(sin(p*141.713)*1347.371);}
void main(){
 float id=float(gl_VertexID)+1.;
 float age=fract(h(id)+time*(1.45+h(id+6.)));
 vec3 d=normalize(axis+.62*(vec3(h(id+49.),h(id+80.),h(id+384.))-.5));
 gl_Position=vp*vec4(origin+d*age*(5.+6.*h(id+371.)),1.);
 gl_PointSize=clamp((28.+260.*age)/max(.2,gl_Position.w),1.,40.);
 opacity=power*.09*(1.-age)*(1.-age);
}
