#include "cinematic/skinning.hpp"
namespace cinematic {
bool buildGlobalBoneMatrices(const Skeleton& s, const std::vector<Transform>& pose, std::vector<Mat4>& out) {
    if (!s.valid() || pose.size()!=s.bones.size()) return false;
    out.resize(s.bones.size());
    for(std::size_t i=0;i<s.bones.size();++i) {
        const Mat4 local=pose[i].matrix(); const auto parent=s.bones[i].parent;
        out[i]=parent<0 ? local : out[static_cast<std::size_t>(parent)]*local;
    }
    return true;
}
bool buildInverseBindMatrices(const Skeleton& s, std::vector<Mat4>& out) {
    if(!s.valid()) return false;
    std::vector<Mat4> bind; std::vector<Transform> pose; pose.reserve(s.bones.size());
    for(const auto& b:s.bones) pose.push_back(b.bindLocal);
    if(!buildGlobalBoneMatrices(s,pose,bind)) return false;
    out.resize(bind.size());
    for(std::size_t i=0;i<bind.size();++i) if(!inverse(bind[i],out[i])) return false;
    return true;
}
bool buildSkinMatrices(const Skeleton& s, const std::vector<Transform>& pose, const std::vector<Mat4>& invBind, std::vector<Mat4>& out) {
    if(invBind.size()!=s.bones.size()) return false;
    std::vector<Mat4> global; if(!buildGlobalBoneMatrices(s,pose,global)) return false;
    out.resize(global.size()); for(std::size_t i=0;i<global.size();++i) out[i]=global[i]*invBind[i];
    return true;
}
bool skinVertexCPU(const Vec3& bind, const VertexSkin& skin, const std::vector<Mat4>& matrices, Vec3& out) {
    if(skin.count>4) return false;
    if(skin.count==0) { out=bind; return true; }
    Vec3 sum{}; float total=0;
    for(std::uint8_t i=0;i<skin.count;++i) {
        const auto inf=skin.influences[i];
        if(inf.bone>=matrices.size() || !std::isfinite(inf.weight) || inf.weight<0) return false;
        sum=sum+transformPoint(matrices[inf.bone],bind)*inf.weight; total+=inf.weight;
    }
    if(total<=1e-8f) return false;
    out=sum*(1.0f/total); return true;
}
bool skinMeshCPU(const std::vector<Vec3>& bind, const std::vector<VertexSkin>& weights, const std::vector<Mat4>& matrices, std::vector<Vec3>& out) {
    if(bind.size()!=weights.size()) return false;
    out.resize(bind.size()); for(std::size_t i=0;i<bind.size();++i) if(!skinVertexCPU(bind[i],weights[i],matrices,out[i])) return false;
    return true;
}
}
