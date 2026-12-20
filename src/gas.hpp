#pragma once
#include "flight.hpp"
#include <QOpenGLFunctions_4_3_Core>
#include <QOpenGLShaderProgram>
#include <QMatrix4x4>
#include <vector>

struct Gas:protected QOpenGLFunctions_4_3_Core{
 static constexpr int count=16384;
 static constexpr float weight=.00055f;
 GLuint buffers[8]{},vao=0;
 QOpenGLShaderProgram move,pair,dots,thermal,chips,mechanics,shards;
 std::array<int,16> mountCells{};
 unsigned long long totalHits=0;
 struct Stats{unsigned emitted,hits,pairs;int loss;unsigned active,overflow;int impulse[3],torque[3];float peak;unsigned heated,molten,holes,core,grams;int inertia[3];unsigned sectors[4],warped;float peakStress;unsigned flowMg,collisions,fragments;int balance;float peakSpeed;unsigned yielded,hitEnergy;} stats{};
 float interval=0;
 double carry=0;
 int layer=0,nodes=0,tail=0;
 int world=-1;
 unsigned cursor=0,serial=0;
 bool enabled=false,invalid=true;
 void init();
 QOpenGLShaderProgram fluid;GLuint flowBuffers[3]{};
 void hydro(Disruption&,float);
 Impact step(const Flight&);
 void prepare();
 bool testDiffusion();
 void debris(const Flight&,const QMatrix4x4&);
 void draw(const QMatrix4x4&,bool);
 void reset(){invalid=true;stats={};}
 private:
 void diffuse(bool wipe);
 void solve(const Flight&);
 void bind();
 void allocate(int,int,const void* ptr=nullptr);
 void hull();
 void clear(int);
};
