
#include "GameDebug.h"
#include "Player/PlayerInfo.h"
#include "TriggerSystem/TriggerSystem.h"
#include "DamageSystem/DamageSystem.h"
#include "Entity/EntityLogicSystem.h"
#include "World/WorldStateSystem.h"
#include "Mission/MissionSystem.h"
#include "Navigation/NavmeshData.h"
#include "Weapons/WeaponTypes.h"
#include "Zones/ZoneManager.h"

#include "SystemContext.h"
#include "Events/KeyEvent.h"
#include "Events/EventFuncFwd.h"
#include "Events/MouseEvent.h"
#include "Events/PauseEvent.h"
#include "Events/PlayerEvents.h"
#include "EntitySystem/IEntityManager.h"
#include "EventHandler/EventHandler.h"
#include "Physics/PhysicsDebugDrawer.h"
#include "ImGuiImpl/ImGuiWidgets.h"
#include "System/Hash.h"
#include "System/System.h"

#include "TransformSystem/TransformSystem.h"
#include "Math/MathFunctions.h"
#include "Math/Matrix.h"
#include "Rendering/IRenderer.h"
#include "Rendering/RenderSystem.h"
#include "Rendering/RenderBuffer/RenderBufferImpl.h"

#include "Entity/Component.h"

#include "imgui/imgui.h"

#include <algorithm>

bool game::g_draw_client_viewport = false;
bool game::g_draw_navmesh = false;
uint32_t game::g_draw_navmesh_subcomponents = game::NavigationDebugComponents::DRAW_RECENT_PATHS;
bool game::g_draw_transformsystem = false;
bool game::g_draw_rendersystem = false;
bool game::g_draw_physics = false;
bool game::g_interact_physics = false;
bool game::g_body_introspection = false;
bool game::g_draw_triggers = false;
bool game::g_draw_emitted_triggers = false;
bool game::g_draw_world_state = false;
bool game::g_draw_missions = false;
bool game::g_draw_targets = false;
uint32_t game::g_draw_physics_subcomponents = mono::PhysicsDebugComponents::DRAW_SHAPES;
bool game::g_draw_physics_stats = false;
bool game::g_draw_particle_stats = false;
bool game::g_draw_network_stats = false;
bool game::g_draw_position_prediction = false;
bool game::g_draw_debug_players = false;
bool game::g_draw_debug_frametimes = false;
bool game::g_draw_spawn_points = false;
bool game::g_draw_camera_debug = false;
bool game::g_draw_path_follower_debug = false;
bool game::g_draw_railway_debug = false;
bool game::g_draw_train_car_debug = false;
bool game::g_draw_boid_debug = false;

bool game::g_draw_debug_uisystem = false;
bool game::g_draw_ui_element_bounds = false;

bool game::g_debug_camera = false;
bool game::g_debug_draw_damage_words = true;
bool game::g_debug_draw_shockwaves = false;


bool game::g_draw_debug_soundsystem = false;
bool game::g_mute_soundsystem = false;


bool game::g_draw_entity_introspection = false;

constexpr uint32_t NO_ID = std::numeric_limits<uint32_t>::max();

