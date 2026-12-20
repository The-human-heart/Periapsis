#version 330 core
in vec2 uv;
out vec4 color;
uniform vec3 front,side,up,sun,starTint;
uniform vec4 disks[7],bodyInfo[6],bodyColor[6],planetLight[6];
uniform float starDistance;
vec3 hue;float kind,world,rings;
uniform sampler2D stars,earth,rock,cloudMap,jupiter;
uniform vec3 drift;
uniform float dust;
uniform float time,warp;
const float pi=3.14159265;
vec2 polar(vec3 n){return vec2(atan(n.z,n.x)/6.283185+.5,.5-asin(clamp(n.y,-1.,1.))/pi);}
float hash(vec2 p){vec3 a=fract(p.xyx*.1031);a+=dot(a,a.yzx+33.33);return fract((a.x+a.y)*a.z);}
float noise(vec2 p){
 vec2 i=floor(p),u=fract(p);u=u*u*(3.-2.*u);
 return mix(mix(hash(i),hash(i+vec2(1,0)),u.x),mix(hash(i+vec2(0,1)),hash(i+1.),u.x),u.y);
}
float bands(float r){
 float f=r-1.21;
 float d=.36+.14*sin(f*38.)+.08*sin(f*101.)+.33*noise(vec2(f*234.,12.))+.16*noise(vec2(f*870.,2.));
 d*=smoothstep(0.,.04,f)*(1.-smoothstep(.76,.87,f));
 d*=.07+.93*smoothstep(.017,.023,abs(f-.54));
 d*=.10+.90*smoothstep(.003,.005,abs(f-.265));
 return clamp(d,0.,1.);
}
// Two overlapping stereographic charts. Each fades out well before
// its antipode and never samples across an edge of the source image.
vec3 galaxy(vec3 n){
 float blend=smoothstep(-.24,.24,n.z);
 vec2 p=n.xy/max(.76,1.+n.z);
 vec2 q=mat2(-.96,.28,-.28,-.96)*n.xy/max(.76,1.-n.z);
 vec2 a=vec2(.692,.397)+vec2(.199,-.275)*p;
 vec2 b=vec2(.322,.695)+vec2(.213,-.221)*q;
 vec3 lightA=pow(textureLod(stars,a,3.3).rgb,vec3(2.2));
 vec3 lightB=pow(textureLod(stars,b,3.3).rgb,vec3(2.2));
 // Small-scale dust uses three bounded projections of the direction.
 // No wrapped atlas edges, even when looking straight up or down.
 vec3 w=n*n;w*=w;w/=dot(w,vec3(1));
 vec3 grain=vec3(texture(rock,.5+.48*n.yz).r,
                 texture(rock,.5+.48*n.zx).r,
                 texture(rock,.5+.48*n.xy).r);
 float filaments=dot(grain,w);
 vec3 nebula=mix(lightB*.73,lightA,blend);
 float latitude=dot(n,normalize(vec3(-.44,1.,.04)));
 float belt=exp(-abs(latitude)*6.5);
 return nebula*(.055+.23*belt)*(.38+2.55*filaments*filaments);
}
// Isotropic star images on a spherical slice through a jittered 3D lattice.
// The support of each source stays inside its cell, including at the axes.
vec3 points(vec3 ray,float scale,vec3 offset,float threshold,float pixel){
 vec3 p=ray*scale+offset;
 uvec3 k=uvec3(ivec3(floor(p)));
 uint seed=(k.x*1597334677u)^(k.y*3812015801u)^(k.z*2798796415u);
 seed^=seed>>16u;seed*=2246822519u;seed^=seed>>13u;seed*=3266489917u;seed^=seed>>16u;
 float lum=float(seed>>16u)/65536.;
 if(lum<threshold)return vec3(0);
 vec3 delta=fract(p)-.5-(vec3(uvec3(seed,seed>>5u,seed>>10u)&31u)/31.-.5)*.49;
 float depth=dot(delta,ray);
 vec3 tangent=delta-depth*ray;
 float mag=(lum-threshold)/(1.-threshold);
 float size=clamp(pixel*scale*(.56+.52*mag*mag),.016,.134);
 float r2=dot(tangent,tangent)/(size*size);
 float core=exp(-1.6*r2)+.052*exp(-.23*r2);
 float gate=1.-smoothstep(.15,.252,length(delta));
 float tint=float((seed>>13u)&7u)/7.;
 return mix(vec3(.48,.69,1.),vec3(1.,.79,.57),tint)*core*gate*(.21+3.1*pow(mag,5.));
}
vec3 sky(vec3 d){
 vec3 n=d;
 n.xz=mat2(.932327,.361615,-.361615,.932327)*d.xz;
 n.yz=mat2(.96,.28,-.28,.96)*n.yz;
 vec3 c=galaxy(n)*vec3(.69,.82,1.12);
 float rad=disks[0].w;
 float r=length(cross(d,sun))/max(.000001,rad);
 if(rad>0.&&dot(d,sun)>0.){
  float limb=sqrt(max(0.,1.-r*r));
  vec3 norm=(d-dot(d,sun)*sun)/max(rad,.000001)-limb*sun;
  float grain=textureLod(rock,norm.xy*.87+norm.z*.27+time*.0007,0.).r;
  float corona=exp(-abs(r-1.)*4.)*.52+.13/(r*r+.04);
  c+=starTint*(corona+(1.-smoothstep(.994,1.004,r))*(.67+1.35*limb)*(1.+grain*1.6));
 }
 return c;
}
float weather(vec2 st){
 vec2 a=st+vec2(time*.00040,.0);
 float cover=texture(cloudMap,a).r;
 float wisps=texture(cloudMap,st*vec2(4.,3.)-vec2(time*.00062,.05)).r;
 return clamp(cover*(.76+.39*wisps)+.25*wisps,0.,1.);
}
vec3 surface(vec3 n,vec3 d,vec3 axis,vec3 sun){
 float l=dot(n,sun),eye=max(.0,dot(n,-d));
 vec2 a=polar(n);a.x+=.16+.124*world+time*.00024;
 vec3 albedo;
 vec3 air=kind<.5?vec3(.11,.38,.95):hue;
 float spec=0.,cloud=0.;
 vec3 emit=vec3(0.);
 if(kind<.5){
  vec3 base=texture(earth,a).rgb;
  vec3 detail=texture(rock,a*vec2(20,10)).rgb;
  float ocean=smoothstep(.02,.23,base.b-base.r);
  albedo=pow(base,vec3(2.26))*(.51+.65*detail.r);
  albedo*=mix(vec3(1.),hue*1.6,.38);
  // Two intersections with the elevated weather layer: one on the view
  // ray, one towards the sun. Relative displacement gives cloud shadows.
  vec3 cp=normalize(n-d*(sqrt(eye*eye+.004)-eye));
  vec3 shadowPoint=normalize(n+sun*(sqrt(l*l+.004)-l));
  cloud=weather(polar(cp)+vec2(.13+world*.28,0.));
  float shade=weather(polar(shadowPoint)+vec2(.13+world*.28,0.));
  albedo*=1.-shade*.6;
  albedo=mix(albedo,vec3(.82,.88,.94)*(.66+.34*cloud),cloud);
  spec=pow(max(0.,dot(reflect(-sun,n),-d)),84.)*ocean*(1.-cloud);
  float night=smoothstep(.08,.38,-l)*(1.-ocean)*(1.-cloud);
  float towns=smoothstep(.56,.72,noise(a*vec2(260.,138.)));
  emit=vec3(1.,.51,.19)*night*towns*pow(hash(floor(a*vec2(5100.,2500.))),12.)*.72;
 }else if(kind<1.5){
  float t=texture(rock,a).r;
  float k=texture(rock,a*vec2(9,5)).g;
  vec2 slope=vec2(dFdx(t),dFdy(t));
  albedo=hue*(.033+1.48*t*t)*(.44+k);
  albedo*=clamp(1.+dot(slope,vec2(3.,-4.)),.38,1.55);
  if(world==2.){
   vec2 st=a*vec2(92.,46.);
   float ridge=abs(noise(st+noise(st*3.)*.52)-.5);
   float lava=(1.-smoothstep(.0,.049,ridge))*smoothstep(.37,.63,k);
   emit=vec3(2.,.19,.004)*(lava+smoothstep(.67,.84,k))*(.43+.75*t);
   albedo*=.33;
  }
  if(world==9.)albedo+=vec3(.31,.39,.45)*smoothstep(.31,.78,abs(n.y)+k*.25);
 }else{
  // Differential rotation, with small high altitude filaments.
  vec2 st=a+vec2(time*.00017*sin(n.y*24.)+.018*noise(a*vec2(12.,7.)),.004*sin(n.x*8.+world));
  vec3 atmosphere=texture(jupiter,st).rgb;
  float detail=texture(cloudMap,st*vec2(6.,4.)).g;
  float density=dot(atmosphere,vec3(.29,.57,.14));
  vec3 tint=mix(hue*.18,hue*.73+vec3(.45),density*density);
  albedo=mix(tint,atmosphere*atmosphere,world==1.?.8:.21)*(.91+.24*detail);
 }
 float rs=-dot(n,axis)/dot(sun,axis);
 float shadow=rs>0.?1.-.84*rings*bands(length(n+rs*sun)):1.;
 float daylight=smoothstep(-.12,.35,l);
 float haze=1.-exp(-.066/(eye+.047));
 vec3 light=albedo*(.013+1.62*max(l,0.)*shadow)+spec*1.6*shadow+emit;
 light=mix(light,air*(.014+.54*daylight),haze*.82);
 float limb=pow(1.-eye,6.);
 return light+air*limb*(.035+1.32*daylight)+vec3(1.,.41,.13)*exp(-l*l*105.)*haze*.44;
}
void main(){
 vec2 xy=uv*2.-1.;
 vec3 d=normalize(front+side*xy.x+up*xy.y);
 vec3 c=sky(d);
 vec3 axis=normalize(vec3(.28,.92,.21));
 float closest=(dot(d,sun)>0.&&length(cross(d,sun))<disks[0].w)?starDistance:1.e30;
 for(int i=0;i<6;i++){
  vec4 disk=disks[i+1];
  if(disk.w<=0.||dot(d,disk.xyz)<=0.)continue;
  vec3 rejection=cross(d,disk.xyz);
  if(dot(rejection,rejection)>5.*disk.w*disk.w)continue;
  kind=bodyInfo[i].x;rings=bodyInfo[i].y;world=bodyInfo[i].z;hue=bodyColor[i].rgb;
  vec3 planet=disk.xyz/disk.w;
  float b=dot(planet,d),h=1.-dot(rejection,rejection)/(disk.w*disk.w);
  float z=1.e20;
  if(h>0.){
   z=b-sqrt(h);
   if(z*bodyInfo[i].w<closest){
    closest=z*bodyInfo[i].w;
    c=surface(normalize(d*z-planet),d,axis,planetLight[i].xyz);
   }
  }else if(b*bodyInfo[i].w<closest){
   float illum=smoothstep(-.21,.57,dot(normalize(b*d-planet),planetLight[i].xyz));
   vec3 tint=kind<.5?vec3(.1,.42,1.):hue;
   c+=tint*(exp(h*133.)*1.22+exp(h*39.)*.15)*(.025+illum);
  }
  float t=dot(axis,planet)/dot(axis,d);
  if(rings>.5&&t>0.&&t<z&&t*bodyInfo[i].w<closest){
   vec3 p=d*t-planet;
   float shade=dot(p,planetLight[i].xyz)<0.?smoothstep(.97,1.03,length(cross(p,planetLight[i].xyz))):1.;
   float density=bands(length(p))*(.84+.16*noise(p.xz*36.));
   c=mix(c,mix(hue,vec3(.94,.82,.67),.53)*(.024+shade*.33)*density,density);
  }
 }
 if(dust>0.){
  // Translation changes nearby dust only. No longitude or pole basis.
  float px=sqrt(length(cross(dFdx(d),dFdy(d))));
  c+=dust*vec3(.27,.44,.63)*(
    points(d,32.,drift+vec3(9.4,2.1,4.7),.91,px)+
    points(d,56.,drift+vec3(5.3,1.7,3.8),.947,px));
 }
 if(warp>0.){
  vec2 p=xy*vec2(length(side)/length(up),1.);
  float r=max(length(p),.001),a=atan(p.y,p.x);
  float path=2.2/(.18+r)+time*5.;
  float n=noise(vec2(cos(a)*9.+path,sin(a)*8.+path*.3));
  float arc=sin(a*16.+n*3.+path)+sin(a*7.+path*.75);
  float lane=(a/pi*.5+.5)*848.;
  float speed=hash(vec2(mod(floor(lane),848.),22.));
  float streak=pow(1.-abs(fract(lane)-.5)*2.,9.)*smoothstep(.57,1.,speed)*pow(fract(path*.3+speed*27.),5.);
  vec3 plasma=mix(vec3(.054,.35,1.),vec3(.56,.10,1.),.44+.4*sin(a*3.+path*.54));
  vec3 light=plasma*(.03+.16*n+.056*arc+.4*pow(n,4.))+vec3(.37,.79,1.)*(streak*4.+.008/(r*r+.004));
  float ripple=pow(.5+.5*cos(path*6.+a*2.+n*1.6),16.);
  light+=plasma*.16*ripple+vec3(.006,.013,.047);
  c+=light*warp*.12;
 }
 color=vec4(max(c,vec3(0)),1.);
}
