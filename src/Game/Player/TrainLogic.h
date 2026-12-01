
#pragma once

#include "MonoFwd.h"
#include "Math/Vector.h"
#include "StateMachine.h"
#include "System/Audio.h"
#include "EventHandler/EventToken.h"
#include "Events/EventFwd.h"
#include "Physics/PhysicsFwd.h"

#include "Entity/IEntityLogic.h"
#include "PlayerAbilities.h"
#include "PlayerConfig.h"
#include "Pickups/PickupTypes.h"
#include "Controllers/TrainGamepadController.h"
#include "Controllers/TrainKeyboardController.h"

#include <memory>

namespace game
{
    struct PlayerInfo;

    class TrainLogic : public IEntityLogic
    {
    public:

        TrainLogic(
            uint32_t entity_id,
            PlayerInfo* player_info,
            const PlayerConfig& config,
            mono::InputSystem* input_system,
            mono::EventHandler* event_handler,
            mono::SystemContext* system_context);

        ~TrainLogic();

        void DrawDebugInfo(class IDebugDrawer* debug_drawer) const override;
        const char* GetDebugCategory() const override;
        void Update(const mono::UpdateContext& update_context) override;


        void UpdateController(const mono::UpdateContext& update_context);
        void UpdatePlayerInfo(uint32_t timestamp);
        void UpdateAnimation(const mono::UpdateContext& update_context, float aim_direction, const math::Vector& world_position, const math::Vector& player_velocity);
        void UpdateSteamSound(const mono::UpdateContext& update_context);
        void UpdateTrainEffects(const mono::UpdateContext& update_context);

        void HandlePickup(PickupType type, int meta_data);

        void TriggerHookshot();
        void ReleaseHookshot();

        void Throw(float throw_force);
        void ThrowAction();
        void PickupDrop();
        bool HoldingPickup() const; 

        // Inputs are 0-1 (trigger values); the throttle holds its value when both are zero.
        void AdjustThrottle(float raise_input, float lower_input, float delta_s);
        void ToggleDirection();
        void Honk();
        void Decouple();
        void SetLoadHeld(bool held);

        void ApplyImpulse(const math::Vector& force);
        void ApplyForce(const math::Vector& force);
        void SetVelocity(const math::Vector& velocity);

        void RespawnPlayer();
        void TogglePauseGame();

        void ToDefault();
        void DefaultState(const mono::UpdateContext& update_context);

        void ToDead();
        void DeadState(const mono::UpdateContext& update_context);
        void ExitDead();

        const uint32_t m_entity_id;
        PlayerInfo* m_player_info;
        PlayerConfig m_config;
        TrainGamepadController m_gamepad_controller;
        TrainKeyboardController m_keyboard_controller;
        mono::EventHandler* m_event_handler;

        // Mirrors the game's pause state (kept in sync from pause events, so it's also
        // right when something else, like the pause screen's Close, unpauses the game).
        bool m_pause;
        mono::EventToken<event::PauseEvent> m_pause_token;
        bool m_reverse;
        float m_throttle;

        enum class TrainStates
        {
            DEFAULT,
            DEAD,
        };

        using TrainStateMachine = StateMachine<TrainStates, const mono::UpdateContext&>;
        TrainStateMachine m_state;

        float m_aim_direction;
        float m_aim_target;
        float m_aim_velocity;
        math::Vector m_aim_screen_position;

        float m_steam_pitch;
        float m_steam_pitch_velocity;

        float m_smoke_timer_s;
        float m_grind_timer_s;

        float m_grind_volume;
        float m_grind_volume_velocity;

        int m_idle_anim_id;
        int m_run_anim_id;
        int m_run_up_anim_id;
        int m_death_anim_id;

        std::unique_ptr<class TrainSmokeEffect> m_smoke_effect;
        std::unique_ptr<class WheelGrindEffect> m_grind_effect;

        audio::ISoundPtr m_drop_box_sound;
        audio::ISoundPtr m_pickup_box_sound;
        audio::ISoundPtr m_horn_sound;
        audio::ISoundPtr m_steam_loop_sound;
        audio::ISoundPtr m_grind_sound;
        audio::ISoundPtr m_direction_change_sound;

        mono::TransformSystem* m_transform_system;
        mono::InputSystem* m_input_system;
        mono::PhysicsSystem* m_physics_system;
        mono::RenderSystem* m_render_system;
        mono::SpriteSystem* m_sprite_system;
        mono::LightSystem* m_light_system;
        mono::IEntityManager* m_entity_system;
        class DamageSystem* m_damage_system;
        class PickupSystem* m_pickup_system;
        class InteractionSystem* m_interaction_system;
        class EntityLogicSystem* m_logic_system;
        class TargetSystem* m_target_system;
        class PathFollowerSystem* m_path_follower_system;
        class RailwaySystem* m_railway_system;
        class TrainCarSystem* m_train_car_system;
        class TrainZoneSystem* m_train_zone_system;
        class BoidSystem* m_boid_system;

        mono::InputContext* m_input_context;

        uint32_t m_picked_up_id;
        mono::IConstraint* m_pickup_constraint;
        float m_pickup_mass;

        std::unique_ptr<class Hookshot> m_hookshot;
    };
}