void DrawDebugMenu(game::EntityLogicSystem* logic_system, mono::EventHandler* event_handler, uint32_t fps, float delta)
{
    ImGui::BeginMainMenuBar();
    if(ImGui::BeginMenu("Options"))
    {
        ImGui::Checkbox("Transform System",     &game::g_draw_transformsystem);
        ImGui::Checkbox("Render System",        &game::g_draw_rendersystem);
        ImGui::Checkbox("Navmesh",              &game::g_draw_navmesh);
        ImGui::PushID("NavmeshBitField");
        mono::DrawBitFieldType(
            game::g_draw_navmesh_subcomponents, game::all_navigation_debug_component, std::size(game::all_navigation_debug_component), game::NavigationDebugComponentToString);
        ImGui::PopID();
        ImGui::Checkbox("Triggers",             &game::g_draw_triggers);
        ImGui::Checkbox("Emitted Triggers",     &game::g_draw_emitted_triggers);
        ImGui::Checkbox("World State",          &game::g_draw_world_state);
        ImGui::Checkbox("Missions",             &game::g_draw_missions);
        ImGui::Checkbox("Targets",              &game::g_draw_targets);
        ImGui::Checkbox("Physics",              &game::g_draw_physics);
        ImGui::SameLine();
        ImGui::PushID("PhysicsBitField");
        mono::DrawBitFieldType(
            game::g_draw_physics_subcomponents,
            mono::all_physics_debug_component,
            std::size(mono::all_physics_debug_component),
            mono::PhsicsDebugComponentToString);
        ImGui::PopID();
        ImGui::Checkbox("Physics Stats",        &game::g_draw_physics_stats);
        ImGui::Checkbox("Particle Stats",       &game::g_draw_particle_stats);
        ImGui::Checkbox("Network Stats",        &game::g_draw_network_stats);
        ImGui::Checkbox("Client Viewport",      &game::g_draw_client_viewport);
        ImGui::Checkbox("Prediction System",    &game::g_draw_position_prediction);
        ImGui::Checkbox("Frame Times",          &game::g_draw_debug_frametimes);
        ImGui::Checkbox("Spawn Points",         &game::g_draw_spawn_points);
        ImGui::Checkbox("Camera Debug",         &game::g_draw_camera_debug);
        ImGui::Checkbox("Path Follower Debug",  &game::g_draw_path_follower_debug);
        ImGui::Checkbox("Railway Debug",        &game::g_draw_railway_debug);
        ImGui::Checkbox("Train Car Debug",      &game::g_draw_train_car_debug);
        ImGui::Checkbox("Boid Debug",           &game::g_draw_boid_debug);

        ImGui::Separator();
        ImGui::Checkbox("UI Debug",             &game::g_draw_debug_uisystem);
        ImGui::Checkbox("UI Element Bounds",    &game::g_draw_ui_element_bounds);

        ImGui::Separator();
        ImGui::Checkbox("Debug Camera",         &game::g_debug_camera);
        ImGui::Checkbox("Damage Words",         &game::g_debug_draw_damage_words);
        ImGui::Checkbox("Shockwaves",           &game::g_debug_draw_shockwaves);
        ImGui::Separator();
        ImGui::Checkbox("Sound System",         &game::g_draw_debug_soundsystem);
        ImGui::Checkbox("Mute Sounds",          &game::g_mute_soundsystem);

        ImGui::EndMenu();
    }

    if(ImGui::BeginMenu("Debug Logic"))
    {
        const std::vector<game::EntityDebugCategory>& debug_categories = logic_system->GetDebugCategories();

        for(const game::EntityDebugCategory& debug_category : debug_categories)
        {
            bool enabled = debug_category.active;
            const bool changed = ImGui::Checkbox(debug_category.category, &enabled);
            if(changed)
                logic_system->SetDebugCategory(debug_category.category, enabled);
        }

        ImGui::EndMenu();
    }

    if(ImGui::BeginMenu("Tools"))
    {
        ImGui::Checkbox("Physics Interact",     &game::g_interact_physics);
        ImGui::Checkbox("Body Introspection",   &game::g_body_introspection);
        ImGui::Checkbox("Players",              &game::g_draw_debug_players);
        ImGui::Checkbox("Entity Introspection", &game::g_draw_entity_introspection);
        ImGui::EndMenu();
    }

    if(ImGui::BeginMenu("Levels"))
    {
        uint32_t selected_index = -1;

        const std::vector<game::Level>& levels = game::ZoneManager::GetLevels();
        for(uint32_t index = 0; index < levels.size(); ++index)
        {
            const game::Level& level = levels[index];

            if(ImGui::MenuItem(level.name.c_str(), "", false))
                selected_index = index;
        }

        ImGui::EndMenu();

        if(selected_index != uint32_t(-1))
        {
            game::ZoneManager::SwitchToLevel(levels[selected_index]);
            game::ZoneManager::ExitZone();
        }
    }

    ImGui::SameLine(ImGui::GetWindowWidth() -150);
    ImGui::TextDisabled("fps: %u, dt: %.3f", fps, delta);

    ImGui::EndMainMenuBar();
}

void DrawTriggerInput(bool& draw_trigger_input, mono::TriggerSystem* trigger_system)
{
    if(!trigger_system)
        return;

    constexpr int flags =
        ImGuiWindowFlags_AlwaysAutoResize |
        ImGuiWindowFlags_NoResize;

    if(ImGui::Begin("TriggerInput", &draw_trigger_input, flags))
    {
        // Set focus to next widget, but this cause the window to not being able to be closed.
        //ImGui::SetKeyboardFocusHere();
        
        char out_buffer[128] = {};
        const bool input_entered = ImGui::InputText(
            "Trigger", out_buffer, std::size(out_buffer), ImGuiInputTextFlags_EnterReturnsTrue);
        if(input_entered)
        {
            const uint32_t hash_value = hash::Hash(out_buffer);
            trigger_system->EmitTrigger(hash_value);
        }

        const bool next_level = ImGui::Button("Level Completed");
        if(next_level)
            trigger_system->EmitTrigger(hash::Hash("level_completed"));

        const bool aborted_level = ImGui::Button("Level Aborted");
        if(aborted_level)
            trigger_system->EmitTrigger(hash::Hash("level_aborted"));

        const bool game_over = ImGui::Button("Game Over");
        if(game_over)
            trigger_system->EmitTrigger(hash::Hash("level_gameover"));

        const bool show_shop_screen = ImGui::Button("Shop Screen");
        if(show_shop_screen)
            trigger_system->EmitTrigger(hash::Hash("show_shop_screen"));

        ImGui::End();
    }
}

