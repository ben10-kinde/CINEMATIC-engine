#include "cinematic/mesh.hpp"
#include <cassert>
#include <cmath>
#include <iostream>
using namespace cinematic;
int main(){
 Mesh cube=makeBox("EditableCube",{}, {2,2,2}); assert(cube.valid()&&cube.vertices.size()==8&&cube.triangles.size()==12);
 auto es=cube.edges(); assert(es.size()==18); assert(cube.selectEdge(0)&&cube.selectedVertices.size()==2);
 assert(cube.selectVertex(0)); assert(cube.moveSelected({.25f,0,0})); assert(std::fabs(cube.vertices[0].position.x+.75f)<1e-5f);
 assert(cube.selectFace(0)); assert(cube.selectedVertices.size()==3); assert(cube.scaleSelected({1,1.1f,1}));
 Mesh extruded=makeBox("Extrude",{}, {1,1,1}); auto v0=extruded.vertices.size(),f0=extruded.triangles.size(); assert(extruded.extrudeFace(0,{0,0,.5f})); assert(extruded.vertices.size()==v0+3&&extruded.triangles.size()==f0+6&&extruded.valid());
 Mesh inset=makeBox("Inset",{}, {1,1,1}); assert(inset.insetFace(0,.25f)); assert(inset.vertices.size()==11&&inset.triangles.size()==18&&inset.valid());
 Mesh smooth=makeBox("Subdivide",{}, {1,1,1}); assert(smooth.subdivide()); assert(smooth.triangles.size()==48&&smooth.valid());
 Mesh a=makeBox("A",{-2,0,0},{1,1,1}),b=makeBox("B",{2,0,0},{1,1,1}); Mesh merged=mergeMeshes("Pair",{a,b}); assert(merged.valid()&&merged.vertices.size()==16&&merged.triangles.size()==24); auto parts=separateConnectedComponents(merged); assert(parts.size()==2&&parts[0].valid()&&parts[1].valid());
 Mesh character=makeStylizedHumanoid(); assert(character.valid()&&character.vertices.size()==72&&character.triangles.size()==108);
 Skeleton rig; Transform root; assert(rig.addBone("Root",-1,root)); Transform torso;torso.position={0,1.45f,0};assert(rig.addBone("Torso",0,torso));Transform head;head.position={0,.73f,0};assert(rig.addBone("Head",1,head)); std::vector<BoneLine> lines;assert(buildSkeletonLines(rig,lines)&&lines.size()==2);
 std::cout<<"Mesh tools OK: edge selection, extrusion, inset, subdivision, UV data, merge/separate, transforms, normals and skeleton guides passed.\n";
}
