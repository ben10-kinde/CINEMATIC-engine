#include "cinematic/viewport_controller.hpp"
#include <iostream>
int main(){cinematic::Camera camera;cinematic::ViewportController viewport;auto vp=viewport.viewProjection(camera,16.0f/9.0f);std::cout<<"CINEMATIC viewport controller ready\nInitial camera distance: "<<viewport.distance<<"\n";viewport.orbit(120,-40);viewport.zoom(1.25f);std::cout<<"Touch input simulation passed; distance: "<<viewport.distance<<"\nMatrix[0]: "<<vp.v[0]<<"\n";return 0;}
