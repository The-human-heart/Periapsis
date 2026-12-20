#pragma once
#include "gas.hpp"
#include "flight.hpp"
#include <QOpenGLFunctions_4_3_Core>
#include <QOpenGLShaderProgram>
#include <QMatrix4x4>
#include <QDir>
#include <map>
using Mat=QMatrix4x4;
using Program=QOpenGLShaderProgram;
struct Camera{
 float yaw=.67,pitch=.31,distance=21,flash=0;
 bool cockpit=false,close=false;
};
class Render:protected QOpenGLFunctions_4_3_Core{
 struct Mesh{GLuint vao,vbo,ebo;int count;};
 std::map<QString,Mesh> meshes;
 GLuint partBuffer{},volumeBuffer{};
 int armCount=0;
 Program plasma,fragments,mist,stellar,scene,matter,depth,plume,post;
 GLuint skyVao=0,skyVbo=0;
 GLuint resolved=0,multisample=0,empty=0,hdr=0,shadow=0,frame=0,zbuf=0,shadowTex=0,depthMap=0,tex[7]{};
 int width=0,height=0;
 void resize(int w,int h);
 void load(QString name);
 void draw(Program&,QString,const Mat&);
public:
 Gas gas; bool inspect=false,structural=false;int materials=0;
 QString device;
 Mat vp;
 std::array<QVector4D,7> disks{};
 Site pick(const Flight&,float,float,float)const;
 V eyePosition;
 void init();
 void paint(const Flight&,Camera,int,int,GLuint);
};
