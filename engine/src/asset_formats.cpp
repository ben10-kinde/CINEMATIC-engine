#include "cinematic/asset_formats.hpp"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstring>
#include <limits>
#include <sstream>
#include <utility>

namespace cinematic {
namespace {
void fail(std::string* e,const char* s){if(e)*e=s;}
bool readU32(const std::string& b,std::size_t p,std::uint32_t& v){
 if(p+4>b.size())return false; v=static_cast<unsigned char>(b[p])|
 (static_cast<std::uint32_t>(static_cast<unsigned char>(b[p+1]))<<8)|
 (static_cast<std::uint32_t>(static_cast<unsigned char>(b[p+2]))<<16)|
 (static_cast<std::uint32_t>(static_cast<unsigned char>(b[p+3]))<<24);return true;
}
float readF32(const std::string& b,std::size_t p){std::uint32_t u=0;readU32(b,p,u);float f;std::memcpy(&f,&u,4);return f;}
void putU32(std::string& b,std::uint32_t v){for(int i=0;i<4;++i)b.push_back(static_cast<char>((v>>(i*8))&255));}
void putF32(std::string& b,float f){std::uint32_t u;std::memcpy(&u,&f,4);putU32(b,u);}
bool parseUInt(const std::string& s,std::uint32_t& v){try{std::size_t n=0;unsigned long x=std::stoul(s,&n);if(n!=s.size()||x>UINT32_MAX)return false;v=static_cast<std::uint32_t>(x);return true;}catch(...){return false;}}
}
bool ImageData::valid() const {
 return width>0&&height>0&&channels==3&&
  static_cast<std::uint64_t>(width)*height*channels==pixels.size();
}
bool importStl(const std::string& b,const std::string& name,Mesh& output,std::string* error,std::size_t limit){
 if(b.empty()||b.size()>limit){fail(error,"STL input is empty or exceeds size limit");return false;}
 Mesh m;m.name=name;
 std::uint32_t count=0;
 const bool binary=b.size()>=84&&readU32(b,80,count)&&
  static_cast<std::uint64_t>(84)+static_cast<std::uint64_t>(count)*50==b.size();
 if(binary){
  if(count>1000000u){fail(error,"STL triangle limit exceeded");return false;}
  m.vertices.reserve(static_cast<std::size_t>(count)*3);m.triangles.reserve(count);
  for(std::uint32_t t=0;t<count;++t){
   const std::size_t p=84+static_cast<std::size_t>(t)*50;
   Vec3 n{readF32(b,p),readF32(b,p+4),readF32(b,p+8)};
   MeshTriangle tri{};std::uint32_t* ids[3]={&tri.a,&tri.b,&tri.c};
   for(int k=0;k<3;++k){std::size_t q=p+12+k*12;Vec3 v{readF32(b,q),readF32(b,q+4),readF32(b,q+8)};
    if(!finite(v)){fail(error,"STL contains non-finite vertex");return false;}
    *ids[k]=static_cast<std::uint32_t>(m.vertices.size());m.vertices.push_back({v,n,{1,1,1},{},{}});
   }m.triangles.push_back(tri);
  }
 }else{
  std::istringstream in(b);std::string word;std::vector<Vec3> verts;
  while(in>>word){if(word=="vertex"){Vec3 v;if(!(in>>v.x>>v.y>>v.z)||!finite(v)){fail(error,"Malformed ASCII STL vertex");return false;}verts.push_back(v);if(verts.size()>3000000u){fail(error,"STL vertex limit exceeded");return false;}}}
  if(verts.empty()||verts.size()%3){fail(error,"ASCII STL must contain complete triangles");return false;}
  m.vertices.reserve(verts.size());m.triangles.reserve(verts.size()/3);
  for(std::size_t i=0;i<verts.size();i+=3){auto base=static_cast<std::uint32_t>(m.vertices.size());Vec3 n=(verts[i+1]-verts[i]).normalized();n=Vec3{n.y*(verts[i+2].z-verts[i].z)-n.z*(verts[i+2].y-verts[i].y),n.z*(verts[i+2].x-verts[i].x)-n.x*(verts[i+2].z-verts[i].z),n.x*(verts[i+2].y-verts[i].y)-n.y*(verts[i+2].x-verts[i].x)}.normalized();for(int k=0;k<3;++k)m.vertices.push_back({verts[i+k],n,{1,1,1},{},{}});m.triangles.push_back({base,base+1,base+2});}
 }
 if(!m.valid()){fail(error,"Imported STL mesh failed validation");return false;}
 output=std::move(m);if(error)error->clear();return true;
}
bool exportBinaryStl(const Mesh& m,std::string& out,std::string* error,std::size_t limit){
 if(!m.valid()||m.triangles.size()>UINT32_MAX||84ull+50ull*m.triangles.size()>limit){fail(error,"Invalid mesh or STL export size limit exceeded");return false;}
 std::string b(80,' ');const char h[]="CINEMATIC binary STL";std::copy(h,h+sizeof(h)-1,b.begin());putU32(b,static_cast<std::uint32_t>(m.triangles.size()));
 for(const auto& t:m.triangles){Vec3 n=m.vertices[t.a].normal;for(float v:{n.x,n.y,n.z})putF32(b,v);for(auto id:{t.a,t.b,t.c})for(float v:{m.vertices[id].position.x,m.vertices[id].position.y,m.vertices[id].position.z})putF32(b,v);b.push_back(0);b.push_back(0);}
 out=std::move(b);if(error)error->clear();return true;
}
bool importPpm(const std::string& b,ImageData& out,std::string* error,std::size_t limit){
 if(b.size()>limit){fail(error,"PPM input exceeds size limit");return false;}
 std::size_t p=0;auto token=[&](std::string& s){s.clear();for(;;){while(p<b.size()&&std::isspace(static_cast<unsigned char>(b[p])))++p;if(p<b.size()&&b[p]=='#'){while(p<b.size()&&b[p]!='\n')++p;}else break;}while(p<b.size()&&!std::isspace(static_cast<unsigned char>(b[p]))&&b[p]!='#')s.push_back(b[p++]);return !s.empty();};
 std::string magic,w,h,maxv;if(!token(magic)||!token(w)||!token(h)||!token(maxv)||(magic!="P3"&&magic!="P6")){fail(error,"Unsupported or malformed PPM header");return false;}
 std::uint32_t width,height,mx;if(!parseUInt(w,width)||!parseUInt(h,height)||!parseUInt(maxv,mx)||!width||!height||mx!=255||static_cast<std::uint64_t>(width)*height>16000000ull){fail(error,"PPM dimensions or channel depth are unsupported");return false;}
 ImageData image;image.width=width;image.height=height;image.channels=3;image.pixels.resize(static_cast<std::size_t>(width)*height*3);
 if(magic=="P6"){if(p>=b.size()||!std::isspace(static_cast<unsigned char>(b[p]))){fail(error,"Malformed P6 separator");return false;}++p;if(b.size()-p!=image.pixels.size()){fail(error,"P6 payload length mismatch");return false;}std::copy(b.begin()+static_cast<std::ptrdiff_t>(p),b.end(),image.pixels.begin());}
 else {for(auto& x:image.pixels){std::string s;std::uint32_t v;if(!token(s)||!parseUInt(s,v)||v>255){fail(error,"Invalid P3 pixel value");return false;}x=static_cast<std::uint8_t>(v);}}
 out=std::move(image);if(error)error->clear();return true;
}
bool exportPpm(const ImageData& image,std::string& out,std::string* error,std::size_t limit){
 if(!image.valid()){fail(error,"Invalid RGB image");return false;}std::string header="P6\n"+std::to_string(image.width)+" "+std::to_string(image.height)+"\n255\n";
 if(header.size()+image.pixels.size()>limit){fail(error,"PPM export size limit exceeded");return false;}out=header;out.append(reinterpret_cast<const char*>(image.pixels.data()),image.pixels.size());if(error)error->clear();return true;
}
}
