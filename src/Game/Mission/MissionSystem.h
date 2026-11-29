
#pragma once

#include "MonoFwd.h"
#include "IGameSystem.h"

#include <vector>
#include <string>
#include <cstdint>
#include <unordered_map>

namespace game
{
    // Stored as these ints in the world state, see MissionTrackerComponent::world_state_key.
    enum class MissionStatus
    {
        Inactive = 0,
        Active = 1,
        Completed = 2,
        Failed = 3,
    };

    struct MissionTrackerComponent
    {
        std::string name;
        std::string description;

        bool time_based;
        float time_s;
        float total_duration_s;
        bool fail_on_timeout;

        // A replayable mission goes active again when it's activated after it's been completed or failed.
        bool replayable;

        // From the mission triggers component, the tracker follows them and emits completed and failed
        // when it times out.
        uint32_t activated_trigger;
        uint32_t completed_trigger;
        uint32_t failed_trigger;

        // From the mission world state component. The status is kept in the world state under the key,
        // as the int of MissionStatus, and the time left of a time based mission under key.time_ms. The
        // tracker writes it when the status changes and follows it when something else changes it, so a
        // mission continues where it was in the next level.
        std::string world_state_key;

        // Internal data
        bool restore_from_world_state;
        int last_world_state_value;
        MissionStatus status;
        uint32_t entity_id;
        uint32_t activated_callback_id;
        uint32_t completed_callback_id;
        uint32_t failed_callback_id;
    };

    struct MissionActivationComponent
    {
        uint32_t trigger;
        bool do_once;

        // Internal
        uint32_t entity_id;
        uint32_t trigger_callback_id;
    };

    // Lives on the same entity as a mission tracker, gives every spawned player the reward when that mission completes.
    struct MissionRewardComponent
    {
        int chips;
        int rubble;
        int experience;
    };

    // Lives on the same entity as a mission tracker, sets a world state int when the mission starts,
    // the first time or as a replay, but not when it continues in another level. Used to reset what the
    // mission counts or checks. An entity can have several.
    struct MissionWorldStateReset
    {
        std::string key;
        int value = 0;
    };

    struct MissionLocation
    {
        // Internal
        uint32_t entity_id;
    };

    struct MissionStatusEvent
    {
        uint32_t mission_id;
        MissionStatus status;
    };

    struct MissionTime
    {
        float total_duration_s;
        float current_time_s;
    };

    class MissionSystem : public mono::IGameSystem
    {
    public:

        MissionSystem(
            mono::IEntityManager* entity_manager,
            mono::TransformSystem* transform_system,
            mono::TriggerSystem* trigger_system,
            class WorldStateSystem* world_state_system);
        const char* Name() const override;

        // Spawns the global missions from mission_config.json, so they are in every level. Give their
        // trackers a world state key, or they start over in each level.
        void Begin() override;
        void Sync() override;
        void Update(const mono::UpdateContext& update_context) override;

        void ActivateMission();
        const std::vector<MissionStatusEvent>& GetMissionStatusEvents() const;

        void AllocateMission(uint32_t entity_id);
        void ReleaseMission(uint32_t entity_id);
        void SetMissionData(
            uint32_t entity_id,
            const std::string& name,
            const std::string& description,
            bool time_based,
            float time_s,
            bool fail_on_timeout,
            bool replayable);

        // The mission triggers component, NO_HASH for all three removes them. A tracker without an
        // activated trigger or a world state key activates as soon as it's loaded.
        void SetMissionTriggers(uint32_t entity_id, uint32_t activated_trigger, uint32_t completed_trigger, uint32_t failed_trigger);

        // The mission world state component, an empty key removes it.
        void SetMissionWorldStateKey(uint32_t entity_id, const std::string& world_state_key);

        bool IsTimeBasedMission(uint32_t entity_id) const;
        MissionTime GetMissionTime(uint32_t entity_id) const;

        void AllocateMissionLocation(uint32_t entity_id);
        void ReleaseMissionLocation(uint32_t entity_id);

        void AllocateMissionActivator(uint32_t entity_id);
        void ReleaseMissionActivator(uint32_t entity_id);
        void SetMissionActivatorData(uint32_t entity_id, uint32_t activation_trigger, bool do_once);

        // Each Allocate call appends one, the following Set...Data call fills in the one just added.
        // Release removes all of them.
        void AllocateMissionWorldStateReset(uint32_t entity_id);
        void ReleaseMissionWorldStateReset(uint32_t entity_id);
        void SetMissionWorldStateResetData(uint32_t entity_id, const std::string& key, int value);

        void AllocateMissionReward(uint32_t entity_id);
        void ReleaseMissionReward(uint32_t entity_id);
        void SetMissionRewardData(uint32_t entity_id, int chips, int rubble, int experience);

        const MissionTrackerComponent* GetComponentById(uint32_t entity_id) const;

        // For the mission debugger.
        const std::vector<MissionTrackerComponent>& GetMissions() const;
        const std::vector<MissionWorldStateReset>* GetWorldStateResets(uint32_t entity_id) const;
        const MissionRewardComponent* GetReward(uint32_t entity_id) const;
        bool IsGlobalMission(uint32_t entity_id) const;

        // Forces a mission's status, as if its trigger fired.
        void DebugActivate(uint32_t entity_id);
        void DebugComplete(uint32_t entity_id);
        void DebugFail(uint32_t entity_id);

    private:

        MissionTrackerComponent* GetComponentById(uint32_t entity_id);
        MissionActivationComponent* GetActivationComponentById(uint32_t entity_id);

        void HandleMissionActivated(uint32_t entity_id);
        void HandleMissionCompleted(uint32_t entity_id, bool emit_success_event);
        void HandleMissionFailed(uint32_t entity_id, bool emit_failure_event);
        void GiveReward(uint32_t entity_id);

        void RemoveTriggerCallbacks(MissionTrackerComponent& component);
        void RestoreFromWorldState(MissionTrackerComponent& component);
        void FollowWorldState(MissionTrackerComponent& component);
        void StoreStatus(MissionTrackerComponent& component);
        void StoreTime(const MissionTrackerComponent& component);

        mono::IEntityManager* m_entity_manager;
        mono::TransformSystem* m_transform_system;
        mono::TriggerSystem* m_trigger_system;
        class WorldStateSystem* m_world_state_system;

        std::vector<std::string> m_spawnable_missions;
        std::vector<std::string> m_global_missions;
        std::vector<uint32_t> m_global_mission_entities;

        std::vector<MissionTrackerComponent> m_mission_trackers;
        std::vector<MissionStatusEvent> m_mission_status_events;

        std::vector<MissionLocation> m_mission_locations;
        std::vector<MissionActivationComponent> m_mission_activators;
        std::unordered_map<uint32_t, MissionRewardComponent> m_mission_rewards;
        std::unordered_map<uint32_t, std::vector<MissionWorldStateReset>> m_world_state_resets;

        // Player experience above this breaks the level lookup, so rewards are capped at it.
        int m_max_experience;
    };
}
