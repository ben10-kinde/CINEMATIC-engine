#include "cinematic/scene.hpp"
#include "cinematic/lighting.hpp"
#include <iostream>
#include <stdexcept>
static void require(bool ok, const char* message) { if(!ok) throw std::runtime_error(message); }
int main() {
    cinematic::Scene scene;
    const auto set=scene.createNode("Environment",0,cinematic::NodeKind::Empty);
    const auto cube=scene.createNode("Hero Prop",set,cinematic::NodeKind::Mesh);
    const auto camera=scene.createNode("Main Camera",0,cinematic::NodeKind::Camera);
    require(set && cube && camera,"create nodes");
    cinematic::Transform t; t.position={1.5f,2.0f,-3.0f}; t.scale={2,2,2};
    require(scene.setTransform(cube,t),"set transform");
    cinematic::MaterialLibrary materials; cinematic::Material paint; paint.baseColor={0.18f,0.42f,0.82f}; paint.roughness=0.28f; paint.metallic=0.15f;
    const auto paintId=materials.create("Cinematic Blue",paint); require(scene.setMaterial(cube,paintId),"assign material");
    cinematic::LightingRig rig; cinematic::Light key; key.name="Key Light"; key.type=cinematic::LightType::Directional; key.intensity=1.4f;
    require(rig.add(key) && rig.size()==1,"lighting rig");
    const auto copy=scene.duplicateNode(cube);
    require(copy && scene.find(copy)->parent==set,"duplicate branch");
    require(!scene.reparent(set,cube),"cycle protection");
    require(scene.reparent(copy,0),"reparent");
    require(scene.save("scene_demo.cscene"),"save scene");
    cinematic::Scene loaded; require(loaded.load("scene_demo.cscene"),"load scene");
    require(loaded.find(cube) && loaded.find(copy) && loaded.find(camera),"loaded nodes");
    require(loaded.find(cube)->transform.position.x==1.5f,"loaded transform");
    require(loaded.find(cube)->material==paintId,"loaded material assignment");
    require(loaded.destroyNode(copy) && !loaded.find(copy),"delete node");
    std::cout << "Scene editor core OK: " << loaded.nodes().size() << " nodes; save/load, transforms, material assignment, hierarchy, duplicate, delete, lighting rig passed.\n";
}
