
#pragma once

#include <cstdint>

namespace game
{
    extern bool g_draw_client_viewport;
    extern bool g_draw_navmesh;
    extern uint32_t g_draw_navmesh_subcomponents;
    extern bool g_draw_transformsystem;
    extern bool g_draw_rendersystem;
    extern bool g_draw_triggers;
    extern bool g_draw_emitted_triggers;
    extern bool g_draw_world_state;
    extern bool g_draw_missions;
    extern bool g_draw_targets;
    extern bool g_draw_physics;
    extern bool g_interact_physics;
    extern bool g_body_introspection;
    extern uint32_t g_draw_physics_subcomponents;
    extern bool g_draw_physics_stats;
    extern bool g_draw_particle_stats;
    extern bool g_draw_network_stats;
    extern bool g_draw_position_prediction;
    extern bool g_draw_debug_players;
    extern bool g_draw_debug_frametimes;
    extern bool g_draw_spawn_points;
    extern bool g_draw_camera_debug;
    extern bool g_draw_path_follower_debug;
    extern bool g_draw_railway_debug;
    extern bool g_draw_train_car_debug;
    extern bool g_draw_boid_debug;
    extern bool g_draw_debug_uisystem;
    extern bool g_draw_ui_element_bounds;

    extern bool g_debug_camera;
    extern bool g_debug_draw_damage_words;
    extern bool g_debug_draw_shockwaves;

    extern bool g_draw_debug_soundsystem;
    extern bool g_mute_soundsystem;

    extern bool g_draw_entity_introspection;
}
