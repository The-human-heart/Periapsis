#version 330 core
in vec3 local;
out vec4 color;
uniform vec3 origin,dimensions;
uniform float time,power,previous,seed,mainDrive,radius,spread,velocity;
uniform mat4 model,vp;
uniform sampler2D solidDepth;
void main(){
 vec3 ray=normalize(origin-local);
 vec3 bound=mix(vec3(-1.,-1.,0.),vec3(1.),step(vec3(0.),ray));
 vec3 farT=(bound-local)/(ray+vec3(1.e-9));
 float end=min(min(farT.x,farT.y),min(farT.z,length(origin-local)));
 float z=texelFetch(solidDepth,ivec2(gl_FragCoord.xy),0).r;
 vec4 clip=vp*model*vec4(local,1.);
 float depth=.075/(1.-z*(1.-.075/6500.));
 float start=max(0.,length(origin-local)*(1.-depth/clip.w));
 if(end<=start)discard;
 float ds=(end-start)/48.;
 float dl=length(dimensions*ray)*ds/radius;
 vec3 light=vec3(0.);
 for(int i=0;i<48;i++){
  vec3 p=(local+ray*(start+(float(i)+.5)*ds))*dimensions;
  float delay=length(p)/velocity;
  float pressure=mix(power,previous,clamp(delay*120.,0.,1.));
  // Divergent, optically thin free jet. At constant bulk velocity the
  // cross-sectional integral of number density stays proportional to flow.
  float width=radius+spread*p.z;
  float r2=dot(p.xy,p.xy)/(width*width);
  float area=radius*radius/(width*width);
  float density=pressure*area;
  float core=exp(-2.9*r2),skirt=exp(-1.32*r2);
  float expansion=p.z/radius;
  float hot=exp(-.51*expansion);
  float fade=1.-smoothstep(.72,1.,p.z/dimensions.z);
  float ripple=1.+.025*sin(127.*(time-delay)+seed);
  vec3 ion=mix(vec3(.48,.58,1.),vec3(.16,.41,1.),mainDrive);
  vec3 emission=vec3(1.,.90,.73)*hot*core*3.4+ion*skirt*(.53+.65*sqrt(area));
  light+=emission*(density*dl*fade*ripple);
 }
 color=vec4(light*mix(1.16,.85,mainDrive),1.);
}
