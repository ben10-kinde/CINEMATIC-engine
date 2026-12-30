#include "cinematic/facial_rig.hpp"

#include <algorithm>
#include <cmath>\n#include <limits>
#include <utility>

namespace cinematic {
namespace {
bool finiteVec(const Vec3& v) {
    return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z);
}
bool nonEmpty(const std::string& s) { return !s.empty(); }
}

bool FacialRig::initialize(const Mesh& mesh) {
    if (!mesh.valid()) return false;
    bindMesh_ = mesh;
    shapes_.clear();
    bindings_.clear();
    controls_.clear();
    return true;
}

FacialShape* FacialRig::findShape(const std::string& name) {
    auto it=std::find_if(shapes_.begin(),shapes_.end(),
        [&](const FacialShape& s){return s.name==name;});
    return it==shapes_.end()?nullptr:&*it;
}
const FacialShape* FacialRig::findShape(const std::string& name) const {
    auto it=std::find_if(shapes_.begin(),shapes_.end(),
        [&](const FacialShape& s){return s.name==name;});
    return it==shapes_.end()?nullptr:&*it;
}

bool FacialRig::addShape(const std::string& name) {
    if (!bindMesh_.valid() || !nonEmpty(name) || findShape(name)) return false;
    FacialShape shape;
    shape.name=name;
    shape.positionDeltas.resize(bindMesh_.vertices.size());
    shapes_.push_back(std::move(shape));
    return true;
}

bool FacialRig::removeShape(const std::string& name) {
    if (!findShape(name)) return false;
    shapes_.erase(std::remove_if(shapes_.begin(),shapes_.end(),
        [&](const FacialShape& s){return s.name==name;}),shapes_.end());
    bindings_.erase(std::remove_if(bindings_.begin(),bindings_.end(),
        [&](const FacialControlBinding& b){return b.shape==name;}),bindings_.end());
    return true;
}

bool FacialRig::renameShape(const std::string& oldName,const std::string& newName) {
    auto* shape=findShape(oldName);
    if (!shape || !nonEmpty(newName) || (oldName!=newName && findShape(newName)))
        return false;
    shape->name=newName;
    for(auto& b:bindings_) if(b.shape==oldName) b.shape=newName;
    return true;
}

bool FacialRig::setShapeRange(const std::string& name,float minimum,float maximum) {
    auto* s=findShape(name);
    if(!s || !std::isfinite(minimum) || !std::isfinite(maximum) ||
       minimum>maximum || minimum < -1.0f || maximum > 1.0f) return false;
    s->minimumWeight=minimum; s->maximumWeight=maximum;
    s->weight=std::clamp(s->weight,minimum,maximum);
    return true;
}

bool FacialRig::setShapeWeight(const std::string& name,float weight) {
    auto* s=findShape(name);
    if(!s || !std::isfinite(weight)) return false;
    s->weight=std::clamp(weight,s->minimumWeight,s->maximumWeight);
    return true;
}

bool FacialRig::setVertexDelta(const std::string& name,std::uint32_t vertex,
                               const Vec3& delta) {
    auto* s=findShape(name);
    if(!s || vertex>=s->positionDeltas.size() || !finiteVec(delta)) return false;
    s->positionDeltas[vertex]=delta;
    return true;
}

bool FacialRig::bindControl(const std::string& control,const std::string& shape,
                            float scale,float bias) {
    if(!nonEmpty(control) || !findShape(shape) ||
       !std::isfinite(scale) || !std::isfinite(bias)) return false;
    auto it=std::find_if(bindings_.begin(),bindings_.end(),
        [&](const FacialControlBinding& b){return b.control==control && b.shape==shape;});
    if(it==bindings_.end()) bindings_.push_back({control,shape,scale,bias});
    else {it->scale=scale;it->bias=bias;}
    if(std::none_of(controls_.begin(),controls_.end(),
        [&](const auto& c){return c.first==control;})) controls_.push_back({control,0.0f});
    return true;
}

bool FacialRig::setControl(const std::string& control,float value) {
    if(!nonEmpty(control) || !std::isfinite(value)) return false;
    auto it=std::find_if(controls_.begin(),controls_.end(),
        [&](const auto& c){return c.first==control;});
    if(it==controls_.end()) return false;
    it->second=std::clamp(value,0.0f,1.0f);
    for(const auto& b:bindings_) if(b.control==control) {
        auto* s=findShape(b.shape);
        if(!s) return false;
        s->weight=std::clamp(b.bias+it->second*b.scale,
                             s->minimumWeight,s->maximumWeight);
    }
    return true;
}

