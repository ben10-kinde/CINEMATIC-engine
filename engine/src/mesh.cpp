#include "cinematic/mesh.hpp"
#include "cinematic/skinning.hpp"
#include <algorithm>
#include <cmath>
#include <map>
#include <numeric>
#include <set>

namespace cinematic {
namespace {
MeshEdge orderedEdge(std::uint32_t a,std::uint32_t b){return a<b?MeshEdge{a,b}:MeshEdge{b,a};}
float length3(const Vec3& v){return std::sqrt(v.x*v.x+v.y*v.y+v.z*v.z);}
}
bool Mesh::valid() const {
 if(vertices.empty()||triangles.empty())return false;
 for(const auto&t:triangles)if(t.a>=vertices.size()||t.b>=vertices.size()||t.c>=vertices.size()||t.a==t.b||t.b==t.c||t.a==t.c)return false;
 for(auto i:selectedVertices)if(i>=vertices.size())return false;
 for(auto i:selectedFaces)if(i>=triangles.size())return false;
 for(auto e:selectedEdges)if(e.a>=vertices.size()||e.b>=vertices.size()||e.a>=e.b)return false;
 return true;
}
bool Mesh::selectVertex(std::uint32_t i,bool additive){if(i>=vertices.size())return false;if(!additive)clearSelection();if(std::find(selectedVertices.begin(),selectedVertices.end(),i)==selectedVertices.end())selectedVertices.push_back(i);return true;}
bool Mesh::selectFace(std::uint32_t i,bool additive){if(i>=triangles.size())return false;if(!additive)clearSelection();if(std::find(selectedFaces.begin(),selectedFaces.end(),i)==selectedFaces.end())selectedFaces.push_back(i);const auto t=triangles[i];for(auto v:{t.a,t.b,t.c})if(std::find(selectedVertices.begin(),selectedVertices.end(),v)==selectedVertices.end())selectedVertices.push_back(v);return true;}
std::vector<MeshEdge> Mesh::edges()const{std::set<std::pair<std::uint32_t,std::uint32_t>> unique;for(const auto&t:triangles)for(auto e:{orderedEdge(t.a,t.b),orderedEdge(t.b,t.c),orderedEdge(t.c,t.a)})unique.emplace(e.a,e.b);std::vector<MeshEdge> out;for(auto p:unique)out.push_back({p.first,p.second});return out;}
bool Mesh::selectEdge(std::uint32_t i,bool additive){auto es=edges();if(i>=es.size())return false;if(!additive)clearSelection();auto e=es[i];if(std::find_if(selectedEdges.begin(),selectedEdges.end(),[&](auto x){return x.a==e.a&&x.b==e.b;})==selectedEdges.end())selectedEdges.push_back(e);for(auto v:{e.a,e.b})if(std::find(selectedVertices.begin(),selectedVertices.end(),v)==selectedVertices.end())selectedVertices.push_back(v);return true;}
void Mesh::clearSelection(){selectedVertices.clear();selectedFaces.clear();selectedEdges.clear();}
bool Mesh::moveSelected(const Vec3&d){if(selectedVertices.empty())return false;for(auto i:selectedVertices)vertices[i].position=vertices[i].position+d;return recalculateNormals();}
bool Mesh::scaleSelected(const Vec3&f,const Vec3&p){if(selectedVertices.empty())return false;for(auto i:selectedVertices){auto q=vertices[i].position-p;vertices[i].position=p+Vec3{q.x*f.x,q.y*f.y,q.z*f.z};}return recalculateNormals();}
bool Mesh::recalculateNormals(){if(vertices.empty()||triangles.empty())return false;for(auto&v:vertices)v.normal={};for(const auto&t:triangles){if(t.a>=vertices.size()||t.b>=vertices.size()||t.c>=vertices.size())return false;auto a=vertices[t.a].position,b=vertices[t.b].position,c=vertices[t.c].position;Vec3 n{(b.y-a.y)*(c.z-a.z)-(b.z-a.z)*(c.y-a.y),(b.z-a.z)*(c.x-a.x)-(b.x-a.x)*(c.z-a.z),(b.x-a.x)*(c.y-a.y)-(b.y-a.y)*(c.x-a.x)};for(auto i:{t.a,t.b,t.c})vertices[i].normal=vertices[i].normal+n;}for(auto&v:vertices)v.normal=v.normal.normalized();return true;}
bool Mesh::extrudeFace(std::uint32_t fi,const Vec3&offset){if(!valid()||fi>=triangles.size()||length3(offset)<1e-7f)return false;auto old=triangles[fi];auto base=static_cast<std::uint32_t>(vertices.size());for(auto i:{old.a,old.b,old.c}){auto v=vertices[i];v.position=v.position+offset;vertices.push_back(v);}triangles[fi]={base,base+1,base+2};triangles.push_back({old.a,old.b,base+1});triangles.push_back({old.a,base+1,base});triangles.push_back({old.b,old.c,base+2});triangles.push_back({old.b,base+2,base+1});triangles.push_back({old.c,old.a,base});triangles.push_back({old.c,base,base+2});clearSelection();selectedFaces.push_back(fi);for(auto i:{base,base+1,base+2})selectedVertices.push_back(i);return recalculateNormals();}
bool Mesh::insetFace(std::uint32_t fi,float amount){if(!valid()||fi>=triangles.size()||!std::isfinite(amount)||amount<=0||amount>=1)return false;auto t=triangles[fi];Vec3 center=(vertices[t.a].position+vertices[t.b].position+vertices[t.c].position)*(1.0f/3.0f);auto base=static_cast<std::uint32_t>(vertices.size());for(auto i:{t.a,t.b,t.c}){auto v=vertices[i];v.position=center+(v.position-center)*(1.0f-amount);vertices.push_back(v);}triangles[fi]={base,base+1,base+2};triangles.push_back({t.a,t.b,base+1});triangles.push_back({t.a,base+1,base});triangles.push_back({t.b,t.c,base+2});triangles.push_back({t.b,base+2,base+1});triangles.push_back({t.c,t.a,base});triangles.push_back({t.c,base,base+2});clearSelection();selectedFaces.push_back(fi);return recalculateNormals();}
bool Mesh::subdivide(){if(!valid())return false;std::map<std::pair<std::uint32_t,std::uint32_t>,std::uint32_t> mids;auto midpoint=[&](std::uint32_t a,std::uint32_t b){auto key=std::minmax(a,b);auto it=mids.find(key);if(it!=mids.end())return it->second;MeshVertex v;const auto&A=vertices[a];const auto&B=vertices[b];v.position=(A.position+B.position)*.5f;v.color=(A.color+B.color)*.5f;v.uv={(A.uv.x+B.uv.x)*.5f,(A.uv.y+B.uv.y)*.5f};auto id=static_cast<std::uint32_t>(vertices.size());vertices.push_back(v);mids[key]=id;return id;};auto old=triangles;std::vector<MeshTriangle> out;out.reserve(old.size()*4);for(auto t:old){auto ab=midpoint(t.a,t.b),bc=midpoint(t.b,t.c),ca=midpoint(t.c,t.a);out.push_back({t.a,ab,ca});out.push_back({ab,t.b,bc});out.push_back({ca,bc,t.c});out.push_back({ab,bc,ca});}triangles=std::move(out);clearSelection();return recalculateNormals();}
Mesh makeBox(const std::string&name,const Vec3&c,const Vec3&s){Mesh m;m.name=name;float x=s.x*.5f,y=s.y*.5f,z=s.z*.5f;std::vector<Vec3> ps{{-x,-y,-z},{x,-y,-z},{x,y,-z},{-x,y,-z},{-x,-y,z},{x,-y,z},{x,y,z},{-x,y,z}};for(auto p:ps){MeshVertex v;v.position=c+p;v.uv={(p.x+x)/std::max(2*x,1e-6f),(p.y+y)/std::max(2*y,1e-6f)};m.vertices.push_back(v);}m.triangles={{0,2,1},{0,3,2},{4,5,6},{4,6,7},{0,1,5},{0,5,4},{3,7,6},{3,6,2},{0,4,7},{0,7,3},{1,2,6},{1,6,5}};m.recalculateNormals();return m;}
Mesh makeStylizedHumanoid(const std::string& name) {
    Mesh out; out.name=name;
    auto add=[&](Mesh part) {
        const auto base=static_cast<std::uint32_t>(out.vertices.size());
        out.vertices.insert(out.vertices.end(),part.vertices.begin(),part.vertices.end());
        for(const auto& tri:part.triangles)
            out.triangles.push_back({tri.a+base,tri.b+base,tri.c+base});
    };
    add(makeBox("Torso",{0,1.45f,0},{.72f,.95f,.34f}));
    add(makeBox("Head",{0,2.18f,0},{.48f,.55f,.44f}));
    add(makeBox("LeftEye",{-0.12f,2.25f,0.235f},{0.085f,0.065f,0.035f}));
    add(makeBox("RightEye",{0.12f,2.25f,0.235f},{0.085f,0.065f,0.035f}));
    add(makeBox("Mouth",{0,2.055f,0.238f},{0.16f,0.035f,0.035f}));
    add(makeBox("LeftArm",{-.52f,1.42f,0},{.22f,.85f,.25f}));
    add(makeBox("RightArm",{.52f,1.42f,0},{.22f,.85f,.25f}));
    add(makeBox("LeftLeg",{-.19f,.48f,0},{.28f,.95f,.32f}));
    add(makeBox("RightLeg",{.19f,.48f,0},{.28f,.95f,.32f}));
    out.recalculateNormals();
    return out;
}
Mesh mergeMeshes(const std::string&name,const std::vector<Mesh>&meshes){Mesh out;out.name=name;for(const auto&m:meshes){if(!m.valid())continue;auto base=static_cast<std::uint32_t>(out.vertices.size());out.vertices.insert(out.vertices.end(),m.vertices.begin(),m.vertices.end());for(auto t:m.triangles)out.triangles.push_back({t.a+base,t.b+base,t.c+base});}out.recalculateNormals();return out;}
std::vector<Mesh> separateConnectedComponents(const Mesh&m){std::vector<Mesh> out;if(!m.valid())return out;std::vector<std::size_t> parent(m.vertices.size());std::iota(parent.begin(),parent.end(),0);auto root=[&](std::size_t x){while(parent[x]!=x){parent[x]=parent[parent[x]];x=parent[x];}return x;};for(auto t:m.triangles){auto a=root(t.a),b=root(t.b),c=root(t.c);parent[b]=a;parent[c]=a;}std::map<std::size_t,std::vector<std::uint32_t>> groups;for(std::uint32_t i=0;i<m.triangles.size();++i)groups[root(m.triangles[i].a)].push_back(i);for(auto&g:groups){Mesh part;part.name=m.name+"_part"+std::to_string(out.size());std::map<std::uint32_t,std::uint32_t> remap;for(auto fi:g.second){auto t=m.triangles[fi];MeshTriangle nt;std::uint32_t* dst[3]={&nt.a,&nt.b,&nt.c};std::uint32_t src[3]={t.a,t.b,t.c};for(int k=0;k<3;++k){auto it=remap.find(src[k]);if(it==remap.end()){auto ni=static_cast<std::uint32_t>(part.vertices.size());part.vertices.push_back(m.vertices[src[k]]);remap[src[k]]=ni;*dst[k]=ni;}else *dst[k]=it->second;}part.triangles.push_back(nt);}part.recalculateNormals();out.push_back(std::move(part));}return out;}
bool buildSkeletonLines(const Skeleton&s,std::vector<BoneLine>&lines){if(!s.valid())return false;lines.clear();std::vector<Mat4> all(s.bones.size());for(std::size_t i=0;i<s.bones.size();++i){auto p=s.bones[i].parent;all[i]=p<0?s.bones[i].bindLocal.matrix():all[static_cast<std::size_t>(p)]*s.bones[i].bindLocal.matrix();if(p>=0){auto a=transformPoint(all[static_cast<std::size_t>(p)],{}),b=transformPoint(all[i],{});lines.push_back({a,b,static_cast<std::uint16_t>(i)});}}return true;}
}


