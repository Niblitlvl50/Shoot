
#include "MissionSystem.h"
#include "TriggerSystem/TriggerSystem.h"
#include "World/WorldStateSystem.h"
#include "Player/PlayerConfig.h"
#include "Player/PlayerInfo.h"

#include "EntitySystem/IEntityManager.h"
#include "System/File.h"
#include "System/Hash.h"
#include "System/System.h"
#include "TransformSystem/TransformSystem.h"
#include "Util/Algorithm.h"
#include "Util/Random.h"

#include "nlohmann/json.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

namespace
{
    constexpr uint32_t NO_CALLBACK_SET = std::numeric_limits<uint32_t>::max();

    std::string TimeKey(const std::string& world_state_key)
    {
        return world_state_key + ".time_ms";
    }
}

namespace game
{
    static bool operator==(const game::MissionTrackerComponent& left, const game::MissionTrackerComponent& right)
    {
        return left.entity_id == right.entity_id;
    }

    static bool operator==(const game::MissionActivationComponent& left, const game::MissionActivationComponent& right)
    {
        return left.entity_id == right.entity_id;
    }
}

using namespace game;

MissionSystem::MissionSystem(
    mono::IEntityManager* entity_manager,
    mono::TransformSystem* transform_system,
    mono::TriggerSystem* trigger_system,
    WorldStateSystem* world_state_system)
    : m_entity_manager(entity_manager)
    , m_transform_system(transform_system)
    , m_trigger_system(trigger_system)
    , m_world_state_system(world_state_system)
{
    game::PlayerConfig player_config;
    game::LoadPlayerConfig("res/configs/player_config.json", player_config);
    m_max_experience = player_config.max_experience;

    file::FilePtr config_file = file::OpenAsciiFile("res/configs/mission_config.json");
    if(config_file)
    {
        const std::vector<byte>& file_data = file::FileRead(config_file);
        const nlohmann::json& json = nlohmann::json::parse(file_data);
        m_spawnable_missions = json["missions"];
        m_global_missions = json.value("global_missions", std::vector<std::string>());
    }
}

const char* MissionSystem::Name() const
{
    return "missionsystem";
}

void MissionSystem::Sync()
{
    m_mission_status_events.clear();
}

void MissionSystem::Update(const mono::UpdateContext& update_context)
{
    // Done here and not when the data is set, so the status events reach the hud.
    for(MissionTrackerComponent& mission_tracker : m_mission_trackers)
    {
        if(mission_tracker.world_state_key.empty())
            continue;

        if(mission_tracker.restore_from_world_state)
        {
            mission_tracker.restore_from_world_state = false;
            RestoreFromWorldState(mission_tracker);
        }
        else
        {
            FollowWorldState(mission_tracker);
        }
    }

    for(MissionTrackerComponent& mission_tracker : m_mission_trackers)
    {
        const bool starts_by_itself = (mission_tracker.activated_trigger == hash::NO_HASH && mission_tracker.world_state_key.empty());
        if(mission_tracker.status == MissionStatus::Inactive && starts_by_itself)
        {
            HandleMissionActivated(mission_tracker.entity_id);
            continue;
        }

        if(mission_tracker.status != MissionStatus::Active || !mission_tracker.time_based)
            continue;

        mission_tracker.time_s -= update_context.delta_s;

        if(mission_tracker.time_s <= 0.0f)
        {
            if(mission_tracker.fail_on_timeout)
                HandleMissionFailed(mission_tracker.entity_id, true);
            else
                HandleMissionCompleted(mission_tracker.entity_id, true);
        }
    }
}

void MissionSystem::ActivateMission()
{
    if(m_mission_locations.empty())
        return;
 
    if(m_spawnable_missions.empty())
        return;

    const int picked_index = mono::RandomInt(0, m_mission_locations.size() -1);
    const MissionLocation& mission_location = m_mission_locations[picked_index];
    const math::Vector& world_position = m_transform_system->GetWorldPosition(mission_location.entity_id);

    // Just the first mission for now
    const std::string& selected_mission = m_spawnable_missions.front();
    const std::vector<mono::Entity>& spawned_entities = m_entity_manager->SpawnEntityCollection(selected_mission.c_str());

    // This should position the entities at the mission point.
    for(const mono::Entity& entity : spawned_entities)
    {
        math::Matrix& transform = m_transform_system->GetTransform(entity.id);
        math::Translate(transform, world_position);
    }
}