namespace emitted_triggers
{
    constexpr size_t max_entries = 30;
    constexpr float show_time_s = 5.0f;
    constexpr float fade_time_s = 1.0f;
}

template <typename T>
void DrawEmittedTriggers(const T& emitted_triggers)
{
    constexpr int flags =
        ImGuiWindowFlags_NoTitleBar |
        ImGuiWindowFlags_NoResize |
        ImGuiWindowFlags_NoMove |
        ImGuiWindowFlags_NoInputs |
        ImGuiWindowFlags_NoSavedSettings |
        ImGuiWindowFlags_AlwaysAutoResize |
        ImGuiWindowFlags_NoBackground;

    ImGui::SetNextWindowPos(ImVec2(20, 60));
    ImGui::Begin("EmittedTriggers", nullptr, flags);

    // Newest first.
    for(auto it = emitted_triggers.rbegin(); it != emitted_triggers.rend(); ++it)
    {
        const float fade_start_s = emitted_triggers::show_time_s - emitted_triggers::fade_time_s;
        const float alpha = 1.0f - std::clamp((it->age_s - fade_start_s) / emitted_triggers::fade_time_s, 0.0f, 1.0f);
        const float remaining_s = std::max(emitted_triggers::show_time_s - it->age_s, 0.0f);
        ImGui::TextColored(ImVec4(1.0f, 0.85f, 0.3f, alpha), "%4.1fs  %s", remaining_s, hash::HashLookup(it->trigger_hash));
    }

    ImGui::End();
}

void DrawWorldState(bool& show_window, game::WorldStateSystem* world_state_system)
{
    if(!world_state_system)
        return;

    ImGui::SetNextWindowSize(ImVec2(320, 0), ImGuiCond_FirstUseEver);
    if(!ImGui::Begin("World State", &show_window))
    {
        ImGui::End();
        return;
    }

    // Copied, editing a value changes the map.
    const game::WorldStateSystem::WorldStateValues values = world_state_system->GetValues();
    if(values.empty())
        ImGui::TextDisabled("No world state set");

    std::vector<std::string> keys;
    for(const auto& [key, value] : values)
        keys.push_back(key);
    std::sort(keys.begin(), keys.end());

    for(const std::string& key : keys)
    {
        const mono::Variant& value = values.at(key);
        if(const bool* bool_value = std::get_if<bool>(&value))
        {
            bool edited_value = *bool_value;
            if(ImGui::Checkbox(key.c_str(), &edited_value))
                world_state_system->SetBool(key, edited_value);
        }
        else if(const int* int_value = std::get_if<int>(&value))
        {
            int edited_value = *int_value;
            if(ImGui::InputInt(key.c_str(), &edited_value))
                world_state_system->SetInt(key, edited_value);
        }
    }

    ImGui::Separator();

    static char new_key[64] = {};
    ImGui::InputText("Key", new_key, std::size(new_key));
    if(ImGui::Button("Add Bool") && new_key[0] != '\0')
        world_state_system->SetBool(new_key, true);
    ImGui::SameLine();
    if(ImGui::Button("Add Int") && new_key[0] != '\0')
        world_state_system->SetInt(new_key, 0);
    ImGui::SameLine();
    if(ImGui::Button("Clear All"))
        world_state_system->Clear();

    ImGui::End();
}

const char* MissionStatusToString(game::MissionStatus status)
{
    switch(status)
    {
    case game::MissionStatus::Inactive:
        return "Inactive";
    case game::MissionStatus::Active:
        return "Active";
    case game::MissionStatus::Completed:
        return "Completed";
    case game::MissionStatus::Failed:
        return "Failed";
    }

    return "Unknown";
}

ImVec4 MissionStatusColor(game::MissionStatus status)
{
    switch(status)
    {
    case game::MissionStatus::Active:
        return ImVec4(1.0f, 0.85f, 0.2f, 1.0f);
    case game::MissionStatus::Completed:
        return ImVec4(0.4f, 0.9f, 0.4f, 1.0f);
    case game::MissionStatus::Failed:
        return ImVec4(1.0f, 0.4f, 0.4f, 1.0f);
    default:
        return ImVec4(0.6f, 0.6f, 0.6f, 1.0f);
    }
}

const char* TriggerName(uint32_t trigger_hash)
{
    return (trigger_hash == hash::NO_HASH) ? "-" : hash::HashLookup(trigger_hash);
}

