#version 330 core
in vec2 uv;
uniform sampler2D frame,depthMap;
uniform float flash;
out vec4 color;
float depth(vec2 p){return .075/(1.-texture(depthMap,p).r*(1.-.075/6500.));}
float occlusion(){
 float z=depth(uv);
 if(z>160.)return 1.;
 vec2 px=1./vec2(textureSize(frame,0));
 float scale=clamp(.42/(px.y*z),4.,42.);
 float occ=0.;
 for(int i=0;i<8;i++){
  float angle=float(i)*2.39996;
  vec2 delta=vec2(cos(angle),sin(angle))*(.1+.112*float(i))*scale*px;
  float a=z-depth(uv+delta),b=z-depth(uv-delta);
  float radius=z*length(delta*vec2(px.y/px.x,1.));
  float x=a/sqrt(a*a+radius*radius),y=b/sqrt(b*b+radius*radius);
  occ+=max(0.,x+y-.095)*(1.-smoothstep(.18,1.,min(abs(a),abs(b))));
 }
 return clamp(1.-occ*.096,.37,1.);
}
void main(){
 vec3 c=textureLod(frame,uv,0.).rgb*occlusion();
 for(int k=2;k<7;k++){
  vec3 glow=textureLod(frame,uv,float(k)).rgb;
  c+=max(glow-.72,0.)*.065;
 }
 c+=vec3(.6,.81,1.)*flash*3.;
 c*=1.08-.57*dot(uv-.5,uv-.5);
 c=clamp(c*(2.51*c+.03)/(c*(2.43*c+.59)+.14),0.,1.);
 color=vec4(pow(c,vec3(1./2.2)),1.);
}
