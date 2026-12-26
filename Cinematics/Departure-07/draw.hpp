// What the film asks of a graphics system. metal.mm answers on a Mac and
// direct3d.cpp on Windows. Everything else about the picture is shared.
#pragma once
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <string>
namespace draw {
// The picture is twice as wide as it is tall. The shadow map is square.
void open(int width,int shadow);
// Coverage of the caption, one byte per pixel, for the bottom quarter of the picture.
void caption(const uint8_t *alpha);
// Draw one sample of a frame and wait for it. The last sample also finishes the
// picture. Returns the seconds that the graphics card spent.
double sample(const void *scene,size_t sceneSize,const void *points,size_t pointSize,size_t count,bool last);
// The finished picture as rows of RGBA, top row first.
void read(uint8_t *rgba);

// The shaders as one text. Neither compiler can follow #include in the same way.
inline std::string shaders(const std::string &name){
 std::ifstream file(name);std::string text,line;
 if(!file){fprintf(stderr,"Missing %s\n",name.c_str());exit(3);}
 while(std::getline(file,line)){
  if(line.rfind("#include \"",0)==0)text+=shaders(line.substr(10,line.rfind('"')-10));
  else text+=line+"\n";
 }
 return text;
}
}
