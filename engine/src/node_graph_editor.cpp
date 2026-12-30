#include "cinematic/node_graph_editor.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <limits>
#include <set>

namespace cinematic {
namespace {
constexpr std::uint32_t kMagic = 0x4c474e43u; // CNGL
constexpr std::uint32_t kVersion = 1;
void put32(std::string& out, std::uint32_t v) {
    for (unsigned i=0;i<4;++i) out.push_back(static_cast<char>((v>>(i*8))&255));
}
void put64(std::string& out, std::uint64_t v) {
    for (unsigned i=0;i<8;++i) out.push_back(static_cast<char>((v>>(i*8))&255));
}
void putFloat(std::string& out, float v) {
    std::uint32_t bits; std::memcpy(&bits,&v,4); put32(out,bits);
}
bool get32(const std::string& in,std::size_t& p,std::uint32_t& v) {
    if (p>in.size() || in.size()-p<4) return false;
    v=0; for(unsigned i=0;i<4;++i) v|=static_cast<std::uint32_t>(
        static_cast<unsigned char>(in[p++]))<<(i*8);
    return true;
}
bool get64(const std::string& in,std::size_t& p,std::uint64_t& v) {
    if (p>in.size() || in.size()-p<8) return false;
    v=0; for(unsigned i=0;i<8;++i) v|=static_cast<std::uint64_t>(
        static_cast<unsigned char>(in[p++]))<<(i*8);
    return true;
}
bool getFloat(const std::string& in,std::size_t& p,float& v) {
    std::uint32_t bits; if(!get32(in,p,bits)) return false;
    std::memcpy(&v,&bits,4); return std::isfinite(v);
}
}
bool NodeGraphEditor::finitePoint(GraphPoint p) {
    return std::isfinite(p.x) && std::isfinite(p.y);
}
std::uint64_t NodeGraphEditor::createNode(const NodeDefinition& d, GraphPoint p) {
    if (!finitePoint(p)) return 0;
    const auto id=graph_.addNode(d); if(!id) return 0;
    positions_[id]=p; return id;
}
bool NodeGraphEditor::deleteNode(std::uint64_t id) {
    if(!graph_.removeNode(id)) return false;
    positions_.erase(id);
    selection_.erase(std::remove(selection_.begin(),selection_.end(),id),selection_.end());
    return true;
}
bool NodeGraphEditor::moveNode(std::uint64_t id,GraphPoint p) {
    if(!graph_.findNode(id)||!finitePoint(p)) return false;
    positions_[id]=p; return true;
}
bool NodeGraphEditor::nodePosition(std::uint64_t id,GraphPoint& p) const {
    auto it=positions_.find(id); if(it==positions_.end()) return false;
    p=it->second; return true;
}
bool NodeGraphEditor::select(std::uint64_t id,bool additive) {
    if(!graph_.findNode(id)) return false;
    if(!additive) selection_.clear();
    if(std::find(selection_.begin(),selection_.end(),id)==selection_.end()) selection_.push_back(id);
    return true;
}
void NodeGraphEditor::clearSelection(){selection_.clear();}
bool NodeGraphEditor::deleteSelection(){
    const auto ids=selection_; bool removed=false;
    for(auto id:ids) removed=deleteNode(id)||removed;
    return removed;
}
bool NodeGraphEditor::connect(std::uint64_t s,const std::string& o,std::uint64_t d,const std::string& i){return graph_.connect(s,o,d,i);}
bool NodeGraphEditor::disconnectInput(std::uint64_t d,const std::string& i){return graph_.disconnectInput(d,i);}
bool NodeGraphEditor::setView(GraphPoint p,float z){
    if(!finitePoint(p)||!std::isfinite(z)||z<0.1f||z>4.0f)return false;
    view_={p,z}; return true;
}
GraphPoint NodeGraphEditor::canvasToGraph(GraphPoint p) const{return {(p.x-view_.pan.x)/view_.zoom,(p.y-view_.pan.y)/view_.zoom};}
GraphPoint NodeGraphEditor::graphToCanvas(GraphPoint p) const{return {p.x*view_.zoom+view_.pan.x,p.y*view_.zoom+view_.pan.y};}
bool NodeGraphEditor::validate() const {
    if(!graph_.validate()||positions_.size()!=graph_.nodeCount())return false;
    for(const auto& n:graph_.nodes()){auto it=positions_.find(n.id);if(it==positions_.end()||!finitePoint(it->second))return false;}
    std::set<std::uint64_t> selected;
    for(auto id:selection_)if(!graph_.findNode(id)||!selected.insert(id).second)return false;
    return finitePoint(view_.pan)&&std::isfinite(view_.zoom)&&view_.zoom>=0.1f&&view_.zoom<=4.0f;
}
bool NodeGraphEditor::saveLayout(std::string& bytes,std::size_t limit) const {
    if(!validate()||graph_.nodeCount()>100000||selection_.size()>graph_.nodeCount())return false;
    const std::uint64_t required=24ull+16ull*positions_.size()+8ull*selection_.size();
    if(required>limit)return false;
    std::string out;out.reserve(static_cast<std::size_t>(required));
    put32(out,kMagic);put32(out,kVersion);put32(out,static_cast<std::uint32_t>(positions_.size()));
    put32(out,static_cast<std::uint32_t>(selection_.size()));
    putFloat(out,view_.pan.x);putFloat(out,view_.pan.y);putFloat(out,view_.zoom);
    std::vector<std::uint64_t> ids;ids.reserve(positions_.size());
    for(const auto& entry:positions_)ids.push_back(entry.first);
    std::sort(ids.begin(),ids.end());
    for(auto id:ids){const auto p=positions_.at(id);put64(out,id);putFloat(out,p.x);putFloat(out,p.y);}
    for(auto id:selection_)put64(out,id);
    if(out.size()>limit)return false;bytes=std::move(out);return true;
}
bool NodeGraphEditor::loadLayout(const std::string& bytes,std::size_t limit) {
    if(bytes.size()>limit||bytes.size()<24)return false;
    std::size_t p=0;std::uint32_t magic,version,count,selected;
    GraphViewState view;
    if(!get32(bytes,p,magic)||!get32(bytes,p,version)||!get32(bytes,p,count)||
       !get32(bytes,p,selected)||magic!=kMagic||version!=kVersion||
       count>100000||selected>count||!getFloat(bytes,p,view.pan.x)||
       !getFloat(bytes,p,view.pan.y)||!getFloat(bytes,p,view.zoom)||
       view.zoom<0.1f||view.zoom>4.0f)return false;
    const std::uint64_t expected=24ull+16ull*count+8ull*selected;
    if(expected!=bytes.size()||count!=graph_.nodeCount())return false;
    std::unordered_map<std::uint64_t,GraphPoint> positions;positions.reserve(count);
    for(std::uint32_t i=0;i<count;++i){std::uint64_t id;GraphPoint point;
        if(!get64(bytes,p,id)||!getFloat(bytes,p,point.x)||!getFloat(bytes,p,point.y)||
           !graph_.findNode(id)||!positions.emplace(id,point).second)return false;}
    std::vector<std::uint64_t> selection;selection.reserve(selected);
    std::set<std::uint64_t> unique;
    for(std::uint32_t i=0;i<selected;++i){std::uint64_t id;
        if(!get64(bytes,p,id)||!graph_.findNode(id)||!unique.insert(id).second)return false;
        selection.push_back(id);}
    positions_.swap(positions);selection_.swap(selection);view_=view;
    return validate();
}
} // namespace cinematic