float FacialRig::controlValue(const std::string& control) const {
    auto it=std::find_if(controls_.begin(),controls_.end(),
        [&](const auto& c){return c.first==control;});
    return it==controls_.end()?0.0f:it->second;
}

bool FacialRig::addControlKeyframe(const std::string& control,float time,float value) {
    if(!std::isfinite(time) || time<0.0f || !std::isfinite(value) ||
       value<0.0f || value>1.0f ||
       std::none_of(controls_.begin(),controls_.end(),
           [&](const auto& c){return c.first==control;})) return false;
    auto it=std::find_if(keyframes_.begin(),keyframes_.end(),
        [&](const FacialControlKeyframe& k){return k.control==control &&
            std::fabs(k.time-time)<1e-5f;});
    if(it!=keyframes_.end()) it->value=value;
    else keyframes_.push_back({control,time,value});
    std::stable_sort(keyframes_.begin(),keyframes_.end(),
        [](const FacialControlKeyframe& a,const FacialControlKeyframe& b) {
            return a.control==b.control ? a.time<b.time : a.control<b.control;
        });
    return true;
}

bool FacialRig::sampleControl(const std::string& control,float time,float& value) const {
    if(!std::isfinite(time) || time<0.0f) return false;
    const FacialControlKeyframe* before=nullptr;
    const FacialControlKeyframe* after=nullptr;
    for(const auto& key:keyframes_) if(key.control==control) {
        if(key.time<=time) before=&key;
        if(key.time>=time) { after=&key; break; }
    }
    if(!before && !after) return false;
    if(!before) { value=after->value; return true; }
    if(!after) { value=before->value; return true; }
    if(std::fabs(after->time-before->time)<1e-6f) {
        value=after->value; return true;
    }
    const float alpha=(time-before->time)/(after->time-before->time);
    value=before->value+(after->value-before->value)*std::clamp(alpha,0.0f,1.0f);
    return std::isfinite(value);
}

bool FacialRig::evaluateControlsAtTime(float time) {
    if(!std::isfinite(time) || time<0.0f) return false;
    for(const auto& control:controls_) {
        float value=0.0f;
        if(sampleControl(control.first,time,value) && !setControl(control.first,value))
            return false;
    }
    return true;
}

std::size_t FacialRig::keyframeCount(const std::string& control) const {
    return static_cast<std::size_t>(std::count_if(keyframes_.begin(),keyframes_.end(),
        [&](const FacialControlKeyframe& key){return key.control==control;}));
}

bool FacialRig::evaluate(Mesh& output) const {
    if(!valid()) return false;
    output=bindMesh_;
    for(const auto& shape:shapes_) {
        if(std::fabs(shape.weight)<1e-8f) continue;
        for(std::size_t i=0;i<output.vertices.size();++i)
            output.vertices[i].position =
                output.vertices[i].position + shape.positionDeltas[i]*shape.weight;
    }
    return output.recalculateNormals() && output.valid();
}

bool FacialRig::valid() const {
    if(!bindMesh_.valid()) return false;
    for(std::size_t i=0;i<shapes_.size();++i) {
        const auto& s=shapes_[i];
        if(!nonEmpty(s.name) || s.positionDeltas.size()!=bindMesh_.vertices.size() ||
           !std::isfinite(s.weight) || !std::isfinite(s.minimumWeight) ||
           !std::isfinite(s.maximumWeight) || s.minimumWeight>s.maximumWeight ||
           s.weight<s.minimumWeight || s.weight>s.maximumWeight) return false;
        for(std::size_t j=i+1;j<shapes_.size();++j)
            if(shapes_[j].name==s.name) return false;
        for(const auto& d:s.positionDeltas) if(!finiteVec(d)) return false;
    }
    for(const auto& b:bindings_)
        if(!nonEmpty(b.control) || !findShape(b.shape) ||
           !std::isfinite(b.scale) || !std::isfinite(b.bias)) return false;
    for(const auto& c:controls_)
        if(!nonEmpty(c.first) || !std::isfinite(c.second) ||
           c.second<0.0f || c.second>1.0f) return false;
    return true;
}
} // namespace cinematic
