#include "cinematic/facial_rig.hpp"
#include <cassert>
#include <cmath>
#include <iostream>
using namespace cinematic;
int main() {
    Mesh base=makeBox("FaceTest",{0,0,0},{1,1,1});
    FacialRig rig;
    assert(rig.initialize(base));
    assert(rig.addShape("Smile"));
    assert(rig.addShape("Blink"));
    assert(!rig.addShape("Smile"));
    assert(rig.setVertexDelta("Smile",0,{0,0.25f,0}));
    assert(rig.setShapeRange("Smile",-1,1));
    assert(rig.bindControl("MouthSmile","Smile",1.0f,0.0f));
    assert(rig.setControl("MouthSmile",0.8f));
    assert(std::fabs(rig.controlValue("MouthSmile")-0.8f)<1e-6f);
    Mesh posed;
    assert(rig.evaluate(posed));
    assert(posed.valid());
    assert(std::fabs(posed.vertices[0].position.y-(base.vertices[0].position.y+0.2f))<1e-4f);
    assert(rig.renameShape("Blink","EyeBlink"));
    assert(rig.removeShape("EyeBlink"));
    assert(rig.valid());
    assert(!rig.setControl("Missing",0.5f));
    assert(rig.addControlKeyframe("MouthSmile",0.0f,0.0f));
    assert(rig.addControlKeyframe("MouthSmile",1.0f,1.0f));
    assert(rig.hasKeyframes());
    assert(rig.keyframeCount("MouthSmile")==2);
    float sampled=0.0f;
    assert(rig.sampleControl("MouthSmile",0.5f,sampled));
    assert(std::fabs(sampled-0.5f)<1e-5f);
    assert(rig.evaluateControlsAtTime(0.5f));
    assert(std::fabs(rig.controlValue("MouthSmile")-0.5f)<1e-5f);
    std::cout<<"Facial rig authoring: shape editing, controls, evaluation and validation passed.\n";
}
