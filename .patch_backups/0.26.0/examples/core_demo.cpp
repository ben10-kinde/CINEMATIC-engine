#include <iostream>
#include "cinematic/scene.hpp"
#include "cinematic/camera.hpp"
int main() {
    cinematic::Scene scene;
    const auto world=scene.createNode("World");
    scene.createNode("Camera",world);
    scene.createNode("Key Light",world);
    scene.createNode("Hero Character",world);
    cinematic::Camera camera;
    const auto projection=camera.projection(16.0f/9.0f);
    std::cout << "CINEMATIC Engine foundation ready\n"
              << "Scene nodes: " << scene.nodes().size() << "\n"
              << "Projection matrix X scale: " << projection.v[0] << "\n";
}