void DrawMissions(bool& show_window, game::MissionSystem* mission_system, const game::WorldStateSystem* world_state_system)
{
    if(!mission_system)
        return;

    ImGui::SetNextWindowSize(ImVec2(1100, 0), ImGuiCond_FirstUseEver);
    if(!ImGui::Begin("Missions", &show_window))
    {
        ImGui::End();
        return;
    }

    const std::vector<game::MissionTrackerComponent>& missions = mission_system->GetMissions();
    if(missions.empty())
    {
        ImGui::TextDisabled("No missions loaded");
        ImGui::End();
        return;
    }

    constexpr int table_flags = ImGuiTableFlags_BordersInnerV | ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingFixedFit;
    if(ImGui::BeginTable("mission_table", 9, table_flags))
    {
        ImGui::TableSetupColumn("Mission");
        ImGui::TableSetupColumn("Entity");
        ImGui::TableSetupColumn("Status");
        ImGui::TableSetupColumn("Time");
        ImGui::TableSetupColumn("Triggers, start / done / fail");
        ImGui::TableSetupColumn("World State");
        ImGui::TableSetupColumn("Resets");
        ImGui::TableSetupColumn("Reward");
        ImGui::TableSetupColumn("Actions");
        ImGui::TableHeadersRow();

        for(const game::MissionTrackerComponent& mission : missions)
        {
            const uint32_t entity_id = mission.entity_id;
            ImGui::PushID(int(entity_id));
            ImGui::TableNextRow();

            ImGui::TableNextColumn();
            ImGui::Text("%s", mission.name.c_str());
            if(!mission.description.empty() && ImGui::IsItemHovered())
                ImGui::SetTooltip("%s", mission.description.c_str());
            if(mission.replayable)
            {
                ImGui::SameLine();
                ImGui::TextDisabled("replayable");
            }

            ImGui::TableNextColumn();
            ImGui::Text("%u%s", entity_id, mission_system->IsGlobalMission(entity_id) ? " global" : "");

            ImGui::TableNextColumn();
            ImGui::TextColored(MissionStatusColor(mission.status), "%s", MissionStatusToString(mission.status));

            ImGui::TableNextColumn();
            if(mission.time_based)
                ImGui::Text("%.1f / %.0f s%s", mission.time_s, mission.total_duration_s, mission.fail_on_timeout ? ", fails" : "");
            else
                ImGui::TextDisabled("-");

            ImGui::TableNextColumn();
            ImGui::Text(
                "%s / %s / %s",
                TriggerName(mission.activated_trigger),
                TriggerName(mission.completed_trigger),
                TriggerName(mission.failed_trigger));

            ImGui::TableNextColumn();
            if(mission.world_state_key.empty())
                ImGui::TextDisabled("-");
            else if(world_state_system->Has(mission.world_state_key))
                ImGui::Text("%s = %d", mission.world_state_key.c_str(), world_state_system->GetInt(mission.world_state_key));
            else
                ImGui::Text("%s, not set", mission.world_state_key.c_str());

            ImGui::TableNextColumn();
            const std::vector<game::MissionWorldStateReset>* resets = mission_system->GetWorldStateResets(entity_id);
            if(!resets || resets->empty())
            {
                ImGui::TextDisabled("-");
            }
            else
            {
                for(const game::MissionWorldStateReset& reset : *resets)
                {
                    ImGui::Text(
                        "%s = %d (now %d)", reset.key.c_str(), reset.value, world_state_system->GetInt(reset.key));
                }
            }

            ImGui::TableNextColumn();
            const game::MissionRewardComponent* reward = mission_system->GetReward(entity_id);
            if(reward)
                ImGui::Text("%d chips, %d rubble, %d exp", reward->chips, reward->rubble, reward->experience);
            else
                ImGui::TextDisabled("-");

            ImGui::TableNextColumn();
            if(ImGui::SmallButton("Activate"))
                mission_system->DebugActivate(entity_id);
            ImGui::SameLine();
            if(ImGui::SmallButton("Complete"))
                mission_system->DebugComplete(entity_id);
            ImGui::SameLine();
            if(ImGui::SmallButton("Fail"))
                mission_system->DebugFail(entity_id);

            ImGui::PopID();
        }

        ImGui::EndTable();
    }

    ImGui::End();
}

