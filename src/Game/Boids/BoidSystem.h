
#pragma once

#include "MonoFwd.h"
#include "IGameSystem.h"
#include "Math/Vector.h"

#include <cstdint>
#include <unordered_map>
#include <vector>

namespace game
{
    // Ambient swarms, like bats and birds. The entity with the swarm component leads, it flies to random
    // points around where it was placed, and the members picked in the editor flock after it. Neither the
    // leader nor the members have physics, their transforms are moved directly, so they fly over everything.
    class BoidSystem : public mono::IGameSystem
    {
    public:

        BoidSystem(mono::IEntityManager* entity_manager, mono::TransformSystem* transform_system, mono::SpriteSystem* sprite_system);

        void AllocateSwarm(uint32_t leader_entity_id);
        void ReleaseSwarm(uint32_t leader_entity_id);

        // The members are uuids, looked up when the swarm starts. The leader wanders inside wander_radius
        // around where it is when the swarm starts, speed is meters per second.
        void SetSwarmData(uint32_t leader_entity_id, const std::vector<uint32_t>& member_uuids, float wander_radius, float speed);

        // Every swarm flees from position, the members and leaders within radius are pushed away, harder the
        // closer they are, and it fades out over duration_s. An explosion or a gunshot for example.
        void AddScare(const math::Vector& position, float radius, float duration_s);

        const char* Name() const override;
        void Update(const mono::UpdateContext& update_context) override;
        void Reset() override;

    private:

        struct Member
        {
            uint32_t entity_id;
            math::Vector position;
            math::Vector velocity;
            float wobble_phase;
        };

        struct Swarm
        {
            std::vector<uint32_t> member_uuids;
            float wander_radius = 1.0f;
            float speed = 1.0f;

            // Internal, set up when the swarm starts.
            bool started = false;
            math::Vector home_position;
            math::Vector leader_position;
            math::Vector leader_velocity;
            math::Vector target_position;
            std::vector<Member> members;
        };

        void StartSwarm(uint32_t leader_entity_id, Swarm& swarm);
        void PickNewTarget(Swarm& swarm);

        // The push away from the scares at position, zero when there are none near. Fear is how scared it
        // is, from 0 to 1, it lets members fly faster to get away.
        math::Vector ScareForce(const math::Vector& position, float& out_fear) const;
        void UpdateLeader(uint32_t leader_entity_id, Swarm& swarm, float delta_s);
        void UpdateMembers(Swarm& swarm, float delta_s);
        void FlipSprite(uint32_t entity_id, const math::Vector& velocity);
        void DrawDebugInfo() const;

        mono::IEntityManager* m_entity_manager;
        mono::TransformSystem* m_transform_system;
        mono::SpriteSystem* m_sprite_system;
        float m_time_s;
        std::unordered_map<uint32_t, Swarm> m_swarms;

        struct Scare
        {
            math::Vector position;
            float radius;
            float duration_s;
            float time_left_s;
        };
        std::vector<Scare> m_scares;
    };
}
