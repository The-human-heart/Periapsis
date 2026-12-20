#version 430 core
struct Cell {float temp[2];int joules;uint solid;float melt[2];float damage[2];uint node;int fx,fy,fz;};
struct Node {vec4 u[2];vec4 flow,history,normal;int stock,delta,heat,impact;};
layout(std430,binding=6) readonly buffer List {Node nodes[];};
layout(std430,binding=4) readonly buffer Surface {Cell wall[];};
uniform int layer,inspect,onShell,materials;
in vec3 rest;
in vec3 P,N,B,S;
in vec2 UV,M;
uniform sampler2D panels,rock,hull;
uniform sampler2DShadow shadow;
uniform vec3 eye,sun,engineA,engineB,planetDir;
uniform mat4 shipInv;
uniform vec4 jets[16];
uniform float thrust,warp,heat,time;
out vec4 color;
vec3 perturb(vec3 n,float h,float strength){
 vec3 a=dFdx(P),b=dFdy(P);
 vec3 r=cross(b,n),s=cross(n,a);
 float det=dot(a,r);
 return normalize(max(abs(det),1e-10)*n-strength*sign(det)*(dFdx(h)*r+dFdy(h)*s));
}
float visibility(float nl){
 if(any(greaterThan(abs(S-.5),vec3(.499))))return 1.;
 float sum=0.;
 for(int i=0;i<12;i++){
  float a=float(i)*2.39996;
  vec2 d=vec2(cos(a),sin(a))*sqrt(float(i)+.5)*.51;
  sum+=texture(shadow,S+vec3(d/2048.,-.00018-.00062*(1.-nl)));
 }
 return sum/12.;
}
in float strainLevel;
uniform int structural;
uniform int missingSectors;
void main(){
 if(missingSectors!=0){
  int sector=int(floor((atan(rest.y,rest.x)+3.14159265)*3.819718634))%24;
  if((missingSectors&(1<<sector))!=0)discard;
 }
 vec3 n=normalize(N),v=normalize(eye-P),b=B;
 if(dot(n,v)<0.)n=-n;
 uint node=0u;
 float damage=0.,liquid=0.,scar=0.;
 uint material=0u;
 if(onShell!=0){
  ivec3 cell=clamp(ivec3(floor(rest*8.+.15*sin(rest.yzx*123.+sin(rest.zxy*56.)*3.)))+ivec3(48,32,64),ivec3(0),ivec3(95,63,127));
  int h=cell.x+96*(cell.y+64*cell.z);
  node=wall[h].node;damage=wall[h].damage[layer];liquid=wall[h].melt[layer];material=wall[h].solid;
  if(damage>=1.)discard;
  if(damage>.01){
   vec3 geo=normalize(cross(dFdx(P),dFdy(P)));
   n=normalize(mix(n,geo*sign(dot(geo,n)),min(.88,damage*2.)));
  }
 }
 if(structural!=0&&strainLevel> -1.5){
  vec3 level=mix(vec3(.045,.17,.29),vec3(.07,.87,.92),smoothstep(.0,.13,strainLevel));
  level=mix(level,vec3(1.,.12,.01),smoothstep(.13,.74,strainLevel));
  if(strainLevel<0.)level=vec3(1.7,.73,.11);
  color=vec4(level*(.28+.78*abs(dot(n,v)))+.08*B,1.);return;
 }
 if(M.y>1.5&&M.y<2.5){color=vec4(b*4.,1.);return;}
 vec3 pos=(shipInv*vec4(P,1.)).xyz;
 float rough=M.x,metal=.72;
 vec3 emissive=vec3(0.);
 if(M.y>.5&&M.y<1.5){
  // UV density follows the circumference of each plated cylinder.
  float radius=length(pos.xy);
  vec2 tile=UV*vec2(radius>2.3?2.:3.,1.);
  vec3 plate=texture(hull,tile).rgb;
  vec3 alloy=texture(panels,UV*vec2(4.,2.)).rgb;
  float wear=smoothstep(.22,.62,plate.g);
  b*=pow(plate,vec3(2.16))*(.67+.55*alloy.g)*vec3(.94,1.,1.07);
  rough=clamp(.65-.31*wear+.19*(1.-alloy.r),.25,.78);
  metal=mix(.72,.18,wear);
  n=perturb(n,plate.g+.19*alloy.r,.009);
 }else if(M.y>3.5){
  // Carbon liner and thermally discoloured metal, hotter towards the throat.
  bool mainBell=abs(abs(pos.x)-3.06)<1.17&&abs(pos.y)<1.16&&pos.z>4.;
  float t=clamp((pos.z-4.03)/2.46,0.,1.);
  float a=atan(pos.y,abs(pos.x)-3.06);
  float ribs=.5+.5*cos(a*84.);
  vec3 temper=mix(vec3(.026,.019,.017),vec3(.17,.133,.107),t);
  b=temper*(.74+.26*ribs)*(.7+.5*texture(rock,UV*vec2(5.,1.)).r);
  rough=.48;metal=.54;
  if(mainBell){
   float glow=pow(heat,1.7)*(.043+.957*pow(1.-t,1.9));
   emissive=vec3(.69,.067,.006)*glow*(.54+.46*ribs)
      +vec3(.38,.72,1.)*pow(1.-t,3.)*thrust*6.;
  }
 }else if(M.y>2.5){
  vec3 stone=texture(rock,UV).rgb;
  b*=pow(stone,vec3(2.1));rough=.95;metal=0.;
  n=perturb(n,stone.g,.62);
 }else{
  // Brushed metal and tool marks in object space, fixed to the ship during rolls.
  vec2 st=vec2(pos.x+.63*pos.z,pos.y+.21*pos.x);
  float grain=texture(rock,st*vec2(.73,3.8)).r;
  b*=.78+.49*grain;
  rough=clamp(rough+.19*(grain-.5),.19,.85);
  metal=B.r>.63&&B.g<.21?.2:.81;
  n=perturb(n,grain,.002);
 }
 if(damage>.01){
  vec2 uv=vec2(rest.x+.61*rest.y,rest.z-.36*rest.y);
  float grain=texture(rock,uv*1.6).r;
  scar=smoothstep(.04,.31,damage+.27*(grain-.5));
  b=mix(b,vec3(.034,.019,.014)*(.45+grain),scar);
  rough=mix(rough,.91,scar)*(1.-.78*liquid);
  n=perturb(n,grain,scar*.008);
 }
 float nl=max(dot(n,sun),0.),nv=clamp(dot(n,v),.001,1.);
 float vis=visibility(nl);
 vec3 H=normalize(v+sun);float nh=clamp(dot(n,H),0.,1.);
 float a2=pow(rough,4.);
 float D=a2/(3.14159*pow(nh*nh*(a2-1.)+1.,2.));
 float k=pow(1.+rough,2.)*.125;
 vec3 f0=mix(vec3(.044),b,metal);
 vec3 F=f0+(1.-f0)*pow(1.-clamp(dot(v,H),0.,1.),5.);
 vec3 spec=D*F/(4.*mix(nv,1.,k)*mix(nl,1.,k));
 vec3 diffuse=b*(1.-F)*(1.-metal)/3.14159;
 vec3 c=(diffuse+spec)*vec3(5.1,4.78,4.42)*nl*vis;
 vec3 R=reflect(-v,n);
 float bounce=smoothstep(-.4,.85,dot(n,planetDir));
 float disk=smoothstep(.88-rough*.36,.94,dot(R,planetDir));
 vec3 envF=f0+(max(vec3(1.-rough),f0)-f0)*pow(1.-nv,5.);
 c+=b*(.08+.28*bounce)*vec3(.54,.72,1.)*(1.-metal*.65);
 c+=envF*(vec3(.038,.063,.109)+disk*vec3(.28,.46,.74)+.11*max(0.,R.y));
 c+=pow(1.-nv,4.)*vec3(.04,.11,.21)*(.25+warp);
 for(int i=0;i<2;i++){
  vec3 off=(i==0?engineA:engineB)-P;
  c+=(vec3(.15,.43,1.)*thrust+vec3(.19,.035,.004)*heat)*max(0.,dot(n,normalize(off)))*1.3/(1.+dot(off,off));
 }
 if(dot(pos,pos)<92.){
  vec3 localN=mat3(shipInv)*n;
  for(int i=0;i<16;i++){
   if(jets[i].w<.000001)continue;
   vec3 light=jets[i].xyz-pos;
   float d2=dot(light,light);
   float radiance=jets[i].w/(.019+d2);
   c+=vec3(.69,.78,1.)*radiance*max(0.,dot(localN,normalize(light)))*1.6;
  }
 }
 if(onShell!=0){
  vec3 grid=rest*8.+vec3(47.5,31.5,63.5);
  ivec3 base=ivec3(floor(grid));
  if(all(greaterThanEqual(base,ivec3(0)))&&all(lessThan(base,ivec3(95,63,127)))){
   float temp=0.,weight=0.;
   for(int i=0;i<8;i++){
    ivec3 cell=base+ivec3(i&1,(i>>1)&1,(i>>2)&1);
    int h=cell.x+96*(cell.y+64*cell.z);
    vec3 w=1.-abs(grid-vec3(cell));
    float a=w.x*w.y*w.z*(wall[h].solid!=0u&&wall[h].damage[layer]<1.?1.:0.);
    temp+=wall[h].temp[layer]*a;weight+=a;
   }
   temp/=max(.0001,weight);
   if(materials==2&&material>0u){
    float ratio=nodes[node].history.x;
    vec3 tone=mix(vec3(.015,.074,.2),vec3(.035,.68,.88),smoothstep(.0,.45,ratio));
    tone=mix(tone,vec3(1.,.62,.03),smoothstep(.45,.95,ratio));
    tone=mix(tone,vec3(1.,.035,.006),smoothstep(.95,1.3,ratio));
    c=tone*(.42+.45*nl*vis+.25*nv);
   }else if(materials!=0&&material>0u){
    vec3 palette[4]=vec3[4](vec3(.26,.64,1.),vec3(.53,.57,.67),vec3(.98,.34,.075),vec3(.48,.95,.55));
    c=palette[material-1u]*(.22+.78*nl*vis+.25*nv)*(1.-scar*.6);
   }else if(inspect!=0){
    float t=log2(1.+max(0.,temp))/10.;
    vec3 ramp=mix(vec3(.64,.015,.008),vec3(1.,.32,.015),smoothstep(.32,.78,t));
    ramp=mix(ramp,vec3(1.,.92,.56),smoothstep(.78,1.1,t));
    c=mix(c,ramp*(.65+.35*min(1.,length(c))),smoothstep(.0,.44,t)*.86);
   }
   if(liquid>0.&&materials!=2){
    float striation=texture(rock,(vec2(rest.x+rest.y*.52,rest.z)-nodes[node].history.zw)*vec2(5.,1.4)).r;
    emissive+=vec3(2.6,.59,.046)*sqrt(liquid)*(.4+striation*1.45);
   }
   if(material>0u)emissive+=nodes[node].flow.w*vec3(3.2,1.25,.36);
   // Visible incandescence is separate from the false-colour overlay.
   if(materials!=2)emissive+=vec3(1.,.15,.03)*smoothstep(500.,1250.,temp)+vec3(1.,.8,.4)*smoothstep(1250.,2300.,temp);
  }
 }
 color=vec4(c+emissive+warp*b*vec3(.13,.21,.53),1.);
}