void DrawFrameTimes(bool& show_window, const mono::CircularVector<float, 1000>& frame_times)
{
    constexpr int flags = 0;
//        ImGuiWindowFlags_AlwaysAutoResize;

    ImGui::SetNextWindowSize(ImVec2(1000, 250));
    ImGui::Begin("DebugFrameTimes", &show_window, flags);

    ImGui::PlotLines(
        "Frame Times",
        frame_times.Data(),
        frame_times.MaxSize(),
        frame_times.Offset(),
        nullptr,
        0.01f, 0.064f,
        ImVec2(-1, 200));

/*
    ImGui::PlotHistogram(
        "Frame Times Histo",
        frame_times.Data(),
        frame_times.MaxSize(),
        frame_times.Offset(),
        nullptr,
        0.01f, 0.064f,
        ImVec2(-1, 200));
*/

    ImGui::End();
}

void DrawDebugPlayers(bool& show_window, game::DamageSystem* damage_system, mono::EventHandler* event_handler)
{
    constexpr int flags =
        ImGuiWindowFlags_AlwaysAutoResize |
        ImGuiWindowFlags_NoResize;

    ImGui::SetNextWindowSize(ImVec2(1100, -1));
    ImGui::Begin("DebugPlayers", &show_window, flags);

    const bool table_result = ImGui::BeginTable("player_table", 12, ImGuiTableFlags_BordersInnerV | ImGuiTableFlags_SizingFixedFit);
    if(table_result)
    {
        ImGui::TableSetupColumn("Index", 0, 60);
        ImGui::TableSetupColumn("Entity", 0, 60);
        ImGui::TableSetupColumn("Controller", 0, 80);
        ImGui::TableSetupColumn("State", 0, 100);
        ImGui::TableSetupColumn("Position", 0, 100);
        //ImGui::TableSetupColumn("Viewport", 0, 150);
        ImGui::TableSetupColumn("GodMode", 0, 60);
        ImGui::TableSetupColumn("DamageScalar", 0, 80);
        ImGui::TableSetupColumn("AutoAim", 0, 60);
        ImGui::TableSetupColumn("AutoReload", 0, 80);
        ImGui::TableSetupColumn("Chips", 0, 80);
        ImGui::TableSetupColumn("Experience", 0, 80);
        ImGui::TableSetupColumn("Actions", 0, 150);
        ImGui::TableHeadersRow();

        for(int index = 0; index < game::n_players; ++index)
        {
            game::PlayerInfo& player_info = game::g_players[index];

            ImGui::PushID(index);
            ImGui::TableNextRow();

            ImGui::TableNextColumn(); ImGui::Text("%d", index);
            ImGui::TableNextColumn(); ImGui::Text("%u", player_info.entity_id);
            ImGui::TableNextColumn(); ImGui::Text("%d", player_info.controller_id);
            ImGui::TableNextColumn(); ImGui::Text("%s", game::PlayerStateToString(player_info.player_state));
            ImGui::TableNextColumn(); ImGui::Text("%.1f %.1f", player_info.position.x, player_info.position.y);

            /*
            ImGui::TableNextColumn();
            const math::Quad& viewport = player_info.viewport;
            ImGui::Text(
                "%.1f %.1f %.1f %.1f",
                viewport.bottom_left.x,
                viewport.bottom_left.y,
                viewport.top_right.x,
                viewport.top_right.y);
            */

            {
                ImGui::TableNextColumn();
                bool god_mode = damage_system->IsInvincible(player_info.entity_id);
                const bool changed = ImGui::Checkbox("##godmode_id", &god_mode);
                if(changed)
                {
                    damage_system->SetInvincible(player_info.entity_id, god_mode);
                    player_info.persistent_data.god_mode = god_mode;
                }

                ImGui::TableNextColumn();
                float damage_multiplier = damage_system->GetDamageMultiplier(player_info.entity_id);
                const bool multiplier_changed = ImGui::InputFloat("##damage_multiplier_id", &damage_multiplier);
                if(multiplier_changed)
                {
                    damage_system->SetDamageMultiplier(player_info.entity_id, damage_multiplier);
                    player_info.persistent_data.damage_multiplier = damage_multiplier;
                }
            }

            ImGui::TableNextColumn();
            ImGui::Checkbox("##autoaim_id", &player_info.persistent_data.auto_aim);

            ImGui::TableNextColumn();
            ImGui::Checkbox("##autoreload_id", &player_info.persistent_data.auto_reload);

            ImGui::TableNextColumn();
            ImGui::SetNextItemWidth(75.0f);
            ImGui::InputInt("##chips_id", &player_info.persistent_data.chips, 1, 1, ImGuiInputTextFlags_EnterReturnsTrue);

            ImGui::TableNextColumn();
            ImGui::SetNextItemWidth(75.0f);
            ImGui::InputInt("##experience_id", &player_info.persistent_data.experience, 1, 1, ImGuiInputTextFlags_EnterReturnsTrue);

            {
                // Buttons
                ImGui::TableNextColumn();

                const bool not_spawned = (player_info.player_state == game::PlayerState::NOT_SPAWNED);
                const char* button_text = not_spawned ? "Spawn" : "Despawn";

                const bool spawn_player_index = ImGui::SmallButton(button_text);
                if(spawn_player_index)
                {
                    if(not_spawned)
                        event_handler->DispatchEvent(game::SpawnPlayerEvent(index));
                    else
                        event_handler->DispatchEvent(game::DespawnPlayerEvent(index));
                }

                ImGui::SameLine();

                if(player_info.player_state == game::PlayerState::ALIVE)
                {
                    const bool kill_player = ImGui::SmallButton("Kill");
                    if(kill_player)
                        damage_system->ApplyDamage(player_info.entity_id, NO_ID, game::NO_WEAPON_IDENTIFIER, game::DamageDetails(1000000, true, false, false));
                }
                else if(player_info.player_state == game::PlayerState::DEAD)
                {
                    const bool respawn_player = ImGui::SmallButton("Respawn");
                    if(respawn_player)
                        event_handler->DispatchEvent(game::RespawnPlayerEvent(player_info.entity_id));
                }

            }

            ImGui::PopID();
        }

        ImGui::EndTable();
    }

    const bool package_table_result = ImGui::BeginTable("package_table", 3, ImGuiTableFlags_BordersInnerV | ImGuiTableFlags_SizingFixedFit);
    if(package_table_result)
    {
        ImGui::TableSetupColumn("Entity", 0, 60);
        ImGui::TableSetupColumn("State", 0, 100);
        ImGui::TableSetupColumn("Index", 0, 60);
        ImGui::TableHeadersRow();

        ImGui::TableNextRow();

        ImGui::TableNextColumn(); ImGui::Text("%u", game::g_package_info.entity_id);
        ImGui::TableNextColumn(); ImGui::Text("%s", game::PackageStateToString(game::g_package_info.state));
        ImGui::TableNextColumn(); ImGui::Text("%d", 0);

        ImGui::EndTable();
    }

    ImGui::End();
}

