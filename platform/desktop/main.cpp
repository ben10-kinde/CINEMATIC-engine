#include <SDL.h>
#include "cinematic/mesh.hpp"
#include "cinematic/editor_mcp_session.hpp"
#include <iostream>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

namespace {
struct Point { int x{}, y{}; };
struct Edge { std::uint32_t a{}, b{}; };

cinematic::Mesh activeMesh() { return cinematic::makeBox("Cube", {}, {1.0f,1.0f,1.0f}); }

Point project(const cinematic::Vec3& p, float yaw, float pitch, float zoom,
              int width, int height) {
    const float cy=std::cos(yaw), sy=std::sin(yaw);
    const float cp=std::cos(pitch), sp=std::sin(pitch);
    const float x=p.x*cy-p.z*sy;
    const float z=p.x*sy+p.z*cy;
    const float y=p.y*cp-z*sp;
    const float depth=p.y*sp+z*cp+5.0f;
    const float safe=std::max(0.25f,depth);
    const float scale=zoom*static_cast<float>(std::min(width,height))/safe;
    return {width/2+static_cast<int>(x*scale),height/2-static_cast<int>(y*scale)};
}

void drawMesh(SDL_Renderer* renderer,const cinematic::Mesh& mesh,
              float yaw,float pitch,float zoom,int width,int height) {
    std::vector<Edge> edges;
    for(const auto& tri:mesh.triangles) {
        for(Edge e : {Edge{tri.a,tri.b},Edge{tri.b,tri.c},Edge{tri.c,tri.a}}) {
            if(e.a>e.b) std::swap(e.a,e.b);
            if(std::find_if(edges.begin(),edges.end(),[&](const Edge& v){return v.a==e.a&&v.b==e.b;})==edges.end())
                edges.push_back(e);
        }
    }
    SDL_SetRenderDrawColor(renderer,69,156,235,255);
    for(const auto& edge:edges) {
        const Point a=project(mesh.vertices[edge.a].position,yaw,pitch,zoom,width,height);
        const Point b=project(mesh.vertices[edge.b].position,yaw,pitch,zoom,width,height);
        SDL_RenderDrawLine(renderer,a.x,a.y,b.x,b.y);
    }
}
}

