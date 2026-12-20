struct Cell {float temp[2];int joules;uint solid;float melt[2];float damage[2];uint node;int fx,fy,fz;};
layout(std430,binding=4) buffer Surface {Cell wall[];};
struct Node {vec4 u[2];vec4 flow,history,normal;int stock,delta,heat,impact;};
layout(std430,binding=6) buffer List {Node nodes[];};
layout(std430,binding=5) buffer Stats {
 uint emitted,hits,pairs;int loss;uint alive,overflow;
 int ix,iy,iz,tx,ty,tz;uint peak,heated;
 uint molten,holes,core,grams;int inertia[3];uint sectors[4],warped;
 uint peakStress,flowMg,collisions,fragments;int balance;uint peakSpeed,yielded,hitEnergy;
};
struct Ejection {vec4 origin;vec4 velocity;};
layout(std430,binding=7) buffer Fragments {uint cursor;Ejection chips[];};
uniform vec3 acceleration,omega,spinAccel;
uniform float time;
uniform int layer,resetWall;
const float dx=.125, equilibrium=293.15;
// Effective sheet properties: rho*d, cp, k*d, emissivity, solidus
// relative to 20 C, fusion enthalpy. Al, steel, Cu, nickel alloy.
struct Sheet {float mass,cp,g,eps,solidus,latent;};
const Sheet sheets[4]=Sheet[4](
 Sheet(24.3,900.,1.35,.82,600.,390000.),
 Sheet(31.2,500.,.18,.67,1410.,270000.),
 Sheet(26.88,385.,1.17,.48,1065.,205000.),
 Sheet(41.,460.,.085,.84,1290.,285000.)
);
