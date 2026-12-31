#include <SDL.h>
#include "cinematic/mesh.hpp"
#include "cinematic/editor_mcp_session.hpp"
#include "desktop_mcp_bridge.hpp"
#include <cstdlib>
#include <unordered_map>
#include <iostream>
#include <algorithm>
#include <cmath>
#include <chrono>
#include <cstdint>
#include <string>
#include <stdexcept>
#include <vector>

namespace {
struct DesktopProposalInfo {
    std::string summary;
    bool destructive{};
    std::chrono::steady_clock::time_point created;
};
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
    cinematic::DesktopMcpBridge mcpBridge;
    if (const char* token = std::getenv("CINEMATIC_BRIDGE_TOKEN")) {
        std::string bridgeError;
        if (mcpBridge.start(token, bridgeError))
            SDL_SetWindowTitle(window, "CINEMATIC Desktop Editor | Secure MCP bridge active (read-only)");
        else
            SDL_SetWindowTitle(window, ("CINEMATIC Desktop Editor | MCP unavailable: " + bridgeError).c_str());
    }
    std::unordered_map<std::uint64_t, DesktopProposalInfo> mcpProposals;
    std::shared_ptr<cinematic::DesktopMcpRequest> approvalRequest;
    bool destructiveApprovalStage = false;
    float yaw=0.65f,pitch=0.35f,zoom=1.7f;
    bool running=true,dragging=false;
    int lastX=0,lastY=0;
    while(running) {
        SDL_Event event;
        while(SDL_PollEvent(&event)) {
            if(event.type==SDL_QUIT) running=false;
            if (event.type == SDL_KEYDOWN && approvalRequest) {
                const auto key = event.key.keysym.sym;
                if (key == SDLK_n || key == SDLK_ESCAPE) {
                    mcpBridge.fail(approvalRequest, "Operation rejected by desktop editor user");
                    approvalRequest.reset();
                    destructiveApprovalStage = false;
                    SDL_SetWindowTitle(window, "CINEMATIC Desktop Editor | MCP request rejected");
                } else if (key == SDLK_y) {
                    if (!destructiveApprovalStage &&
                        approvalRequest->params.value("proposal_id", 0ull) > 0) {
                        const auto proposalId = approvalRequest->params.value("proposal_id", 0ull);
                        const auto it = mcpProposals.find(proposalId);
                        if (it != mcpProposals.end() && it->second.destructive) {
                            destructiveApprovalStage = true;
                            SDL_SetWindowTitle(window,
                                ("CONFIRM DELETE: " + it->second.summary + " | press Y again to delete, N to cancel").c_str());
                        } else {
                            std::string result;
                            const bool applied = mcpSession.apply(proposalId, true, false, result);
                            if (applied) {
                                mcpBridge.complete(approvalRequest,
                                    {{"applied", true}, {"proposal_id", proposalId},
                                     {"undo_available", sceneEditor.canUndo()},
                                     {"summary", result}});
                            } else mcpBridge.fail(approvalRequest, "Editor rejected or expired the proposal");
                            mcpProposals.erase(proposalId);
                            approvalRequest.reset();
                            SDL_SetWindowTitle(window, applied
                                ? "CINEMATIC Desktop Editor | MCP change applied (Undo available)"
                                : "CINEMATIC Desktop Editor | MCP change failed");
                        }
                    } else if (destructiveApprovalStage) {
                        const auto proposalId = approvalRequest->params.value("proposal_id", 0ull);
                        std::string result;
                        const bool applied = mcpSession.apply(proposalId, true, true, result);
                        if (applied) {
                            mcpBridge.complete(approvalRequest,
                                {{"applied", true}, {"proposal_id", proposalId},
                                 {"undo_available", sceneEditor.canUndo()},
                                 {"summary", result}});
                        } else mcpBridge.fail(approvalRequest, "Editor rejected or expired the destructive proposal");
                        mcpProposals.erase(proposalId);
                        approvalRequest.reset();
                        destructiveApprovalStage = false;
                        SDL_SetWindowTitle(window, applied
                            ? "CINEMATIC Desktop Editor | Delete applied (Undo available)"
                            : "CINEMATIC Desktop Editor | Delete failed");
                    }
                }
            }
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
        if (!approvalRequest) {
            if (auto request = mcpBridge.takeRequest()) {
                try {
                    const auto& params = request->params;
                    if (request->method == "session.inspect" ||
                        request->method == "scene.inspect" ||
                        request->method == "selection.inspect" ||
                        request->method == "history.inspect") {
                        const auto snapshot = mcpSession.inspect();
                        nlohmann::json nodes = nlohmann::json::array();
                        for (const auto& node : snapshot.nodes) {
                            nodes.push_back({
                                {"id", node.id}, {"name", node.name},
                                {"parent_id", node.parent}, {"kind", static_cast<int>(node.kind)},
                                {"position", {node.transform.position.x, node.transform.position.y, node.transform.position.z}},
                                {"rotation", {node.transform.rotationEuler.x, node.transform.rotationEuler.y, node.transform.rotationEuler.z}},
                                {"scale", {node.transform.scale.x, node.transform.scale.y, node.transform.scale.z}}
                            });
                        }
                        nlohmann::json selection = nlohmann::json::array();
                        for (const auto id : snapshot.selection) selection.push_back(id);
                        if (request->method == "scene.inspect") {
                            mcpBridge.complete(request, {{"format", "cinematic-live-snapshot-v1"},
                                {"revision", snapshot.revision}, {"saved_revision", snapshot.savedRevision},
                                {"dirty", snapshot.dirty}, {"entities", nodes}, {"selection", selection}});
                        } else if (request->method == "selection.inspect") {
                            mcpBridge.complete(request, {{"format", "cinematic-live-selection-v1"},
                                {"selection", selection}, {"selected_entity_ids", selection},
                                {"capabilities", {{"rename", true}, {"transform", true}, {"delete", true},
                                                  {"material", false}, {"lighting", false},
                                                  {"animation", false}, {"vfx", false}}}});
                        } else if (request->method == "history.inspect") {
                            mcpBridge.complete(request, {{"can_undo", snapshot.canUndo},
                                {"can_redo", snapshot.canRedo}, {"undo_label", snapshot.undoLabel},
                                {"redo_label", snapshot.redoLabel}});
                        } else {
                            mcpBridge.complete(request, {{"platform", "desktop"},
                                {"revision", snapshot.revision}, {"saved_revision", snapshot.savedRevision},
                                {"dirty", snapshot.dirty}, {"mutation_permission", mcpSession.mutationPermission()},
                                {"entity_count", snapshot.nodes.size()}, {"can_undo", snapshot.canUndo},
                                {"can_redo", snapshot.canRedo},
                                {"capabilities", {{"scene_rename", true}, {"scene_transform", true},
                                                  {"scene_delete", true}, {"material", false},
                                                  {"lighting", false}, {"animation", false}, {"vfx", false}}}});
                        }
                    } else if (request->method == "operation.propose") {
                        if (!params.contains("operation") || !params["operation"].is_object())
                            throw std::runtime_error("operation object required");
                        const auto& op = params["operation"];
                        cinematic::McpSceneOperation operation;
                        operation.entity = op.value("entity_id", 0ull);
                        const std::string kind = op.value("kind", "");
                        if (kind == "rename") {
                            operation.kind = cinematic::McpSceneOperationKind::Rename;
                            operation.name = op.value("name", "");
                        } else if (kind == "delete") {
                            operation.kind = cinematic::McpSceneOperationKind::DeleteSubtree;
                        } else if (kind == "transform") {
                            operation.kind = cinematic::McpSceneOperationKind::SetTransform;
                            const auto readVec = [&](const char* key, cinematic::Vec3& out) {
                                if (!op.contains(key) || !op[key].is_array() || op[key].size() != 3)
                                    throw std::runtime_error(std::string("transform requires ") + key + "[3]");
                                out = {op[key][0].get<float>(), op[key][1].get<float>(), op[key][2].get<float>()};
                            };
                            readVec("position", operation.transform.position);
                            readVec("rotation", operation.transform.rotationEuler);
                            readVec("scale", operation.transform.scale);
                        } else throw std::runtime_error("desktop supports rename, transform and delete proposals");
                        cinematic::McpOperationProposal proposal;
                        if (!mcpSession.propose(operation, proposal))
                            throw std::runtime_error("proposal rejected: enable MCP mutation permission with F2 and check the entity");
                        const auto proposalNow = std::chrono::steady_clock::now();
                        for (auto it = mcpProposals.begin(); it != mcpProposals.end();) {
                            if (proposalNow - it->second.created > std::chrono::seconds(120))
                                it = mcpProposals.erase(it);
                            else ++it;
                        }
                        if (mcpProposals.size() >= 128)
                            throw std::runtime_error("too many pending desktop MCP proposals");
                        mcpProposals[proposal.proposalId] = {proposal.summary, proposal.destructive, proposalNow};
                        mcpBridge.complete(request, {{"proposal_id", proposal.proposalId},
                            {"summary", proposal.summary}, {"destructive", proposal.destructive},
                            {"affected_entities", proposal.affectedEntities},
                            {"requires_editor_confirmation", true}});
                    } else if (request->method == "operation.apply") {
                        const auto proposalId = params.value("proposal_id", 0ull);
                        const auto proposalIt = mcpProposals.find(proposalId);
                        if (proposalId == 0 || proposalIt == mcpProposals.end() ||
                            std::chrono::steady_clock::now() - proposalIt->second.created >
                                std::chrono::seconds(120)) {
                            if (proposalIt != mcpProposals.end()) mcpProposals.erase(proposalIt);
                            throw std::runtime_error("unknown or expired desktop proposal");
                        }
                        approvalRequest = request;
                        const auto& preview = proposalIt->second;
                        destructiveApprovalStage = false;
                        SDL_SetWindowTitle(window, (std::string("AI CHANGE APPROVAL: ") +
                            preview.summary + " | press Y to apply, N to reject").c_str());
                    }
                } catch (const std::exception& error) {
                    mcpBridge.fail(request, error.what());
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
        if (approvalRequest) {
            SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
            SDL_SetRenderDrawColor(renderer, 5, 9, 15, 220);
            SDL_Rect shade{width/2-260,height/2-90,520,180};
            SDL_RenderFillRect(renderer,&shade);
            SDL_SetRenderDrawColor(renderer, destructiveApprovalStage ? 210 : 65,
                destructiveApprovalStage ? 55 : 145, destructiveApprovalStage ? 55 : 220,255);
            SDL_Rect border{shade.x,shade.y,shade.w,5}; SDL_RenderFillRect(renderer,&border);
            SDL_SetRenderDrawColor(renderer, 75, 190, 115, 255);
            SDL_Rect approve{shade.x+35,shade.y+120,190,28}; SDL_RenderFillRect(renderer,&approve);
            SDL_SetRenderDrawColor(renderer, 180, 65, 65, 255);
            SDL_Rect reject{shade.x+295,shade.y+120,190,28}; SDL_RenderFillRect(renderer,&reject);
            SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_NONE);
        }
        SDL_RenderPresent(renderer);
    }
    if (approvalRequest) {
        mcpBridge.fail(approvalRequest, "Desktop editor is shutting down");
        approvalRequest.reset();
    }
    mcpBridge.stop();
    SDL_DestroyRenderer(renderer);SDL_DestroyWindow(window);SDL_Quit();return 0;
}