int main(int argc,char** argv) {
    (void)argc; (void)argv;
    if(SDL_Init(SDL_INIT_VIDEO|SDL_INIT_EVENTS)!=0) return 1;
    SDL_Window* window=SDL_CreateWindow("CINEMATIC Engine | Desktop Editor",
        SDL_WINDOWPOS_CENTERED,SDL_WINDOWPOS_CENTERED,1280,800,
        SDL_WINDOW_RESIZABLE|SDL_WINDOW_ALLOW_HIGHDPI);
    if(!window){SDL_Quit();return 2;}
    SDL_Renderer* renderer=SDL_CreateRenderer(window,-1,SDL_RENDERER_ACCELERATED|SDL_RENDERER_PRESENTVSYNC);
    if(!renderer) renderer=SDL_CreateRenderer(window,-1,SDL_RENDERER_SOFTWARE);
    if(!renderer){SDL_DestroyWindow(window);SDL_Quit();return 3;}
    cinematic::Mesh mesh=activeMesh();
    cinematic::Scene scene;
    cinematic::SceneEditor sceneEditor;
    cinematic::SceneHierarchy sceneHierarchy;
    cinematic::SceneEditorBridge sceneBridge(scene, sceneEditor, sceneHierarchy);
    cinematic::EntityId activeEntity = 0;
    if (!sceneBridge.createSceneEntity(
            "Cube", 0, cinematic::NodeKind::Mesh, activeEntity) ||
        !sceneBridge.selectSceneEntity(activeEntity)) {
        SDL_DestroyRenderer(renderer); SDL_DestroyWindow(window); SDL_Quit();
        return 4;
    }
    cinematic::EditorMcpSession mcpSession(scene, sceneEditor, sceneBridge);
    mcpSession.markSaved();
    bool mcpMutationPermission = false;
    float yaw=0.65f,pitch=0.35f,zoom=1.7f;
    bool running=true,dragging=false;
    int lastX=0,lastY=0;
    while(running) {
        SDL_Event event;
        while(SDL_PollEvent(&event)) {
            if(event.type==SDL_QUIT) running=false;
            if(event.type==SDL_MOUSEBUTTONDOWN&&event.button.button==SDL_BUTTON_LEFT) {
                dragging=true;lastX=event.button.x;lastY=event.button.y;
            }
            if(event.type==SDL_MOUSEBUTTONUP&&event.button.button==SDL_BUTTON_LEFT) dragging=false;
            if(event.type==SDL_MOUSEMOTION&&dragging) {
                yaw+=static_cast<float>(event.motion.x-lastX)*0.008f;
                pitch=std::clamp(pitch+static_cast<float>(event.motion.y-lastY)*0.008f,-1.45f,1.45f);
                lastX=event.motion.x;lastY=event.motion.y;
            }
            if(event.type==SDL_MOUSEWHEEL) zoom=std::clamp(zoom+event.wheel.y*0.12f,0.4f,5.0f);
            if(event.type==SDL_KEYDOWN) {
                if(event.key.keysym.sym==SDLK_ESCAPE||event.key.keysym.sym==SDLK_q) running=false;
                if(event.key.keysym.sym==SDLK_r){yaw=0.65f;pitch=0.35f;zoom=1.7f;}
                if(event.key.keysym.sym==SDLK_1) mesh=cinematic::makeBox("Cube",{}, {1,1,1});
                if(event.key.keysym.sym==SDLK_2) mesh=cinematic::makeStylizedHumanoid("Hero");
                if(event.key.keysym.sym==SDLK_PLUS||event.key.keysym.sym==SDLK_EQUALS) zoom=std::min(5.0f,zoom+0.15f);
                if(event.key.keysym.sym==SDLK_MINUS) zoom=std::max(0.4f,zoom-0.15f);
                if(event.key.keysym.sym==SDLK_F1) {
                    const auto snapshot = mcpSession.inspect();
                    std::cout << "CINEMATIC live scene revision=" << snapshot.revision
                              << " saved_revision=" << snapshot.savedRevision
                              << " dirty=" << (snapshot.dirty ? "true" : "false")
                              << " entities=" << snapshot.nodes.size()
                              << " can_undo=" << snapshot.canUndo
                              << " can_redo=" << snapshot.canRedo << std::endl;
                    for (const auto& node : snapshot.nodes)
                        std::cout << "  entity " << node.id << " " << node.name
                                  << " parent=" << node.parent << std::endl;
                }
                if(event.key.keysym.sym==SDLK_F2) {
                    mcpMutationPermission = !mcpMutationPermission;
                    mcpSession.setMutationPermission(mcpMutationPermission);
                    std::cout << "CINEMATIC AI mutation permission: "
                              << (mcpMutationPermission ? "ENABLED" : "DISABLED")
                              << std::endl;
                }
            }
        }
        int width=0,height=0;SDL_GetRendererOutputSize(renderer,&width,&height);
        SDL_SetRenderDrawColor(renderer,9,15,23,255);SDL_RenderClear(renderer);
        SDL_SetRenderDrawColor(renderer,23,35,49,255);
        SDL_Rect top{0,0,width,42};SDL_RenderFillRect(renderer,&top);
        SDL_Rect left{0,42,176,height-42};SDL_RenderFillRect(renderer,&left);
        SDL_Rect right{width-220,42,220,height-42};SDL_RenderFillRect(renderer,&right);
        SDL_SetRenderDrawColor(renderer,37,57,78,255);
        for(int x=176;x<width-220;x+=32) SDL_RenderDrawLine(renderer,x,42,x,height);
        for(int y=42;y<height;y+=32) SDL_RenderDrawLine(renderer,176,y,width-220,y);
        drawMesh(renderer,mesh,yaw,pitch,zoom,width-396,height-42);
        SDL_SetRenderDrawColor(renderer,72,91,112,255);
        SDL_RenderDrawLine(renderer,176,42,176,height);
        SDL_RenderDrawLine(renderer,width-220,42,width-220,height);
        SDL_RenderPresent(renderer);
    }
    SDL_DestroyRenderer(renderer);SDL_DestroyWindow(window);SDL_Quit();return 0;
}
