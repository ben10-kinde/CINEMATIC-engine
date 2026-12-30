#include "cinematic/advanced_simulation.hpp"
#include <cassert>
#include <cmath>
#include <iostream>
int main(){
 using namespace cinematic::simulation;
 PoseConstraintStack stack;
 PoseConstraint copy;copy.type=PoseConstraintType::CopyPosition;
 copy.target.position={10,0,0};copy.weight=0.5f;
 assert(stack.add(copy));
 PoseConstraint limit;limit.type=PoseConstraintType::LimitPosition;
 limit.minimum={0,-1,-1};limit.maximum={6,1,1};limit.weight=1;
 assert(stack.add(limit));
 AnimationPose input;input.position={0,0,0};AnimationPose output;
 assert(stack.evaluate(input,output));assert(std::fabs(output.position.x-5.0f)<1e-5f);
 assert(stack.setEnabled(0,false));assert(stack.evaluate(input,output));
 assert(std::fabs(output.position.x)<1e-5f);
 assert(!stack.remove(9));
 PoseConstraint invalid;invalid.weight=2;assert(!stack.add(invalid));
 std::cout<<"Ordered weighted pose constraints validated\n";
}
