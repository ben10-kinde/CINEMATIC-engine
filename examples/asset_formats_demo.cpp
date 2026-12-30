#include "cinematic/asset_formats.hpp"
#include <cassert>
#include <iostream>
int main(){
 using namespace cinematic;
 Mesh source=makeBox("format-test",{0,0,0},{2,2,2});
 std::string stl,error;assert(exportBinaryStl(source,stl,&error));
 Mesh loaded;assert(importStl(stl,"roundtrip",loaded,&error));
 assert(loaded.valid()&&loaded.triangles.size()==source.triangles.size());
 std::string bad=stl;bad.resize(90);Mesh unchanged=makeBox("unchanged",{0,0,0},{1,1,1});
 const auto old=unchanged.vertices.size();assert(!importStl(bad,"bad",unchanged,&error));assert(unchanged.vertices.size()==old);
 ImageData image;image.width=2;image.height=1;image.channels=3;image.pixels={255,0,0,0,255,0};
 std::string ppm;assert(exportPpm(image,ppm,&error));ImageData decoded;assert(importPpm(ppm,decoded,&error));
 assert(decoded.valid()&&decoded.pixels==image.pixels);
 std::cout<<"STL triangles="<<loaded.triangles.size()<<" PPM pixels="<<decoded.width*decoded.height<<"\n";
}
