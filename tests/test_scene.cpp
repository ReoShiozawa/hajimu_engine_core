#include <engine/ecs/world.hpp>
#include <engine/scene/scene_graph.hpp>
#include <engine/scene/transform.hpp>
#include <cmath>
#include <cstdio>
using namespace engine;
using namespace engine::scene;
int main() {
    ecs::World world;
    SceneGraph graph;
    auto a = world.spawn(), b = world.spawn(), c = world.spawn();
    graph.add_node(a,"group"); graph.add_node(b,"sprite",a);
    Transform p{}, child{};
    p.position = {1, 0, 0}; p.scale = {2, 2, 2};
    child.position = {3,0,0};
    world.add_component(a,p); world.add_component(b,child);
    world.add_component(b,WorldTransform{});
    update_world_transforms(graph,world);
    float x = world.get_component<WorldTransform>(b)->matrix.m[12];
    if (std::fabs(x-7) > .001f) { std::fprintf(stderr,"expected x=7; got %.1f\n",x); return 1; }
    graph.reparent(a,b);
    if (graph.find(a)->parent.valid() || graph.roots().size()!=1) return 1;
    if (graph.add_node(a,"duplicate").valid() || graph.add_node(c,"missing",ecs::Entity(999,1)).valid()) return 1;
    graph.reparent(b,c);
    if (graph.find(b)->parent != a) return 1;
    graph.remove_node(a);
    return graph.node_count() != 0;
}