void MissionSystem::Begin()
{
    m_global_mission_entities.clear();

    for(const std::string& mission_file : m_global_missions)
    {
        if(!file::Exists(mission_file.c_str()))
        {
            System::Log("MissionSystem|Global mission '%s' doesn't exist.", mission_file.c_str());
            continue;
        }

        const std::vector<mono::Entity> spawned_entities = m_entity_manager->SpawnEntityCollection(mission_file.c_str());
        for(const mono::Entity& entity : spawned_entities)
            m_global_mission_entities.push_back(entity.id);
    }
}

const std::vector<MissionTrackerComponent>& MissionSystem::GetMissions() const
{
    return m_mission_trackers;
}

const std::vector<MissionWorldStateReset>* MissionSystem::GetWorldStateResets(uint32_t entity_id) const
{
    const auto it = m_world_state_resets.find(entity_id);
    return (it != m_world_state_resets.end()) ? &it->second : nullptr;
}

const MissionRewardComponent* MissionSystem::GetReward(uint32_t entity_id) const
{
    const auto it = m_mission_rewards.find(entity_id);
    return (it != m_mission_rewards.end()) ? &it->second : nullptr;
}

bool MissionSystem::IsGlobalMission(uint32_t entity_id) const
{
    return std::find(m_global_mission_entities.begin(), m_global_mission_entities.end(), entity_id) != m_global_mission_entities.end();
}

void MissionSystem::DebugActivate(uint32_t entity_id)
{
    if(GetComponentById(entity_id))
        HandleMissionActivated(entity_id);
}

void MissionSystem::DebugComplete(uint32_t entity_id)
{
    if(GetComponentById(entity_id))
        HandleMissionCompleted(entity_id, true);
}

void MissionSystem::DebugFail(uint32_t entity_id)
{
    if(GetComponentById(entity_id))
        HandleMissionFailed(entity_id, true);
}

const std::vector<MissionStatusEvent>& MissionSystem::GetMissionStatusEvents() const
{
    return m_mission_status_events;
}

void MissionSystem::AllocateMission(uint32_t entity_id)
{
    MissionTrackerComponent component;
    component.entity_id = entity_id;

    component.time_based = false;
    component.time_s = 0.0f;
    component.total_duration_s = 0.0f;
    component.fail_on_timeout = false;
    component.replayable = false;

    component.activated_trigger = hash::NO_HASH;
    component.completed_trigger = hash::NO_HASH;
    component.failed_trigger = hash::NO_HASH;

    component.activated_callback_id = NO_CALLBACK_SET;
    component.completed_callback_id = NO_CALLBACK_SET;
    component.failed_callback_id = NO_CALLBACK_SET;

    component.status = MissionStatus::Inactive;
    component.restore_from_world_state = false;
    component.last_world_state_value = 0;

    m_mission_trackers.push_back(component);
}

void MissionSystem::ReleaseMission(uint32_t entity_id)
{
    MissionTrackerComponent* component = GetComponentById(entity_id);
    if(!component)
        return;

    // The level is ending, or the mission is removed, keep the time it has left for the next level.
    StoreTime(*component);
    RemoveTriggerCallbacks(*component);

    mono::remove(m_mission_trackers, *component);
}

void MissionSystem::SetMissionData(
    uint32_t entity_id,
    const std::string& name,
    const std::string& description,
    bool time_based,
    float time_s,
    bool fail_on_timeout,
    bool replayable)
{
    MissionTrackerComponent* component = GetComponentById(entity_id);
    if(!component)
        return;

    component->name = name;
    component->description = description;
    component->time_based = time_based;
    component->time_s = time_s;
    component->total_duration_s = time_s;
    component->fail_on_timeout = fail_on_timeout;
    component->replayable = replayable;
}

