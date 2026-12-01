
#include "BoidSystem.h"

#include "Debug/GameDebugVariables.h"
#include "Debug/IDebugDrawer.h"
#include "EntitySystem/IEntityManager.h"
#include "Math/MathFunctions.h"
#include "Math/Matrix.h"
#include "Rendering/Color.h"
#include "Rendering/Sprite/Sprite.h"
#include "Rendering/Sprite/SpriteProperties.h"
#include "Rendering/Sprite/SpriteSystem.h"
#include "TransformSystem/TransformSystem.h"
#include "Util/Random.h"

#include <algorithm>
#include <cmath>

namespace tweak_values
{
    // The leader picks a new point when this close to the one it's flying to.
    constexpr float leader_arrive_distance = 0.4f;

    // How quickly the leader turns towards its point, higher turns sharper.
    constexpr float leader_steering = 2.0f;

    // Members closer than this push away from each other.
    constexpr float separation_distance = 0.6f;

    // Members within this distance are neighbours, they steer with each other.
    constexpr float neighbour_distance = 1.8f;

    constexpr float separation_weight = 4.0f;
    constexpr float alignment_weight = 1.0f;
    constexpr float cohesion_weight = 0.8f;

    // The pull towards the leader, it gets stronger the further away a member is.
    constexpr float leader_weight = 1.2f;

    // A little sideways wobble per member, so the swarm flutters.
    constexpr float wobble_weight = 1.5f;
    constexpr float wobble_speed = 3.0f;

    // Of the swarm speed.
    constexpr float max_speed_scale = 1.6f;
    constexpr float min_speed_scale = 0.4f;

    // Meters per second squared, how fast a member can change its velocity.
    constexpr float max_acceleration = 12.0f;

    // How hard a scare pushes, of the swarm speed, at its center.
    constexpr float scare_weight = 12.0f;

    // How much faster than its max speed a fully scared member may fly, and how much harder it can turn.
    constexpr float scared_speed_scale = 2.5f;
    constexpr float scared_acceleration_scale = 3.0f;

    // Tries this many times to find a leader target outside the scares.
    constexpr int target_tries = 8;

    // Members don't flip their sprite on tiny sideways movements.
    constexpr float flip_velocity_threshold = 0.1f;
}

using namespace game;

BoidSystem::BoidSystem(mono::IEntityManager* entity_manager, mono::TransformSystem* transform_system, mono::SpriteSystem* sprite_system)
    : m_entity_manager(entity_manager)
    , m_transform_system(transform_system)
    , m_sprite_system(sprite_system)
    , m_time_s(0.0f)
{ }

void BoidSystem::AllocateSwarm(uint32_t leader_entity_id)
{
    m_swarms[leader_entity_id] = Swarm();
}

void BoidSystem::ReleaseSwarm(uint32_t leader_entity_id)
{
    m_swarms.erase(leader_entity_id);
}

void BoidSystem::SetSwarmData(uint32_t leader_entity_id, const std::vector<uint32_t>& member_uuids, float wander_radius, float speed)
{
    const auto it = m_swarms.find(leader_entity_id);
    if(it == m_swarms.end())
        return;

    Swarm& swarm = it->second;
    swarm.member_uuids = member_uuids;
    swarm.wander_radius = wander_radius;
    swarm.speed = speed;

    // Starts over with the new members.
    swarm.started = false;
}

const char* BoidSystem::Name() const
{
    return "boidsystem";
}

void BoidSystem::AddScare(const math::Vector& position, float radius, float duration_s)
{
    if(radius <= 0.0f || duration_s <= 0.0f)
        return;

    m_scares.push_back({ position, radius, duration_s, duration_s });
}

math::Vector BoidSystem::ScareForce(const math::Vector& position, float& out_fear) const
{
    math::Vector force = math::ZeroVec;
    out_fear = 0.0f;

    for(const Scare& scare : m_scares)
    {
        const math::Vector away = position - scare.position;
        const float distance = math::Length(away);
        if(distance >= scare.radius)
            continue;

        // Strongest at the center and when the scare is new.
        const float closeness = 1.0f - (distance / scare.radius);
        const float fade = scare.time_left_s / scare.duration_s;
        const float fear = closeness * fade;

        // Right on top of the scare there's no away, any direction will do.
        const math::Vector direction = (distance > 0.0001f) ? (away / distance) : math::Vector(1.0f, 0.0f);
        force += direction * fear;
        out_fear = std::max(out_fear, fear);
    }

    return force;
}