void DrawDebugEntityIntrospection(bool& show_window, mono::IEntityManager* entity_manager)
{
    static int s_entity_id = 0;

    constexpr int flags =
        ImGuiWindowFlags_AlwaysAutoResize |
        ImGuiWindowFlags_NoResize;

    ImGui::SetNextWindowSize(ImVec2(500, -1));
    ImGui::Begin("DebugEntities", &show_window, flags);

    ImGui::InputInt("Entity Id", &s_entity_id);
    ImGui::Separator();
    ImGui::Spacing();

    const mono::Entity* entity = entity_manager->GetEntity(s_entity_id);
    if(entity)
    {
        const bool package_table_result = ImGui::BeginTable("package_table", 3, ImGuiTableFlags_BordersInnerV | ImGuiTableFlags_SizingFixedFit);
        if(package_table_result)
        {
            ImGui::TableSetupColumn("Name", 0, 200);
            ImGui::TableSetupColumn("State", 0, 100);
            ImGui::TableSetupColumn("Index", 0, 30);
            ImGui::TableHeadersRow();

            ImGui::TableNextRow();

            ImGui::TableNextColumn(); ImGui::Text("%s", entity_manager->GetEntityName(s_entity_id));
            ImGui::TableNextColumn(); ImGui::Text("%s", "Unknoiwn....");
            ImGui::TableNextColumn(); ImGui::Text("%d", s_entity_id);

            ImGui::EndTable();
        }
    }
    else
    {
        ImGui::TextDisabled("Invalid entity id...");
    }

    ImGui::End();
}