void MissionSystem::SetMissionTriggers(uint32_t entity_id, uint32_t activated_trigger, uint32_t completed_trigger, uint32_t failed_trigger)
{
    MissionTrackerComponent* component = GetComponentById(entity_id);
    if(!component)
        return;

    RemoveTriggerCallbacks(*component);

    component->activated_trigger = activated_trigger;
    component->completed_trigger = completed_trigger;
    component->failed_trigger = failed_trigger;

    if(component->activated_trigger != hash::NO_HASH)
    {
        const mono::TriggerCallback activated_callback = [this, entity_id](uint32_t trigger_id) {
            HandleMissionActivated(entity_id);
        };
        component->activated_callback_id = m_trigger_system->RegisterTriggerCallback(component->activated_trigger, activated_callback, entity_id);
    }

    if(component->completed_trigger != hash::NO_HASH)
    {
        const mono::TriggerCallback completed_callback = [this, entity_id](uint32_t trigger_id) {
            HandleMissionCompleted(entity_id, false);
        };
        component->completed_callback_id = m_trigger_system->RegisterTriggerCallback(component->completed_trigger, completed_callback, entity_id);
    }

    if(component->failed_trigger != hash::NO_HASH)
    {
        const mono::TriggerCallback failed_callback = [this, entity_id](uint32_t trigger_id) {
            HandleMissionFailed(entity_id, false);
        };
        component->failed_callback_id = m_trigger_system->RegisterTriggerCallback(component->failed_trigger, failed_callback, entity_id);
    }
}

void MissionSystem::SetMissionWorldStateKey(uint32_t entity_id, const std::string& world_state_key)
{
    MissionTrackerComponent* component = GetComponentById(entity_id);
    if(!component)
        return;

    component->world_state_key = world_state_key;
    component->restore_from_world_state = !world_state_key.empty();
}

void MissionSystem::RemoveTriggerCallbacks(MissionTrackerComponent& component)
{
    if(component.activated_callback_id != NO_CALLBACK_SET)
        m_trigger_system->RemoveTriggerCallback(component.activated_trigger, component.activated_callback_id, component.entity_id);

    if(component.completed_callback_id != NO_CALLBACK_SET)
        m_trigger_system->RemoveTriggerCallback(component.completed_trigger, component.completed_callback_id, component.entity_id);

    if(component.failed_callback_id != NO_CALLBACK_SET)
        m_trigger_system->RemoveTriggerCallback(component.failed_trigger, component.failed_callback_id, component.entity_id);

    component.activated_callback_id = NO_CALLBACK_SET;
    component.completed_callback_id = NO_CALLBACK_SET;
    component.failed_callback_id = NO_CALLBACK_SET;
    component.activated_trigger = hash::NO_HASH;
    component.completed_trigger = hash::NO_HASH;
    component.failed_trigger = hash::NO_HASH;
}

bool MissionSystem::IsTimeBasedMission(uint32_t entity_id) const
{
    const MissionTrackerComponent* component = GetComponentById(entity_id);
    if(!component)
        return false;

    return component->time_based;
}

MissionTime MissionSystem::GetMissionTime(uint32_t entity_id) const
{
    MissionTime mission_time;
    mission_time.current_time_s = 0.0f;
    mission_time.total_duration_s = 0.0f;
 
    const MissionTrackerComponent* component = GetComponentById(entity_id);
    if(component)
    {
        mission_time.current_time_s = component->time_s;
        mission_time.total_duration_s = component->total_duration_s;
    }

    return mission_time;
}

void MissionSystem::AllocateMissionLocation(uint32_t entity_id)
{
    MissionLocation component;
    component.entity_id = entity_id;
    m_mission_locations.push_back(component);
}

void MissionSystem::ReleaseMissionLocation(uint32_t entity_id)
{
    const auto remove_on_id = [entity_id](const MissionLocation& component) {
        return entity_id == component.entity_id;
    };
    mono::remove_if(m_mission_locations, remove_on_id);
}

void MissionSystem::AllocateMissionActivator(uint32_t entity_id)
{
    MissionActivationComponent component;
    component.entity_id = entity_id;
    component.trigger = hash::NO_HASH;
    component.trigger_callback_id = NO_CALLBACK_SET;

    m_mission_activators.push_back(component);
}

void MissionSystem::ReleaseMissionActivator(uint32_t entity_id)
{
    MissionActivationComponent* component = GetActivationComponentById(entity_id);
    if(!component)
        return;

    if(component->trigger_callback_id != NO_CALLBACK_SET)
        m_trigger_system->RemoveTriggerCallback(component->trigger, component->trigger_callback_id, entity_id);

    mono::remove(m_mission_activators, *component);
}