void BoidSystem::Update(const mono::UpdateContext& update_context)
{
    m_time_s += update_context.delta_s;

    for(Scare& scare : m_scares)
        scare.time_left_s -= update_context.delta_s;

    const auto is_over = [](const Scare& scare) {
        return scare.time_left_s <= 0.0f;
    };
    m_scares.erase(std::remove_if(m_scares.begin(), m_scares.end(), is_over), m_scares.end());

    for(auto& [leader_entity_id, swarm] : m_swarms)
    {
        if(!swarm.started)
            StartSwarm(leader_entity_id, swarm);

        UpdateLeader(leader_entity_id, swarm, update_context.delta_s);
        UpdateMembers(swarm, update_context.delta_s);
    }

    if(game::g_draw_boid_debug)
        DrawDebugInfo();
}

void BoidSystem::Reset()
{
    m_swarms.clear();
    m_scares.clear();
}

void BoidSystem::StartSwarm(uint32_t leader_entity_id, Swarm& swarm)
{
    swarm.started = true;
    swarm.home_position = m_transform_system->GetWorldPosition(leader_entity_id);
    swarm.leader_position = swarm.home_position;
    swarm.leader_velocity = math::ZeroVec;
    PickNewTarget(swarm);

    // Looked up here and not when the data is set, the members may not exist yet then.
    swarm.members.clear();
    for(uint32_t member_uuid : swarm.member_uuids)
    {
        const uint32_t member_entity_id = m_entity_manager->GetEntityIdFromUuid(member_uuid);
        if(member_entity_id == mono::INVALID_ID || member_entity_id == leader_entity_id)
            continue;

        Member member;
        member.entity_id = member_entity_id;
        member.position = m_transform_system->GetWorldPosition(member_entity_id);

        // Off in a random direction, so they don't all start the same way.
        const float angle = mono::Random(0.0f, math::ToRadians(360.0f));
        member.velocity = math::Vector(std::cos(angle), std::sin(angle)) * swarm.speed;
        member.wobble_phase = mono::Random(0.0f, math::ToRadians(360.0f));

        swarm.members.push_back(member);
    }
}

void BoidSystem::PickNewTarget(Swarm& swarm)
{
    // A point away from the scares, if one can be found.
    for(int attempt = 0; attempt < tweak_values::target_tries; ++attempt)
    {
        // Evenly spread over the circle, not bunched up in the middle.
        const float angle = mono::Random(0.0f, math::ToRadians(360.0f));
        const float distance = std::sqrt(mono::Random(0.0f, 1.0f)) * swarm.wander_radius;
        swarm.target_position = swarm.home_position + math::Vector(std::cos(angle), std::sin(angle)) * distance;

        float fear;
        ScareForce(swarm.target_position, fear);
        if(fear <= 0.0f)
            break;
    }
}

void BoidSystem::UpdateLeader(uint32_t leader_entity_id, Swarm& swarm, float delta_s)
{
    const math::Vector to_target = swarm.target_position - swarm.leader_position;
    const float distance = math::Length(to_target);
    if(distance < tweak_values::leader_arrive_distance)
    {
        PickNewTarget(swarm);
        return;
    }

    // A scare near the leader sends it off to somewhere else.
    float fear;
    const math::Vector scare_force = ScareForce(swarm.leader_position, fear);
    if(fear > 0.0f)
    {
        float target_fear;
        ScareForce(swarm.target_position, target_fear);
        if(target_fear > 0.0f)
            PickNewTarget(swarm);
    }

    // Turns towards the point instead of snapping, so the swarm flies in curves.
    const math::Vector desired_velocity = ((to_target / distance) + scare_force * tweak_values::scared_speed_scale) * swarm.speed;
    const float blend = std::min(1.0f, tweak_values::leader_steering * delta_s);
    swarm.leader_velocity += (desired_velocity - swarm.leader_velocity) * blend;
    swarm.leader_position += swarm.leader_velocity * delta_s;

    math::Matrix& transform = m_transform_system->GetTransform(leader_entity_id);
    math::Position(transform, swarm.leader_position);
    FlipSprite(leader_entity_id, swarm.leader_velocity);
}