void DrawDebugRendersystem(bool& show_window, mono::RenderSystem* render_system)
{
    constexpr int flags =
        ImGuiWindowFlags_AlwaysAutoResize |
        ImGuiWindowFlags_NoResize;

    const mono::BufferStatus& buffer_status = mono::RenderSystem::GetBufferStatus();

    const std::unordered_map<const char*, mono::BufferDebug>& buffer_count = render_system->GetBufferCount();

    struct LocalLabelCount
    {
        const char* label;
        int current;
        int total;
    };

    std::vector<LocalLabelCount> buffer_debug_list;
    buffer_debug_list.reserve(buffer_count.size());

    for(const auto& pair : buffer_count)
    {
        buffer_debug_list.push_back({
            pair.first, pair.second.current, pair.second.total
        });
    }

    const auto sort_by_count = [](const LocalLabelCount& left, const LocalLabelCount& right) {
        return left.current > right.current;
    };
    std::sort(buffer_debug_list.begin(), buffer_debug_list.end(), sort_by_count);

    ImGui::Begin("Rendersystem", &show_window, flags);

    ImGui::TextDisabled(
        "Buffers | %d/%d | diff: %d",
        buffer_status.make_buffers,
        buffer_status.destroyed_buffers,
        buffer_status.make_buffers - buffer_status.destroyed_buffers);

    ImGui::Spacing();

    char buffer[256] = {};
    std::snprintf(buffer, std::size(buffer), "%d/%d", mono::RenderBufferImpl::s_counter, 2048);
    const float fraction = float(mono::RenderBufferImpl::s_counter) / 2048.0f;
    ImGui::ProgressBar(fraction, ImVec2(-FLT_MIN, 15.0f), buffer);

    ImGui::Spacing();

    for(const LocalLabelCount& label_count : buffer_debug_list)
        ImGui::Text("%s: %d (%d)", label_count.label, label_count.current, label_count.total);

    ImGui::Spacing();
    ImGui::Separator();

    ImGui::TextDisabled("Images");
    ImGui::Text("maked: %d", buffer_status.make_images);
    ImGui::Text("destroyed: %d", buffer_status.destroy_images);
    ImGui::Text("diff: %d", buffer_status.make_images - buffer_status.destroy_images);

    ImGui::End();
}


using namespace game;

class DebugUpdater::PlayerDebugHandler
{
public:
    PlayerDebugHandler(
        const bool& enabled, mono::TransformSystem* transform_system, mono::IEntityManager* entity_manager, mono::EventHandler* event_handler)
        : m_enabled(enabled)
        , m_transform_system(transform_system)
        , m_entity_manager(entity_manager)
        , m_event_handler(event_handler)
        , m_player_id(NO_ID)
    {
        using namespace std::placeholders;
        const event::MouseDownEventFunc mouse_down_func = std::bind(&PlayerDebugHandler::OnMouseDown, this, _1);
        const event::MouseUpEventFunc mouse_up_func = std::bind(&PlayerDebugHandler::OnMouseUp, this, _1);
        const event::MouseMotionEventFunc mouse_motion_func = std::bind(&PlayerDebugHandler::OnMouseMotion, this, _1);

        m_mouse_down_token = m_event_handler->AddListener(mouse_down_func);
        m_mouse_up_token = m_event_handler->AddListener(mouse_up_func);
        m_mouse_motion_token = m_event_handler->AddListener(mouse_motion_func);
    }

    ~PlayerDebugHandler()
    {
        m_event_handler->RemoveListener(m_mouse_down_token);
        m_event_handler->RemoveListener(m_mouse_up_token);
        m_event_handler->RemoveListener(m_mouse_motion_token);
    }

    mono::EventResult OnMouseDown(const event::MouseDownEvent& event)
    {
        if(!m_enabled)
            return mono::EventResult::PASS_ON;

        const math::Vector world_click = {event.world_x, event.world_y};
   
        uint32_t found_index = NO_ID;

        const auto check_if_in_bb = [&, this](const mono::TransformSystem::Component& component, uint32_t index)
        {
            const math::Quad world_bb = m_transform_system->GetWorldBoundingBox(index);
            const bool found_entity = math::PointInsideQuad(world_click, world_bb);
            if(found_entity)
                found_index = index;

            return found_entity;
        };
        m_transform_system->ForEachComponentBreak(check_if_in_bb);

        if(found_index != NO_ID)
        {
            const mono::Entity* found_entity = m_entity_manager->GetEntity(found_index);
            System::Log("Found id %u '%s'", found_index, found_entity->name);

            for(uint32_t component_hash : found_entity->components)
                System::Log("\t%s", component::ComponentNameFromHash(component_hash));

            m_player_id = found_index;
            m_previous_position = world_click;
        }
        return found_index != NO_ID ? mono::EventResult::HANDLED : mono::EventResult::PASS_ON;
    }

    mono::EventResult OnMouseUp(const event::MouseUpEvent& event)
    {
        m_player_id = NO_ID;
        return mono::EventResult::PASS_ON;
    }

    mono::EventResult OnMouseMotion(const event::MouseMotionEvent& event)
    {
        if(m_player_id != NO_ID)
        {
            const math::Vector world_position = { event.world_x, event.world_y };
            const math::Vector delta = world_position - m_previous_position;
            math::Matrix& transform = m_transform_system->GetTransform(m_player_id);
            math::Translate(transform, delta);

            m_transform_system->SetTransformState(m_player_id, mono::TransformState::CLIENT);

            m_previous_position = world_position;
        }

        return mono::EventResult::PASS_ON;
    }

    const bool& m_enabled;
    mono::TransformSystem* m_transform_system;
    mono::IEntityManager* m_entity_manager;
    mono::EventHandler* m_event_handler;