void MissionSystem::SetMissionActivatorData(uint32_t entity_id, uint32_t activation_trigger, bool do_once)
{
    MissionActivationComponent* component = GetActivationComponentById(entity_id);
    if(!component)
        return;

    component->trigger = activation_trigger;
    component->do_once = do_once;

    if(component->trigger != hash::NO_HASH)
    {
        const mono::TriggerCallback activated_callback = [this](uint32_t trigger_id) {
            ActivateMission();

            // if do once, deactivate trigger here.
        };
        component->trigger_callback_id = m_trigger_system->RegisterTriggerCallback(component->trigger, activated_callback, entity_id);
    }
}

void MissionSystem::AllocateMissionWorldStateReset(uint32_t entity_id)
{
    m_world_state_resets[entity_id].emplace_back();
}

void MissionSystem::ReleaseMissionWorldStateReset(uint32_t entity_id)
{
    m_world_state_resets.erase(entity_id);
}

void MissionSystem::SetMissionWorldStateResetData(uint32_t entity_id, const std::string& key, int value)
{
    const auto it = m_world_state_resets.find(entity_id);
    if(it == m_world_state_resets.end() || it->second.empty())
        return;

    // The data is for the one allocated last.
    MissionWorldStateReset& reset = it->second.back();
    reset.key = key;
    reset.value = value;
}

void MissionSystem::AllocateMissionReward(uint32_t entity_id)
{
    MissionRewardComponent component;
    component.chips = 0;
    component.rubble = 0;
    component.experience = 0;

    m_mission_rewards[entity_id] = component;
}

void MissionSystem::ReleaseMissionReward(uint32_t entity_id)
{
    m_mission_rewards.erase(entity_id);
}

void MissionSystem::SetMissionRewardData(uint32_t entity_id, int chips, int rubble, int experience)
{
    const auto it = m_mission_rewards.find(entity_id);
    if(it == m_mission_rewards.end())
        return;

    MissionRewardComponent& component = it->second;
    component.chips = chips;
    component.rubble = rubble;
    component.experience = experience;
}

void MissionSystem::GiveReward(uint32_t entity_id)
{
    const auto it = m_mission_rewards.find(entity_id);
    if(it == m_mission_rewards.end())
        return;

    MissionRewardComponent& component = it->second;

    for(game::PlayerInfo& player_info : game::g_players)
    {
        if(player_info.player_state == game::PlayerState::NOT_SPAWNED)
            continue;

        game::PersistentPlayerData& data = player_info.persistent_data;
        data.chips += component.chips;
        data.rubble += component.rubble;
        data.experience = std::clamp(data.experience + component.experience, 0, m_max_experience);
    }
}

const MissionTrackerComponent* MissionSystem::GetComponentById(uint32_t entity_id) const
{
    return const_cast<MissionSystem*>(this)->GetComponentById(entity_id);
}

MissionTrackerComponent* MissionSystem::GetComponentById(uint32_t entity_id)
{
    const auto find_by_id = [entity_id](const MissionTrackerComponent& mission_tracker) {
        return mission_tracker.entity_id == entity_id;
    };
    return mono::find_if(m_mission_trackers, find_by_id);
}

MissionActivationComponent* MissionSystem::GetActivationComponentById(uint32_t entity_id)
{
    const auto find_by_id = [entity_id](const MissionActivationComponent& mission_activator) {
        return mission_activator.entity_id == entity_id;
    };
    return mono::find_if(m_mission_activators, find_by_id);
}

void MissionSystem::HandleMissionActivated(uint32_t entity_id)
{
    MissionTrackerComponent* component = GetComponentById(entity_id);
    if(component->status == MissionStatus::Active)
        return;

    const bool is_finished = (component->status == MissionStatus::Completed || component->status == MissionStatus::Failed);
    if(is_finished && !component->replayable)
        return;

    // A replay starts over with the full time, and with whatever the mission resets.
    component->time_s = component->total_duration_s;
    component->status = MissionStatus::Active;

    const auto resets_it = m_world_state_resets.find(entity_id);
    if(resets_it != m_world_state_resets.end())
    {
        for(const MissionWorldStateReset& reset : resets_it->second)
        {
            if(!reset.key.empty())
                m_world_state_system->SetInt(reset.key, reset.value);
        }
    }

    m_mission_status_events.push_back({ entity_id, component->status });
    StoreStatus(*component);

    System::Log("MissionSystem|Mission Activated! %s (%s)", component->name.c_str(), component->description.c_str());
}

