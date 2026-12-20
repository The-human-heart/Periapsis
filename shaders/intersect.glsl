uniform int missingParts;
uniform uint loose[64];
// Slab test skips entire subtrees on a miss. Leaf offsets index face triples.
float intersectHull(vec3 a,vec3 d,out vec3 normal){
 float nearest=1.00001;
 vec3 inv=1./mix(d,vec3(1.e-12),lessThan(abs(d),vec3(1.e-12)));
 int node=0,end=int(bounds[0].w);
 while(node<end){
  vec4 lo=bounds[node],hi=bounds[node+1];
  vec3 u=(lo.xyz-a-.00001)*inv,v=(hi.xyz-a+.00001)*inv;
  vec3 enter=min(u,v),leave=max(u,v);
  bool miss=max(max(enter.x,enter.y),max(0.,enter.z))>min(min(leave.x,leave.y),min(nearest,leave.z));
  node=miss&&hi.w==0.?int(lo.w):node+2;
  if(miss||hi.w==0.)continue;
  for(int k=int(hi.w)-1;k<int(lo.w);k+=3){
   if((missingParts&(1<<int(face[k].w)))!=0)continue;
   int piece=int(face[k+1].w);
   if((loose[piece>>5]&(1u<<(piece&31)))!=0u)continue;
   vec3 e=face[k+1].xyz,f=face[k+2].xyz,h=cross(d,f);
   float det=dot(e,h);
   if(abs(det)<1.e-10)continue;
   vec3 s=a-face[k].xyz;
   float u=dot(s,h)/det;
   if(u<0.||u>1.)continue;
   vec3 q=cross(s,e);
   float v=dot(d,q)/det,t=dot(f,q)/det;
   if(v>=0.&&u+v<=1.&&t>1.e-6&&t<nearest){
    ivec3 cell=clamp(ivec3(floor((a+t*d)*8.))+ivec3(48,32,64),ivec3(0),ivec3(95,63,127));
    if(wall[cell.x+96*(cell.y+64*cell.z)].damage[layer]>=1.)continue;
    nearest=t;normal=sign(det)*normalize(cross(e,f));
   }
  }
 }
 return nearest;
}