namespace cinematic {
Skeleton makeStylizedHumanoidSkeleton() {
    Skeleton s;
    Transform t;
    t.position={0,0.95f,0}; s.addBone("Root",-1,t);
    t={}; t.position={0,0.50f,0}; s.addBone("Spine",0,t);
    t={}; t.position={0,0.73f,0}; s.addBone("Head",1,t);
    t={}; t.position={-0.40f,0.40f,0}; s.addBone("LeftShoulder",1,t);
    t={}; t.position={-0.12f,-0.02f,0}; s.addBone("LeftElbow",3,t);
    t={}; t.position={-0.12f,-0.02f,0}; s.addBone("LeftHand",4,t);
    t={}; t.position={0.40f,0.40f,0}; s.addBone("RightShoulder",1,t);
    t={}; t.position={0.12f,-0.02f,0}; s.addBone("RightElbow",6,t);
    t={}; t.position={0.12f,-0.02f,0}; s.addBone("RightHand",7,t);
    t={}; t.position={-0.19f,-0.47f,0}; s.addBone("LeftFoot",0,t);
    t={}; t.position={0.19f,-0.47f,0}; s.addBone("RightFoot",0,t);
    return s;
}

bool bindMeshToSkeleton(Mesh& mesh, const Skeleton& skeleton) {
    if (!mesh.valid() || !skeleton.valid() || skeleton.bones.empty()) return false;
    std::vector<Transform> bindPose;
    bindPose.reserve(skeleton.bones.size());
    for (const auto& b : skeleton.bones) bindPose.push_back(b.bindLocal);
    std::vector<Mat4> global;
    if (!buildGlobalBoneMatrices(skeleton, bindPose, global)) return false;
    std::vector<Vec3> anchors;
    anchors.reserve(global.size());
    for (const auto& m : global) anchors.push_back(transformPoint(m, {}));

    for (auto& vertex : mesh.vertices) {
        std::vector<std::pair<float,std::uint16_t>> nearest;
        nearest.reserve(anchors.size());
        for (std::uint16_t i=0;i<anchors.size();++i) {
            const Vec3 d=vertex.position-anchors[i];
            nearest.push_back({d.x*d.x+d.y*d.y+d.z*d.z,i});
        }
        std::sort(nearest.begin(),nearest.end(),
                  [](const auto& a,const auto& b){return a.first<b.first;});
        vertex.skin={};
        const std::size_t count=std::min<std::size_t>(2,nearest.size());
        float total=0.0f;
        for (std::size_t i=0;i<count;++i) {
            const float w=1.0f/std::max(nearest[i].first,1e-4f);
            vertex.skin.influences[i]={nearest[i].second,w};
            total+=w;
        }
        vertex.skin.count=static_cast<std::uint8_t>(count);
        if (!normalizeSkinWeights(vertex.skin,skeleton.bones.size())) return false;
    }
    return true;
}

bool deformMeshCPU(const Mesh& bindMesh, const Skeleton& skeleton,
                   const std::vector<Transform>& localPose, Mesh& deformedMesh) {
    if (!bindMesh.valid() || !skeleton.valid() ||
        localPose.size()!=skeleton.bones.size()) return false;
    std::vector<Mat4> inverseBind, skinMatrices;
    if (!buildInverseBindMatrices(skeleton,inverseBind) ||
        !buildSkinMatrices(skeleton,localPose,inverseBind,skinMatrices)) return false;
    deformedMesh=bindMesh;
    for (std::size_t i=0;i<bindMesh.vertices.size();++i) {
        Vec3 p;
        if (!skinVertexCPU(bindMesh.vertices[i].position,bindMesh.vertices[i].skin,
                           skinMatrices,p)) return false;
        deformedMesh.vertices[i].position=p;
    }
    return deformedMesh.recalculateNormals();
}
}