void MissionSystem::HandleMissionCompleted(uint32_t entity_id, bool emit_success_event)
{
    MissionTrackerComponent* component = GetComponentById(entity_id);
    if(component->status == MissionStatus::Inactive)
        return;

    if(component->status == MissionStatus::Completed || component->status == MissionStatus::Failed)
        return;

    component->status = MissionStatus::Completed;
    if(emit_success_event)
        m_trigger_system->EmitTrigger(component->completed_trigger);

    GiveReward(entity_id);

    m_mission_status_events.push_back({ entity_id, component->status });
    StoreStatus(*component);
    System::Log("MissionSystem|Mission Completed! %s (%s)", component->name.c_str(), component->description.c_str());
}

void MissionSystem::HandleMissionFailed(uint32_t entity_id, bool emit_failure_event)
{
    MissionTrackerComponent* component = GetComponentById(entity_id);
    if(component->status >= MissionStatus::Failed)
        return;

    component->status = MissionStatus::Failed;

    if(emit_failure_event)
        m_trigger_system->EmitTrigger(component->failed_trigger);

    m_mission_status_events.push_back({ entity_id, component->status });
    StoreStatus(*component);
    System::Log("MissionSystem|Mission Failed! %s (%s)", component->name.c_str(), component->description.c_str());
}

void MissionSystem::RestoreFromWorldState(MissionTrackerComponent& component)
{
    const int stored_status = m_world_state_system->GetInt(component.world_state_key);
    component.last_world_state_value = stored_status;

    if(stored_status < int(MissionStatus::Inactive) || stored_status > int(MissionStatus::Failed))
        return;

    // Set directly, it's a mission that continues and not one that starts, finishes or fails again.
    component.status = MissionStatus(stored_status);

    if(component.status == MissionStatus::Active)
    {
        const std::string time_key = TimeKey(component.world_state_key);
        if(component.time_based && m_world_state_system->Has(time_key))
            component.time_s = float(m_world_state_system->GetInt(time_key)) / 1000.0f;

        m_mission_status_events.push_back({ component.entity_id, component.status });
        System::Log("MissionSystem|Mission Continued! %s (%s)", component.name.c_str(), component.description.c_str());
    }
}

void MissionSystem::FollowWorldState(MissionTrackerComponent& component)
{
    const int value = m_world_state_system->GetInt(component.world_state_key);
    if(value == component.last_world_state_value)
        return;

    component.last_world_state_value = value;
    if(value == int(component.status))
        return;

    // Changed by something else, a world state component for example. Emits the triggers so anything
    // listening to the mission's triggers hears about it as well.
    switch(MissionStatus(value))
    {
    case MissionStatus::Inactive:
        component.status = MissionStatus::Inactive;
        break;
    case MissionStatus::Active:
        HandleMissionActivated(component.entity_id);
        break;
    case MissionStatus::Completed:
        HandleMissionCompleted(component.entity_id, true);
        break;
    case MissionStatus::Failed:
        HandleMissionFailed(component.entity_id, true);
        break;
    default:
        System::Log("MissionSystem|'%s' has the unknown status %d in the world state.", component.world_state_key.c_str(), value);
        break;
    }
}

void MissionSystem::StoreStatus(MissionTrackerComponent& component)
{
    if(component.world_state_key.empty())
        return;

    m_world_state_system->SetInt(component.world_state_key, int(component.status));
    component.last_world_state_value = int(component.status);
    StoreTime(component);
}

void MissionSystem::StoreTime(const MissionTrackerComponent& component)
{
    if(component.world_state_key.empty() || !component.time_based || component.status != MissionStatus::Active)
        return;

    // The world state only has bools and ints.
    const int time_ms = int(std::lround(std::max(component.time_s, 0.0f) * 1000.0f));
    m_world_state_system->SetInt(TimeKey(component.world_state_key), time_ms);
}
