// One-time asset export from the local Periapsis web scene. Not used by the game.
import fs from 'node:fs'
import {deflateSync} from 'node:zlib'
import {pathToFileURL} from 'node:url'
const dir=process.argv[2]||'../Periapsis/dist'
const T=await import(pathToFileURL(dir+'/three.module.min.mjs'))
const src=fs.readFileSync(dir+'/game.js','utf8')
function part(a,b){return src.slice(src.indexOf(a),src.indexOf(b,src.indexOf(a)+1))}
let scene=part('function add(parent','function glowMap')+part('const ship=group','function burn')+part('const port=group','function batch')+part('const socket=group','const taskLight')
const factory=new Function('T',`const V=T.Vector3,world=new T.Scene(),pi=Math.PI,tex=()=>new T.Texture(),glow=()=>({}),renderer={},station=new V(),dock=new V(0,0,55),nose=new V(0,0,-6.84);
let seed=2763;function rand(){seed=(1664525*seed+1013904223)>>>0;return seed/4294967296}
${scene}
// Service hardware: flanged pipe unions, paired feed loops, insulated lines,
// recessed radiators and turbine vanes around the original propulsion bells.
const ceramic=metal(0x918075,.72,.24), copper=metal(0xb77449,.32,.88)
const brushed=metal(0x95a3af,.27,.87), carbon=metal(0x171b22,.72,.06)
for(const e of engines){
 e.lining.userData.bell=true
 if(!e.main)continue
 const hub=e.e
 for(let j=0;j<20;j++){
  const z=.31+j*.087
  const rad=z<.65?.30+(z-.28)*.48:z<1.3?.48+(z-.65)*.385:.73+(z-1.3)*.23
  const band=mesh(hub,new T.TorusGeometry(rad+.014,.013,5,64),j%5?copper:brushed,0,0,z)
 }
 for(let i=0;i<32;i++){
  const g=radial(hub,i*pi/16,0,0)
  cyl(g,brushed,.936,0,2.139,.021,.027,.021,6)
  if(i%4)continue
  box(g,brushed,.918,0,1.63,.085,.12,.17).rotation.y=.24
  cyl(g,copper,.923,0,1.72,.05,.083,.05,12)
  pipe(g,brushed,[[.9,0,-.32],[1.08,0,.03],[1.06,0,.52],[.79,0,.85]],.033)
 }
 cyl(hub,carbon,0,0,.1,.286,.06)
 for(let i=0;i<12;i++){
  const g=radial(hub,i*pi/6,0,0)
  cyl(g,ceramic,.19,0,.154,.04,.055,.04,10)
 }
}
for(let s of [-1,1]){
 const pod=group(ship,s*3.06,0,1.28)
 for(let i=0;i<12;i++){
  const g=radial(pod,i*pi/6,0,0)
  box(g,brushed,1.132,0,-1.3,.042,.085,1.59)
  for(const z of [-1.94,-1.46,-.75,.34,1.25])
   box(g,carbon,1.18,0,z,.072,.15,.048)
  if(i%3===0){
   const heat=radial(pod,(i+.5)*pi/6,0,0)
   box(heat,carbon,1.12,0,-1.32,.08,.36,1.02)
   for(let j=0;j<13;j++)box(heat,brushed,1.166,0,-1.8+j*.08,.042,.335,.021)
  }
 }
 for(const z of [-2.13,-.512,.17,1.65,2.33])ring(pod,brushed,z<0?1.12:1.174,.024,z)
 for(let h of [-1,1]){
  const y=h*1.04
  pipe(ship,copper,[[s*1.8,y,-2.36],[s*2.35,y*1.12,-1.8],[s*2.46,y*1.14,1.27],[s*2.19,y,3.98]],.048)
  pipe(ship,steel,[[s*1.84,y,-2.37],[s*2.21,y*1.12,-1.8],[s*2.32,y*1.14,1.27],[s*2.15,y,3.76]],.066)
  for(let i=0;i<6;i++)box(ship,brushed,s*2.335,y*1.14,-1.31+i*.486,.36,.15,.057)
 }
}
for(let i=0;i<32;i++){
 const g=radial(ship,i*pi/16,0,0)
 cyl(g,brushed,1.99,0,4.39,.042,.092,.042,6)
 box(g,carbon,2.105,0,-2.52,.04,.09,.46)
 if(i%2===0)continue
 const strip=group(g,0,0,0)
 box(strip,carbon,2.064,0,-1.17,.09,.255,1.34)
 for(let k=0;k<15;k++)box(strip,brushed,2.114,0,-1.79+.087*k,.032,.24,.018)
}
for(const z of [5.016,5.08])ring(deck,brushed,.736,.028,z)
cyl(deck,carbon,0,0,5.03,.72,.094)
for(let i=0;i<24;i++){
 const g=radial(deck,i*pi/12,0,0)
 box(g,steel,.53,0,5.10,.35,.045,.045).rotation.z=.34
 cyl(g,nickel,.77,0,5.13,.027,.048,.027,6)
}
cyl(deck,brushed,0,0,5.14,.34,.15)
ring(deck,copper,.262,.036,5.22)
cyl(deck,glass,0,0,5.224,.226,.025)
ship.remove(flange);port.remove(wheel);flange.remove(rod);flange.position.setScalar(0);socket.position.z=55;port.add(socket)
claws.forEach(a=>a.parent.remove(a));rod.remove(head);shaft.position.z=-.84;shaft.scale.y=1.68;
return {ship,port,wheel,flange,arm:claws[0],rod,head,engines}`)
const {engines,...meshes}=factory(T)
for(let e of engines)e.e.remove(e.jet)
const asteroid=new T.IcosahedronGeometry(1,9),pos=asteroid.attributes.position
for(let i=0;i<pos.count;i++){
 let v=new T.Vector3().fromBufferAttribute(pos,i),{x,y,z}=v
 v.multiplyScalar(.94+.12*Math.sin(x*5+y*3)*Math.cos(z*4)+.065*Math.sin(y*12-z*8)*Math.cos(x*11)+.03*Math.sin(x*37+y*18+z*13));v.y*=.81;pos.setXYZ(i,...v.toArray())
}
asteroid.computeVertexNormals()
meshes.rock=new T.Mesh(asteroid,new T.MeshStandardMaterial({color:0xafaca7}))
for(let [name,root] of Object.entries(meshes)){
 root.updateMatrixWorld(true)
 const vertices=[],indices=[]
 const parts=[]
 root.traverse(o=>{
  if(!o.isMesh)return
  const g=o.geometry,m=o.material,nm=new T.Matrix3().getNormalMatrix(o.matrixWorld)
  let off=vertices.length/13
  parts.push([off,g.attributes.position.count,g.type,g.parameters?.radialSegments||0].join(" "))
  for(let i=0;i<g.attributes.position.count;i++){
   const p=new T.Vector3().fromBufferAttribute(g.attributes.position,i).applyMatrix4(o.matrixWorld)
   const n=new T.Vector3().fromBufferAttribute(g.attributes.normal,i).applyNormalMatrix(nm)
   vertices.push(...p.toArray(),...n.toArray(),g.attributes.uv.getX(i),g.attributes.uv.getY(i),...m.color.toArray(),m.roughness||.5,name==='rock'?3:m.userData.bell?4:m.isMeshBasicMaterial?2:m.map?1:0)
  }
  for(let i=0;i<(g.index?.count||g.attributes.position.count);i++)indices.push(off+(g.index?g.index.getX(i):i))
 })
 if(["ship","flange","rod","head","arm"].includes(name))fs.writeFileSync("assets/"+name+".parts",parts.join("\n")+"\n")
 const data=Buffer.concat([Buffer.from(new Uint32Array([vertices.length/13,indices.length]).buffer),Buffer.from(new Float32Array(vertices).buffer),Buffer.from(new Uint32Array(indices).buffer)])
 const prefix=Buffer.alloc(4);prefix.writeUInt32BE(data.length)
 fs.writeFileSync('assets/'+name+'.mesh',Buffer.concat([prefix,deflateSync(data)]))
 console.log(name,indices.length/3)
}