void BoidSystem::UpdateMembers(Swarm& swarm, float delta_s)
{
    const float max_speed = swarm.speed * tweak_values::max_speed_scale;
    const float min_speed = swarm.speed * tweak_values::min_speed_scale;

    // The steering is worked out from where everyone was at the start of the frame.
    std::vector<math::Vector> accelerations(swarm.members.size(), math::ZeroVec);
    std::vector<float> fears(swarm.members.size(), 0.0f);

    for(size_t index = 0; index < swarm.members.size(); ++index)
    {
        const Member& member = swarm.members[index];

        math::Vector separation = math::ZeroVec;
        math::Vector average_velocity = math::ZeroVec;
        math::Vector average_position = math::ZeroVec;
        int n_neighbours = 0;

        for(size_t other_index = 0; other_index < swarm.members.size(); ++other_index)
        {
            if(other_index == index)
                continue;

            const Member& other = swarm.members[other_index];
            const math::Vector away = member.position - other.position;
            const float distance = math::Length(away);
            if(distance > tweak_values::neighbour_distance)
                continue;

            if(distance < tweak_values::separation_distance && distance > 0.0001f)
                separation += (away / distance) * (1.0f - (distance / tweak_values::separation_distance));

            average_velocity += other.velocity;
            average_position += other.position;
            n_neighbours++;
        }

        math::Vector acceleration = separation * tweak_values::separation_weight * swarm.speed;

        if(n_neighbours > 0)
        {
            average_velocity = average_velocity / float(n_neighbours);
            average_position = average_position / float(n_neighbours);
            acceleration += (average_velocity - member.velocity) * tweak_values::alignment_weight;
            acceleration += (average_position - member.position) * tweak_values::cohesion_weight;
        }

        const math::Vector to_leader = swarm.leader_position - member.position;
        acceleration += to_leader * tweak_values::leader_weight;

        // Sideways to the way it's flying.
        const float speed = math::Length(member.velocity);
        if(speed > 0.0001f)
        {
            const math::Vector sideways = math::Vector(-member.velocity.y, member.velocity.x) / speed;
            const float wobble = std::sin(m_time_s * tweak_values::wobble_speed + member.wobble_phase);
            acceleration += sideways * wobble * tweak_values::wobble_weight * swarm.speed;
        }

        float fear;
        const math::Vector scare_force = ScareForce(member.position, fear);
        acceleration += scare_force * tweak_values::scare_weight * swarm.speed;

        // Scared members turn harder, so they get away instead of drifting out.
        const float max_acceleration =
            tweak_values::max_acceleration * (1.0f + fear * (tweak_values::scared_acceleration_scale - 1.0f));
        const float acceleration_length = math::Length(acceleration);
        if(acceleration_length > max_acceleration)
            acceleration *= max_acceleration / acceleration_length;

        accelerations[index] = acceleration;
        fears[index] = fear;
    }

    for(size_t index = 0; index < swarm.members.size(); ++index)
    {
        Member& member = swarm.members[index];
        member.velocity += accelerations[index] * delta_s;

        // Scared members may fly faster.
        const float member_max_speed = max_speed * (1.0f + fears[index] * (tweak_values::scared_speed_scale - 1.0f));
        const float speed = math::Length(member.velocity);
        if(speed > member_max_speed)
            member.velocity *= member_max_speed / speed;
        else if(speed < min_speed && speed > 0.0001f)
            member.velocity *= min_speed / speed;

        member.position += member.velocity * delta_s;

        math::Matrix& transform = m_transform_system->GetTransform(member.entity_id);
        math::Position(transform, member.position);
        FlipSprite(member.entity_id, member.velocity);
    }
}

void BoidSystem::FlipSprite(uint32_t entity_id, const math::Vector& velocity)
{
    if(!m_sprite_system->IsAllocated(entity_id))
        return;

    mono::Sprite* sprite = m_sprite_system->GetSprite(entity_id);
    if(velocity.x < -tweak_values::flip_velocity_threshold)
        sprite->SetProperty(mono::SpriteProperty::FLIP_HORIZONTAL);
    else if(velocity.x > tweak_values::flip_velocity_threshold)
        sprite->ClearProperty(mono::SpriteProperty::FLIP_HORIZONTAL);
}

void BoidSystem::DrawDebugInfo() const
{
    for(const Scare& scare : m_scares)
    {
        const float fade = scare.time_left_s / scare.duration_s;
        g_debug_drawer->DrawCircle(scare.position, scare.radius, mono::Color::RGBA(1.0f, 0.2f, 0.2f, fade));
    }

    for(const auto& [leader_entity_id, swarm] : m_swarms)
    {
        g_debug_drawer->DrawCircle(swarm.home_position, swarm.wander_radius, mono::Color::CYAN);
        g_debug_drawer->DrawLine(swarm.leader_position, swarm.target_position, 1.0f, mono::Color::GREEN);
        g_debug_drawer->DrawPoint(swarm.target_position, 6.0f, mono::Color::GREEN);

        for(const Member& member : swarm.members)
            g_debug_drawer->DrawLine(swarm.leader_position, member.position, 1.0f, mono::Color::MAGENTA);
    }
}