    mono::EventToken<event::MouseDownEvent> m_mouse_down_token;
    mono::EventToken<event::MouseUpEvent> m_mouse_up_token;
    mono::EventToken<event::MouseMotionEvent> m_mouse_motion_token;

    uint32_t m_player_id;
    math::Vector m_previous_position;
};

DebugUpdater::DebugUpdater(
    mono::SystemContext* system_context,
    mono::EventHandler* event_handler,
    mono::IRenderer* renderer)
    : m_event_handler(event_handler)
    , m_draw_debug_menu(false)
    , m_draw_trigger_input(false)
    , m_pause(false)
{
    m_render_system = system_context->GetSystem<mono::RenderSystem>();
    m_trigger_system = system_context->GetSystem<mono::TriggerSystem>();
    m_damage_system = system_context->GetSystem<DamageSystem>();
    m_logic_system = system_context->GetSystem<EntityLogicSystem>();
    m_world_state_system = system_context->GetSystem<WorldStateSystem>();
    m_mission_system = system_context->GetSystem<MissionSystem>();

    const event::KeyUpEventFunc key_up_func = [this, renderer](const event::KeyUpEvent& event) {
        if(!event.ctrl)
            return mono::EventResult::PASS_ON;

        if(event.key == Keycode::R)
            m_draw_debug_menu = !m_draw_debug_menu;
        else if(event.key == Keycode::T)
            m_draw_trigger_input = !m_draw_trigger_input;
        else if(event.key == Keycode::P)
            game::g_draw_debug_players = !game::g_draw_debug_players;
        else if(event.key == Keycode::O)
        {
            m_pause = !m_pause;
            m_event_handler->DispatchEvent(event::PauseEvent(m_pause)); 
        }
        else if(event.key == Keycode::L && event.ctrl)
            renderer->ToggleLighting();

        return mono::EventResult::HANDLED;
    };
    m_keyup_token = m_event_handler->AddListener(key_up_func);

    mono::TransformSystem* transform_system = system_context->GetSystem<mono::TransformSystem>();
    m_entity_manager = system_context->GetSystem<mono::IEntityManager>();
    m_player_debug_handler = std::make_unique<PlayerDebugHandler>(game::g_draw_debug_players, transform_system, m_entity_manager, event_handler);

    const mono::TriggerCallback on_trigger_emitted = [this](uint32_t trigger_hash) {
        m_emitted_triggers.push_back({ trigger_hash, 0.0f });
        if(m_emitted_triggers.size() > emitted_triggers::max_entries)
            m_emitted_triggers.pop_front();
    };
    m_global_trigger_callback_id = m_trigger_system->RegisterGlobalTriggerCallback(on_trigger_emitted);
}

DebugUpdater::~DebugUpdater()
{
    m_event_handler->RemoveListener(m_keyup_token);
    m_trigger_system->RemoveGlobalTriggerCallback(m_global_trigger_callback_id);
}

void DebugUpdater::Update(const mono::UpdateContext& update_context)
{
    m_counter++;
    m_frame_times.Push(update_context.delta_s_raw);

    for(EmittedTrigger& emitted_trigger : m_emitted_triggers)
        emitted_trigger.age_s += update_context.delta_s_raw;

    while(!m_emitted_triggers.empty() && m_emitted_triggers.front().age_s > emitted_triggers::show_time_s)
        m_emitted_triggers.pop_front();
}

void DebugUpdater::Draw(mono::IRenderer& renderer) const
{
    if(m_draw_debug_menu)
        DrawDebugMenu(m_logic_system, m_event_handler, m_counter.Fps(), m_counter.Delta());

    if(m_draw_trigger_input)
        DrawTriggerInput(m_draw_trigger_input, m_trigger_system);

    if(game::g_draw_debug_frametimes)
        DrawFrameTimes(game::g_draw_debug_frametimes, m_frame_times);

    if(game::g_draw_world_state)
        DrawWorldState(game::g_draw_world_state, m_world_state_system);

    if(game::g_draw_missions)
        DrawMissions(game::g_draw_missions, m_mission_system, m_world_state_system);

    if(game::g_draw_emitted_triggers && !m_emitted_triggers.empty())
        DrawEmittedTriggers(m_emitted_triggers);

    if(game::g_draw_debug_players)
        DrawDebugPlayers(game::g_draw_debug_players, m_damage_system, m_event_handler);

    if(game::g_draw_entity_introspection)
        DrawDebugEntityIntrospection(game::g_draw_entity_introspection, m_entity_manager);

    if(game::g_draw_rendersystem)
    {
        DrawDebugRendersystem(game::g_draw_rendersystem, m_render_system);
    }
}

math::Quad DebugUpdater::BoundingBox() const
{
    return math::InfQuad;
}
