
#include "GameComponentFuncs.h"

#include "SystemContext.h"
#include "TransformSystem/TransformSystem.h"

#include "DamageSystem/DamageSystem.h"
#include "Sound/SoundSystem.h"
#include "TriggerSystem/TriggerSystem.h"
#include "Pickups/PickupSystem.h"
#include "SpawnSystem/SpawnSystem.h"
#include "EntitySystem/IEntityManager.h"
#include "Entity/EntityLogicSystem.h"
#include "Entity/AnimationSystem.h"
#include "Entity/TargetSystem.h"
#include "Entity/EntityLifetimeTriggerSystem.h"
#include "Npc/WanderController.h"
#include "Boids/BoidSystem.h"
#include "Behaviour/PathFollowerSystem.h"
#include "RailwaySystem/RailwaySystem.h"
#include "Train/TrainCarSystem.h"
#include "Train/TrainZoneSystem.h"
#include "World/WorldStateSystem.h"
#include "GameCamera/CameraSystem.h"
#include "GamePhysics/GamePhysicsSystem.h"
#include "InteractionSystem/InteractionSystem.h"
#include "DialogSystem/DialogSystem.h"
#include "Mission/MissionSystem.h"
#include "Weapons/WeaponSystem.h"
#include "World/TeleportSystem.h"
#include "World/LevelTransitionSystem.h"
#include "World/WorldEntityTrackingSystem.h"

#include "Physics/PhysicsSystem.h"
#include "Pickups/PickupSystem.h"

#include "Component.h"
#include "CollisionConfiguration.h"

#include "System/Hash.h"
#include "System/System.h"
#include "Util/Random.h"
#include "Math/EasingFunctions.h"

namespace
{
    uint32_t RegisteredTriggerHash(const mono::Event& event)
    {
        return hash::HashRegisterString(event.text.c_str());
    }

    bool CreatePhysics(mono::Entity* entity, mono::SystemContext* context)
    {
        mono::BodyComponent body_params;
        body_params.mass = 1.0f;
        body_params.inertia = 1.0f;
        body_params.type = mono::BodyType::DYNAMIC;

        mono::PhysicsSystem* physics_system = context->GetSystem<mono::PhysicsSystem>();
        physics_system->AllocateBody(entity->id, body_params);
        return true;
    }

    bool ReleasePhysics(mono::Entity* entity, mono::SystemContext* context)
    {
        mono::PhysicsSystem* physics_system = context->GetSystem<mono::PhysicsSystem>();
        physics_system->ReleaseBody(entity->id);
        return true;
    }

    bool UpdatePhysics(mono::Entity* entity, const std::vector<mono::Attribute>& properties, mono::SystemContext* context)
    {
        mono::BodyComponent body_args;

        FindAttribute(BODY_TYPE_ATTRIBUTE, properties, (int&)body_args.type, FallbackMode::SET_DEFAULT);
        FindAttribute(MASS_ATTRIBUTE, properties, body_args.mass, FallbackMode::SET_DEFAULT);
        FindAttribute(INERTIA_ATTRIBUTE, properties, body_args.inertia, FallbackMode::SET_DEFAULT);

        bool prevent_rotation = false;
        FindAttribute(PREVENT_ROTATION_ATTRIBUTE, properties, prevent_rotation, FallbackMode::SET_DEFAULT);
        
        bool use_custom_damping = false;
        float custom_damping = 0.0f;
        FindAttribute(USE_CUSTOM_DAMPING, properties, use_custom_damping, FallbackMode::SET_DEFAULT);
        FindAttribute(DAMPING_ATTRIBUTE, properties, custom_damping, FallbackMode::SET_DEFAULT);

        uint32_t material;
        FindAttribute(PHYSICS_MATERIAL_ATTRIBUTE, properties, material, FallbackMode::SET_DEFAULT);

        mono::PhysicsSystem* physics_system = context->GetSystem<mono::PhysicsSystem>();
        mono::IBody* body = physics_system->GetBody(entity->id);
        body->SetMass(body_args.mass);
        body->SetPreventRotation(prevent_rotation);
        body->SetMoment(body_args.inertia);
        if(use_custom_damping)
            body->SetCustomDamping(custom_damping);
        body->SetType(body_args.type);
        body->SetMaterial(material);

        mono::TransformSystem* transform_system = context->GetSystem<mono::TransformSystem>();
        const math::Matrix& transform = transform_system->GetTransform(entity->id);
        body->SetPosition(math::GetPosition(transform));
        return true;
    }

    bool CreateShape(mono::Entity* entity, mono::SystemContext* context)
    {
        return true;
    }

    bool ReleaseShape(mono::Entity* entity, mono::SystemContext* context)
    {
        return true;
    }

    bool UpdateCircleShape(mono::Entity* entity, const std::vector<mono::Attribute>& properties, mono::SystemContext* context)
    {
        int faction = 0;
        mono::CircleComponent shape_params;

        FindAttribute(FACTION_ATTRIBUTE, properties, faction, FallbackMode::SET_DEFAULT);
        FindAttribute(RADIUS_ATTRIBUTE, properties, shape_params.radius, FallbackMode::SET_DEFAULT);
        FindAttribute(POSITION_ATTRIBUTE, properties, shape_params.offset, FallbackMode::SET_DEFAULT);
        FindAttribute(SENSOR_ATTRIBUTE, properties, shape_params.is_sensor, FallbackMode::SET_DEFAULT);

        const game::FactionPair& faction_pair = game::g_faction_lookup_table[faction];
        shape_params.category = faction_pair.category;
        shape_params.mask = faction_pair.mask;

        mono::PhysicsSystem* physics_system = context->GetSystem<mono::PhysicsSystem>();
        physics_system->AddShape(entity->id, shape_params);
        return true;
    }

    bool UpdateBoxShape(mono::Entity* entity, const std::vector<mono::Attribute>& properties, mono::SystemContext* context)
    {
        int faction;
        mono::BoxComponent shape_params;

        FindAttribute(FACTION_ATTRIBUTE, properties, faction, FallbackMode::SET_DEFAULT);
        FindAttribute(SIZE_ATTRIBUTE, properties, shape_params.size, FallbackMode::SET_DEFAULT);
        FindAttribute(POSITION_ATTRIBUTE, properties, shape_params.offset, FallbackMode::SET_DEFAULT);
        FindAttribute(SENSOR_ATTRIBUTE, properties, shape_params.is_sensor, FallbackMode::SET_DEFAULT);

        const game::FactionPair& faction_pair = game::g_faction_lookup_table[faction];
        shape_params.category = faction_pair.category;
        shape_params.mask = faction_pair.mask;

        mono::PhysicsSystem* physics_system = context->GetSystem<mono::PhysicsSystem>();
        physics_system->AddShape(entity->id, shape_params);
        return true;
    }

    bool UpdateSegmentShape(mono::Entity* entity, const std::vector<mono::Attribute>& properties, mono::SystemContext* context)
    {
        int faction;
        mono::SegmentComponent shape_params;

        FindAttribute(FACTION_ATTRIBUTE, properties, faction, FallbackMode::SET_DEFAULT);
        FindAttribute(RADIUS_ATTRIBUTE, properties, shape_params.radius, FallbackMode::SET_DEFAULT);
        FindAttribute(START_ATTRIBUTE, properties, shape_params.start, FallbackMode::SET_DEFAULT);
        FindAttribute(END_ATTRIBUTE, properties, shape_params.end, FallbackMode::SET_DEFAULT);
        FindAttribute(SENSOR_ATTRIBUTE, properties, shape_params.is_sensor, FallbackMode::SET_DEFAULT);

        const game::FactionPair& faction_pair = game::g_faction_lookup_table[faction];
        shape_params.category = faction_pair.category;
        shape_params.mask = faction_pair.mask;

        mono::PhysicsSystem* physics_system = context->GetSystem<mono::PhysicsSystem>();
        physics_system->AddShape(entity->id, shape_params);
        return true;
    }

    bool UpdatePolygonShape(mono::Entity* entity, const std::vector<mono::Attribute>& properties, mono::SystemContext* context)
    {
        int faction;
        mono::PolyComponent shape_params;

        FindAttribute(FACTION_ATTRIBUTE, properties, faction, FallbackMode::SET_DEFAULT);
        FindAttribute(POLYGON_ATTRIBUTE, properties, shape_params.vertices, FallbackMode::SET_DEFAULT);
        FindAttribute(SENSOR_ATTRIBUTE, properties, shape_params.is_sensor, FallbackMode::SET_DEFAULT);

        const game::FactionPair& faction_pair = game::g_faction_lookup_table[faction];
        shape_params.category = faction_pair.category;
        shape_params.mask = faction_pair.mask;

        mono::PhysicsSystem* physics_system = context->GetSystem<mono::PhysicsSystem>();
        physics_system->AddShape(entity->id, shape_params);
        return true;
    }

    bool CreateHealth(mono::Entity* entity, mono::SystemContext* context)
    {
        game::DamageSystem* damage_system = context->GetSystem<game::DamageSystem>();
        damage_system->CreateRecord(entity->id);
        return true;
    }

    bool ReleaseHealth(mono::Entity* entity, mono::SystemContext* context)
    {
        game::DamageSystem* damage_system = context->GetSystem<game::DamageSystem>();
        damage_system->ReleaseRecord(entity->id);
        return true;
    }

    bool UpdateHealth(mono::Entity* entity, const std::vector<mono::Attribute>& properties, mono::SystemContext* context)
    {
        int health;
        bool release_on_death;
        bool is_boss_health;

        FindAttribute(HEALTH_ATTRIBUTE, properties, health, FallbackMode::SET_DEFAULT);
        FindAttribute(RELEASE_ON_DEATH_ATTRIBUTE, properties, release_on_death, FallbackMode::SET_DEFAULT);
        FindAttribute(BOSS_HEALTH_ATTRIBUTE, properties, is_boss_health, FallbackMode::SET_DEFAULT);

        game::DamageSystem* damage_system = context->GetSystem<game::DamageSystem>();
        game::DamageRecord* damage_record = damage_system->GetDamageRecord(entity->id);
        damage_record->health = health;
        damage_record->full_health = health;
        damage_record->release_entity_on_death = release_on_death;
        damage_record->is_boss = is_boss_health;

        return true;
    }

    bool CreateShockwave(mono::Entity* entity, mono::SystemContext* context)
    {
        game::DamageSystem* damage_system = context->GetSystem<game::DamageSystem>();
        damage_system->CreateShockwaveComponent(entity->id);
        return true;
    }

    bool ReleaseShockwave(mono::Entity* entity, mono::SystemContext* context)
    {
        game::DamageSystem* damage_system = context->GetSystem<game::DamageSystem>();
        damage_system->ReleaseShockwaveComponent(entity->id);
        return true;
    }

    bool UpdateShockwave(mono::Entity* entity, const std::vector<mono::Attribute>& properties, mono::SystemContext* context)
    {
        uint32_t trigger = 0;
        float radius;
        math::Interval magnitude;
        int damage;

        mono::Event trigger_name;
        const bool found_enable = FindAttribute(TRIGGER_NAME_ATTRIBUTE, properties, trigger_name, FallbackMode::SET_DEFAULT);
        if(found_enable)
            trigger = RegisteredTriggerHash(trigger_name);

        FindAttribute(RADIUS_ATTRIBUTE, properties, radius, FallbackMode::SET_DEFAULT);
        FindAttribute(MAGNITUDE_INTERVAL_ATTRIBUTE, properties, magnitude, FallbackMode::SET_DEFAULT);
        FindAttribute(HEALTH_ATTRIBUTE, properties, damage, FallbackMode::SET_DEFAULT);

        game::DamageSystem* damage_system = context->GetSystem<game::DamageSystem>();
        damage_system->UpdateShockwaveComponent(entity->id, trigger, radius, mono::Random(magnitude.min, magnitude.max), damage);

        return true;
    }

    bool CreateEntityLogic(mono::Entity* entity, mono::SystemContext* context)
    {
        game::EntityLogicSystem* logic_system = context->GetSystem<game::EntityLogicSystem>();
        (void)logic_system;
        return true;
    }

    bool ReleaseEntityLogic(mono::Entity* entity, mono::SystemContext* context)
    {
        game::EntityLogicSystem* logic_system = context->GetSystem<game::EntityLogicSystem>();
        logic_system->ReleaseLogic(entity->id);
        return true;
    }

    bool UpdateEntityLogic(mono::Entity* entity, const std::vector<mono::Attribute>& properties, mono::SystemContext* context)
    {
        int logic_type_value;
        const bool found_property = FindAttribute(ENTITY_BEHAVIOUR_ATTRIBUTE, properties, logic_type_value, FallbackMode::REQUIRE_ATTRIBUTE);
        if(!found_property)
            return false;

        game::EntityLogicSystem* logic_system = context->GetSystem<game::EntityLogicSystem>();
        game::IEntityLogic* entity_logic = logic_system->CreateLogic(game::EntityLogicType(logic_type_value), properties, entity->id);
        logic_system->AddLogic(entity->id, entity_logic);

        return true;
    }

    bool CreateSpawnPoint(mono::Entity* entity, mono::SystemContext* context)
    {
        game::SpawnSystem* spawn_system = context->GetSystem<game::SpawnSystem>();
        spawn_system->AllocateSpawnPoint(entity->id);
        return true;
    }

    bool ReleaseSpawnPoint(mono::Entity* entity, mono::SystemContext* context)
    {
        game::SpawnSystem* spawn_system = context->GetSystem<game::SpawnSystem>();
        spawn_system->ReleaseSpawnPoint(entity->id);
        return true;
    }

    bool UpdateSpawnPoint(mono::Entity* entity, const std::vector<mono::Attribute>& properties, mono::SystemContext* context)
    {
        game::SpawnSystem::SpawnPointComponent spawn_point;
        spawn_point.enable_trigger = 0;
        spawn_point.disable_trigger = 0;
        spawn_point.cleared_trigger = 0;

        FindAttribute(SPAWN_SCORE_ATTRIBUTE, properties, spawn_point.spawn_score, FallbackMode::SET_DEFAULT);
        FindAttribute(SPAWN_LIMIT_ATTRIBUTE, properties, spawn_point.spawn_limit_total, FallbackMode::SET_DEFAULT);
        FindAttribute(SPAWN_LIMIT_CONCURRENT_ATTRIBUTE, properties, spawn_point.spawn_limit_concurrent, FallbackMode::SET_DEFAULT);
        FindAttribute(RADIUS_ATTRIBUTE, properties, spawn_point.radius, FallbackMode::SET_DEFAULT);
        FindAttribute(TIME_STAMP_ATTRIBUTE, properties, spawn_point.interval_ms, FallbackMode::SET_DEFAULT);

        mono::Event enable_trigger;
        const bool found_enable = FindAttribute(ENABLE_TRIGGER_ATTRIBUTE, properties, enable_trigger, FallbackMode::SET_DEFAULT);
        if(found_enable && !enable_trigger.text.empty())
            spawn_point.enable_trigger = RegisteredTriggerHash(enable_trigger);

        mono::Event disable_trigger;
        const bool found_disable = FindAttribute(DISABLE_TRIGGER_ATTRIBUTE, properties, disable_trigger, FallbackMode::SET_DEFAULT);
        if(found_disable && !disable_trigger.text.empty())
            spawn_point.disable_trigger = RegisteredTriggerHash(disable_trigger);

        mono::Event cleared_trigger;
        const bool found_cleared = FindAttribute(CLEARED_TRIGGER_ATTRIBUTE, properties, cleared_trigger, FallbackMode::SET_DEFAULT);
        if(found_cleared && !cleared_trigger.text.empty())
        {
            spawn_point.cleared_trigger = RegisteredTriggerHash(cleared_trigger);
        }

        FindAttribute(SPAWN_POINTS_ATTRIBUTE, properties, spawn_point.points, FallbackMode::SET_DEFAULT);

        game::SpawnSystem* spawn_system = context->GetSystem<game::SpawnSystem>();
        spawn_system->SetSpawnPointData(entity->id, spawn_point);
        return true;
    }

    bool CreateEntitySpawnPoint(mono::Entity* entity, mono::SystemContext* context)
    {
        game::SpawnSystem* spawn_system = context->GetSystem<game::SpawnSystem>();
        spawn_system->AllocateEntitySpawnPoint(entity->id);
        return true;
    }

    bool ReleaseEntitySpawnPoint(mono::Entity* entity, mono::SystemContext* context)
    {
        game::SpawnSystem* spawn_system = context->GetSystem<game::SpawnSystem>();
        spawn_system->ReleaseEntitySpawnPoint(entity->id);
        return true;
    }

    bool UpdateEntitySpawnPoint(mono::Entity* entity, const std::vector<mono::Attribute>& properties, mono::SystemContext* context)
    {
        std::string entity_file;
        float spawn_radius = 0.0f;
        uint32_t spawn_trigger = 0;

        const bool success = FindAttribute(ENTITY_FILE_ATTRIBUTE, properties, entity_file, FallbackMode::REQUIRE_ATTRIBUTE);
        if(!success)
        {
            System::Log("UpdateEntitySpawnPoint|Missing entity file parameters, unable to update component");
            return false;
        }

        FindAttribute(RADIUS_ATTRIBUTE, properties, spawn_radius, FallbackMode::SET_DEFAULT);

        mono::Event spawn_trigger_name;
        const bool found_enable = FindAttribute(TRIGGER_NAME_ATTRIBUTE, properties, spawn_trigger_name, FallbackMode::SET_DEFAULT);
        if(found_enable)
            spawn_trigger = RegisteredTriggerHash(spawn_trigger_name);

        game::SpawnSystem* spawn_system = context->GetSystem<game::SpawnSystem>();
        spawn_system->SetEntitySpawnPointData(entity->id, entity_file, spawn_radius, spawn_trigger);
        return true;
    }

    bool CreateDespawnEntity(mono::Entity* entity, mono::SystemContext* context)
    {
        game::SpawnSystem* spawn_system = context->GetSystem<game::SpawnSystem>();
        spawn_system->AllocateDespawnTrigger(entity->id);
        return true;
    }
    
    bool ReleaseDespawnEntity(mono::Entity* entity, mono::SystemContext* context)
    {
        game::SpawnSystem* spawn_system = context->GetSystem<game::SpawnSystem>();
        spawn_system->ReleaseDespawnTrigger(entity->id);
        return true;
    }

    bool UpdateDespawnEntity(mono::Entity* entity, const std::vector<mono::Attribute>& properties, mono::SystemContext* context)
    {
        mono::Event despawn_trigger_name;
        const bool found_enable = FindAttribute(TRIGGER_NAME_ATTRIBUTE, properties, despawn_trigger_name, FallbackMode::SET_DEFAULT);
        if(!found_enable)
            return false;
    
        const uint32_t despawn_trigger = RegisteredTriggerHash(despawn_trigger_name);
        game::SpawnSystem* spawn_system = context->GetSystem<game::SpawnSystem>();
        spawn_system->SetDespawnTriggerData(entity->id, despawn_trigger);
        return true;
    }

    bool CreateShapeTrigger(mono::Entity* entity, mono::SystemContext* context)
    {
        mono::TriggerSystem* trigger_system = context->GetSystem<mono::TriggerSystem>();
        trigger_system->AllocateShapeTrigger(entity->id);
        return true;
    }
    
    bool ReleaseShapeTrigger(mono::Entity* entity, mono::SystemContext* context)
    {
        mono::TriggerSystem* trigger_system = context->GetSystem<mono::TriggerSystem>();
        trigger_system->ReleaseShapeTrigger(entity->id);
        return true;
    }
    
    bool UpdateShapeTrigger(mono::Entity* entity, const std::vector<mono::Attribute>& properties, mono::SystemContext* context)
    {
        mono::Event enter_trigger_name;
        const bool found_trigger_name =
            FindAttribute(TRIGGER_NAME_ATTRIBUTE, properties, enter_trigger_name, FallbackMode::REQUIRE_ATTRIBUTE);

        mono::Event exit_trigger_name;
        const bool found_exit_trigger_name =
            FindAttribute(TRIGGER_NAME_EXIT_ATTRIBUTE, properties, exit_trigger_name, FallbackMode::REQUIRE_ATTRIBUTE);

        if(!found_trigger_name && !found_exit_trigger_name)
        {
            System::Log("GameComponentFunctions|Missing trigger name parameter, unable to update component");
            return false;
        }

        bool emit_once;
        FindAttribute(EMIT_ONCE_ATTRIBUTE, properties, emit_once, FallbackMode::SET_DEFAULT);

        const uint32_t enter_trigger_hash = RegisteredTriggerHash(enter_trigger_name);
        const uint32_t exit_trigger_hash = RegisteredTriggerHash(exit_trigger_name);

        mono::TriggerSystem* trigger_system = context->GetSystem<mono::TriggerSystem>();
        trigger_system->AddShapeTrigger(entity->id, enter_trigger_hash, exit_trigger_hash, emit_once);


        return true;
    }

    bool CreateDestroyedTrigger(mono::Entity* entity, mono::SystemContext* context)
    {
        game::EntityLifetimeTriggerSystem* trigger_system = context->GetSystem<game::EntityLifetimeTriggerSystem>();
        trigger_system->AllocateDestroyedTrigger(entity->id);
        return true;
    }

    bool ReleaseDestroyedTrigger(mono::Entity* entity, mono::SystemContext* context)
    {
        game::EntityLifetimeTriggerSystem* trigger_system = context->GetSystem<game::EntityLifetimeTriggerSystem>();
        trigger_system->ReleaseDestroyedTrigger(entity->id);
        return true;
    }

    bool UpdateDestroyedTrigger(mono::Entity* entity, const std::vector<mono::Attribute>& properties, mono::SystemContext* context)
    {
        mono::Event trigger_name;
        const bool found_trigger_name =
            FindAttribute(TRIGGER_NAME_ATTRIBUTE, properties, trigger_name, FallbackMode::REQUIRE_ATTRIBUTE);

        if(!found_trigger_name)
        {
            System::Log("GameComponentFunctions|Missing trigger name parameter, unable to update component");
            return false;
        }

        int trigger_type;
        FindAttribute(DESTROYED_TRIGGER_TYPE_ATTRIBUTE, properties, trigger_type, FallbackMode::SET_DEFAULT);

        const uint32_t trigger_hash = RegisteredTriggerHash(trigger_name);
        game::EntityLifetimeTriggerSystem* trigger_system = context->GetSystem<game::EntityLifetimeTriggerSystem>();
        trigger_system->AddDestroyedTrigger(entity->id, trigger_hash, game::DestroyedTriggerType(trigger_type));

        return true;
    }

    bool CreateAreaTrigger(mono::Entity* entity, mono::SystemContext* context)
    {
        mono::TriggerSystem* trigger_system = context->GetSystem<mono::TriggerSystem>();
        trigger_system->AllocateAreaTrigger(entity->id);
        return true;
    }

    bool ReleaseAreaTrigger(mono::Entity* entity, mono::SystemContext* context)
    {
        mono::TriggerSystem* trigger_system = context->GetSystem<mono::TriggerSystem>();
        trigger_system->ReleaseAreaTrigger(entity->id);
        return true;
    }

    bool UpdateAreaTrigger(mono::Entity* entity, const std::vector<mono::Attribute>& properties, mono::SystemContext* context)
    {
        mono::Event trigger_name;
        const bool found_trigger_name =
            FindAttribute(TRIGGER_NAME_ATTRIBUTE, properties, trigger_name, FallbackMode::REQUIRE_ATTRIBUTE);
        if(!found_trigger_name)
            return false;

        math::Vector size;
        uint32_t faction;
        int operation;
        int n_entities;

        FindAttribute(SIZE_ATTRIBUTE, properties, size, FallbackMode::SET_DEFAULT);
        FindAttribute(FACTION_PICKER_ATTRIBUTE, properties, faction, FallbackMode::SET_DEFAULT);
        FindAttribute(LOGIC_OP_ATTRIBUTE, properties, operation, FallbackMode::SET_DEFAULT);
        FindAttribute(N_ENTITIES_ATTRIBUTE, properties, n_entities, FallbackMode::SET_DEFAULT);

        const math::Vector half_width_height = size / 2.0f;

        mono::TransformSystem* transform_system = context->GetSystem<mono::TransformSystem>();
        const math::Matrix& world_transform = transform_system->GetWorld(entity->id);
        const math::Quad world_bb = math::Transformed(world_transform, math::Quad(-half_width_height, half_width_height));

        const uint32_t trigger_hash = RegisteredTriggerHash(trigger_name);

        mono::TriggerSystem* trigger_system = context->GetSystem<mono::TriggerSystem>();
        trigger_system->AddAreaEntityTrigger(
            entity->id, trigger_hash, world_bb, faction, mono::AreaTriggerOperation(operation), n_entities);

        return true;
    }

    bool CreateTimeTrigger(mono::Entity* entity, mono::SystemContext* context)
    {
        mono::TriggerSystem* trigger_system = context->GetSystem<mono::TriggerSystem>();
        trigger_system->AllocateTimeTrigger(entity->id);
        return true;
    }

    bool ReleaseTimeTrigger(mono::Entity* entity, mono::SystemContext* context)
    {
        mono::TriggerSystem* trigger_system = context->GetSystem<mono::TriggerSystem>();
        trigger_system->ReleaseTimeTrigger(entity->id);
        return true;
    }

    bool UpdateTimeTrigger(mono::Entity* entity, const std::vector<mono::Attribute>& properties, mono::SystemContext* context)
    {
        mono::Event trigger_name;
        const bool found_trigger_name =
            FindAttribute(TRIGGER_NAME_ATTRIBUTE, properties, trigger_name, FallbackMode::REQUIRE_ATTRIBUTE);
        if(!found_trigger_name)
            return false;

        int timeout_ms;
        bool repeating;
        FindAttribute(TIME_STAMP_ATTRIBUTE, properties, timeout_ms, FallbackMode::SET_DEFAULT);
        FindAttribute(REPEATING_ATTRIBUTE, properties, repeating, FallbackMode::SET_DEFAULT);

        const uint32_t trigger_hash = RegisteredTriggerHash(trigger_name);
        mono::TriggerSystem* trigger_system = context->GetSystem<mono::TriggerSystem>();
        trigger_system->AddTimeTrigger(entity->id, trigger_hash, timeout_ms, repeating);

        return true;
    }

    bool CreateCounterTrigger(mono::Entity* entity, mono::SystemContext* context)
    {
        mono::TriggerSystem* trigger_system = context->GetSystem<mono::TriggerSystem>();
        trigger_system->AllocateCounterTrigger(entity->id);
        return true;
    }

    bool ReleaseCounterTrigger(mono::Entity* entity, mono::SystemContext* context)
    {
        mono::TriggerSystem* trigger_system = context->GetSystem<mono::TriggerSystem>();
        trigger_system->ReleaseCounterTrigger(entity->id);
        return true;
    }

    bool UpdateCounterTrigger(mono::Entity* entity, const std::vector<mono::Attribute>& properties, mono::SystemContext* context)
    {
        mono::Event trigger_name;
        mono::Event trigger_name_completed;
        const bool found_trigger_name =
            FindAttribute(TRIGGER_NAME_ATTRIBUTE, properties, trigger_name, FallbackMode::REQUIRE_ATTRIBUTE);
        const bool found_trigger_name_completed =
            FindAttribute(TRIGGER_NAME_COMPLETED_ATTRIBUTE, properties, trigger_name_completed, FallbackMode::REQUIRE_ATTRIBUTE);
        if(!found_trigger_name || !found_trigger_name_completed)
            return false;

        int count;
        bool reset_on_completed;
        FindAttribute(COUNT_ATTRIBUTE, properties, count, FallbackMode::SET_DEFAULT);
        FindAttribute(RESET_ON_COMPLETED_ATTRIBUTE, properties, reset_on_completed, FallbackMode::SET_DEFAULT);

        const uint32_t trigger_hash = RegisteredTriggerHash(trigger_name);
        const uint32_t completed_trigger_hash = RegisteredTriggerHash(trigger_name_completed);

        mono::TriggerSystem* trigger_system = context->GetSystem<mono::TriggerSystem>();
        trigger_system->AddCounterTrigger(entity->id, trigger_hash, completed_trigger_hash, count, reset_on_completed);


        return true;
    }

    bool CreateRelayTrigger(mono::Entity* entity, mono::SystemContext* context)
    {
        mono::TriggerSystem* trigger_system = context->GetSystem<mono::TriggerSystem>();
        trigger_system->AllocateRelayTrigger(entity->id);
        return true;
    }

    bool ReleaseRelayTrigger(mono::Entity* entity, mono::SystemContext* context)
    {
        mono::TriggerSystem* trigger_system = context->GetSystem<mono::TriggerSystem>();
        trigger_system->ReleaseRelayTrigger(entity->id);
        return true;
    }

    bool UpdateRelayTrigger(mono::Entity* entity, const std::vector<mono::Attribute>& properties, mono::SystemContext* context)
    {
        mono::Event trigger_name;
        mono::Event trigger_name_completed;
        const bool found_trigger_name =
            FindAttribute(TRIGGER_NAME_ATTRIBUTE, properties, trigger_name, FallbackMode::REQUIRE_ATTRIBUTE);
        const bool found_trigger_name_completed =
            FindAttribute(TRIGGER_NAME_COMPLETED_ATTRIBUTE, properties, trigger_name_completed, FallbackMode::REQUIRE_ATTRIBUTE);
        if(!found_trigger_name || !found_trigger_name_completed)
            return false;

        int delay_ms;
        FindAttribute(TIME_STAMP_ATTRIBUTE, properties, delay_ms, FallbackMode::SET_DEFAULT);

        const uint32_t trigger_hash = RegisteredTriggerHash(trigger_name);
        const uint32_t completed_trigger_hash = RegisteredTriggerHash(trigger_name_completed);

        mono::TriggerSystem* trigger_system = context->GetSystem<mono::TriggerSystem>();
        trigger_system->AddRelayTrigger(entity->id, trigger_hash, completed_trigger_hash, delay_ms);


        return true;
    }

    bool CreateAnimNotifyTrigger(mono::Entity* entity, mono::SystemContext* context)
    {
        mono::TriggerSystem* trigger_system = context->GetSystem<mono::TriggerSystem>();
        trigger_system->AllocateAnimNotifyTrigger(entity->id);
        return true;
    }
    bool ReleaseAnimNotifyTrigger(mono::Entity* entity, mono::SystemContext* context)
    {
        mono::TriggerSystem* trigger_system = context->GetSystem<mono::TriggerSystem>();
        trigger_system->ReleaseAnimNotifyTrigger(entity->id);
        return true;
    }
    bool UpdateAnimNotifyTrigger(mono::Entity* entity, const std::vector<mono::Attribute>& properties, mono::SystemContext* context)
    {
        std::string anim_notify;
        FindAttribute(ANIM_NOTIFY_ATTRIBUTE, properties, anim_notify, FallbackMode::SET_DEFAULT);
        
        mono::Event trigger_name;
        const bool found_trigger_name =
            FindAttribute(TRIGGER_NAME_ATTRIBUTE, properties, trigger_name, FallbackMode::REQUIRE_ATTRIBUTE);

        if(!found_trigger_name || anim_notify.empty())
            return false;

        const uint32_t anim_notify_hash = hash::Hash(anim_notify.c_str());
        const uint32_t trigger_hash = RegisteredTriggerHash(trigger_name);

        mono::TriggerSystem* trigger_system = context->GetSystem<mono::TriggerSystem>();
        trigger_system->AddAnimNotifyTrigger(entity->id, anim_notify_hash, trigger_hash);
        
        return true;
    }

    bool CreatePickup(mono::Entity* entity, mono::SystemContext* context)
    {
        game::PickupSystem* pickup_system = context->GetSystem<game::PickupSystem>();
        pickup_system->AllocatePickup(entity->id);
        return true;
    }

    bool ReleasePickup(mono::Entity* entity, mono::SystemContext* context)
    {
        game::PickupSystem* pickup_system = context->GetSystem<game::PickupSystem>();
        pickup_system->ReleasePickup(entity->id);
        return true;
    }

    bool UpdatePickup(mono::Entity* entity, const std::vector<mono::Attribute>& properties, mono::SystemContext* context)
    {
        game::Pickup pickup;
        FindAttribute(PICKUP_TYPE_ATTRIBUTE, properties, (int&)pickup.type, FallbackMode::SET_DEFAULT);
        FindAttribute(AMOUNT_ATTRIBUTE, properties, pickup.meta_data, FallbackMode::SET_DEFAULT);

        game::PickupSystem* pickup_system = context->GetSystem<game::PickupSystem>();
        pickup_system->SetPickupData(entity->id, pickup);

        return true;
    }

    bool UpdateWeaponPickup(mono::Entity* entity, const std::vector<mono::Attribute>& properties, mono::SystemContext* context)
    {
        game::Pickup pickup;
        pickup.type = game::PickupType::WEAPON_MODIFIER;
        FindAttribute(WEAPON_MODIFIER_TYPE_ATTRIBUTE, properties, pickup.meta_data, FallbackMode::SET_DEFAULT);

        game::PickupSystem* pickup_system = context->GetSystem<game::PickupSystem>();
        pickup_system->SetPickupData(entity->id, pickup);

        return true;
    }

    bool CreateLootBox(mono::Entity* entity, mono::SystemContext* context)
    {
        game::PickupSystem* pickup_system = context->GetSystem<game::PickupSystem>();
        pickup_system->AllocateLootBox(entity->id);
        return true;
    }
    
    bool ReleaseLootBox(mono::Entity* entity, mono::SystemContext* context)
    {
        game::PickupSystem* pickup_system = context->GetSystem<game::PickupSystem>();
        pickup_system->ReleaseLootBox(entity->id);
        return true;
    }
    
    bool UpdateLootBox(mono::Entity* entity, const std::vector<mono::Attribute>& properties, mono::SystemContext* context)
    {
        game::PickupSystem* pickup_system = context->GetSystem<game::PickupSystem>();
        pickup_system->SetLootBoxData(entity->id, 1.0f);
        return true;
    }

    bool CreateAnimation(mono::Entity* entity, mono::SystemContext* context)
    {
        game::AnimationSystem* animation_system = context->GetSystem<game::AnimationSystem>();
        animation_system->AllocateAnimationContainer(entity->id);
        return true;
    }

    bool ReleaseAnimation(mono::Entity* entity, mono::SystemContext* context)
    {
        game::AnimationSystem* animation_system = context->GetSystem<game::AnimationSystem>();
        animation_system->ReleaseAnimationContainer(entity->id);
        return true;
    }

    bool UpdateSpriteAnimation(mono::Entity* entity, const std::vector<mono::Attribute>& properties, mono::SystemContext* context)
    {
        mono::Event trigger_name;
        const bool found_trigger_name =
            FindAttribute(TRIGGER_NAME_ATTRIBUTE, properties, trigger_name, FallbackMode::REQUIRE_ATTRIBUTE);

        if(!found_trigger_name)
        {
            System::Log("GameComponentFunctions|Missing trigger name parameter, unable to update component");
            return false;
        }

        int animation_index;
        FindAttribute(ANIMATION_ATTRIBUTE, properties, animation_index, FallbackMode::SET_DEFAULT);

        game::AnimationSystem* animation_system = context->GetSystem<game::AnimationSystem>();
        animation_system->AddSpriteAnimation(entity->id, RegisteredTriggerHash(trigger_name), animation_index);

        return true;
    }

    bool UpdateTranslationAnimation(mono::Entity* entity, const std::vector<mono::Attribute>& properties, mono::SystemContext* context)
    {
        mono::Event trigger_name;
        const bool found_trigger_name =
            FindAttribute(TRIGGER_NAME_ATTRIBUTE, properties, trigger_name, FallbackMode::REQUIRE_ATTRIBUTE);

        if(!found_trigger_name)
        {
            System::Log("GameComponentFunctions|Missing trigger name parameter, unable to update component");
            return false;
        }

        math::Vector translation;
        float duration;
        int ease_func_index;
        int animation_mode;
        FindAttribute(POSITION_ATTRIBUTE, properties, translation, FallbackMode::SET_DEFAULT);
        FindAttribute(DURATION_ATTRIBUTE, properties, duration, FallbackMode::SET_DEFAULT);
        FindAttribute(EASING_FUNC_ATTRIBUTE, properties, ease_func_index, FallbackMode::SET_DEFAULT);
        FindAttribute(ANIMATION_MODE_ATTRIBUTE, properties, animation_mode, FallbackMode::SET_DEFAULT);

        game::AnimationSystem* animation_system = context->GetSystem<game::AnimationSystem>();
        animation_system->AddTranslationComponent(
            entity->id, RegisteredTriggerHash(trigger_name), duration, math::ease_functions[ease_func_index], math::ease_functions[ease_func_index], game::AnimationMode(animation_mode), translation);

        return true;
    }

    bool UpdateRotationAnimation(mono::Entity* entity, const std::vector<mono::Attribute>& properties, mono::SystemContext* context)
    {
        mono::Event trigger_name;
        const bool found_trigger_name =
            FindAttribute(TRIGGER_NAME_ATTRIBUTE, properties, trigger_name, FallbackMode::REQUIRE_ATTRIBUTE);

        if(!found_trigger_name)
        {
            System::Log("GameComponentFunctions|Missing trigger name parameter, unable to update component");
            return false;
        }

        float rotation;
        float duration;
        int ease_func_index;
        int animation_mode;
        FindAttribute(ROTATION_ATTRIBUTE, properties, rotation, FallbackMode::SET_DEFAULT);
        FindAttribute(DURATION_ATTRIBUTE, properties, duration, FallbackMode::SET_DEFAULT);
        FindAttribute(EASING_FUNC_ATTRIBUTE, properties, ease_func_index, FallbackMode::SET_DEFAULT);
        FindAttribute(ANIMATION_MODE_ATTRIBUTE, properties, animation_mode, FallbackMode::SET_DEFAULT);

        game::AnimationSystem* animation_system = context->GetSystem<game::AnimationSystem>();
        animation_system->AddRotationComponent(
            entity->id, RegisteredTriggerHash(trigger_name), duration, math::ease_functions[ease_func_index], game::AnimationMode(animation_mode), rotation);

        return true;
    }

    bool UpdateScaleAnimation(mono::Entity* entity, const std::vector<mono::Attribute>& properties, mono::SystemContext* context)
    {
        mono::Event trigger_name;
        const bool found_trigger_name =
            FindAttribute(TRIGGER_NAME_ATTRIBUTE, properties, trigger_name, FallbackMode::REQUIRE_ATTRIBUTE);

        if(!found_trigger_name)
        {
            System::Log("GameComponentFunctions|Missing trigger name parameter, unable to update component");
            return false;
        }

        float scale_delta;
        float duration;
        int ease_func_index;
        int animation_mode;
        FindAttribute(SCALE_ATTRIBUTE, properties, scale_delta, FallbackMode::SET_DEFAULT);
        FindAttribute(DURATION_ATTRIBUTE, properties, duration, FallbackMode::SET_DEFAULT);
        FindAttribute(EASING_FUNC_ATTRIBUTE, properties, ease_func_index, FallbackMode::SET_DEFAULT);
        FindAttribute(ANIMATION_MODE_ATTRIBUTE, properties, animation_mode, FallbackMode::SET_DEFAULT);

        game::AnimationSystem* animation_system = context->GetSystem<game::AnimationSystem>();
        animation_system->AddScaleComponent(
            entity->id, RegisteredTriggerHash(trigger_name), duration, math::ease_functions[ease_func_index], game::AnimationMode(animation_mode), 1.0f, scale_delta);

        return true;
    }

    bool CreateCameraAnimation(mono::Entity* entity, mono::SystemContext* context)
    {
        game::CameraSystem* camera_system = context->GetSystem<game::CameraSystem>();
        camera_system->AllocateCameraAnimation(entity->id);
        return true;
    }

    bool ReleaseCameraAnimation(mono::Entity* entity, mono::SystemContext* context)
    {
        game::CameraSystem* camera_system = context->GetSystem<game::CameraSystem>();
        camera_system->ReleaseCameraAnimation(entity->id);
        return true;
    }

    bool UpdateCameraZoom(mono::Entity* entity, const std::vector<mono::Attribute>& properties, mono::SystemContext* context)
    {
        mono::Event trigger_name;
        const bool found_trigger_name =
            FindAttribute(TRIGGER_NAME_ATTRIBUTE, properties, trigger_name, FallbackMode::REQUIRE_ATTRIBUTE);
        if(!found_trigger_name)
        {
            System::Log("GameComponentFunctions|Missing trigger name parameter, unable to update component");
            return false;
        }

        float zoom_value;
        FindAttribute(ZOOM_LEVEL_ATTRIBUTE, properties, zoom_value, FallbackMode::SET_DEFAULT);

        game::CameraSystem* camera_system = context->GetSystem<game::CameraSystem>();
        camera_system->AddCameraAnimationComponent(entity->id, RegisteredTriggerHash(trigger_name), zoom_value);
        return true;
    }

    bool UpdateCameraPoint(mono::Entity* entity, const std::vector<mono::Attribute>& properties, mono::SystemContext* context)
    {
        mono::Event trigger_name;
        const bool found_trigger_name =
            FindAttribute(TRIGGER_NAME_ATTRIBUTE, properties, trigger_name, FallbackMode::REQUIRE_ATTRIBUTE);
        if(!found_trigger_name)
        {
            System::Log("GameComponentFunctions|Missing trigger name parameter, unable to update component");
            return false;
        }

        game::CameraSystem* camera_system = context->GetSystem<game::CameraSystem>();
        camera_system->AddCameraAnimationComponent(entity->id, RegisteredTriggerHash(trigger_name));
        return true;
    }

    bool UpdateCameraTrackEntity(mono::Entity* entity, const std::vector<mono::Attribute>& properties, mono::SystemContext* context)
    {
        mono::Event trigger_name;
        const bool found_trigger_name =
            FindAttribute(TRIGGER_NAME_ATTRIBUTE, properties, trigger_name, FallbackMode::REQUIRE_ATTRIBUTE);
        if(!found_trigger_name)
        {
            System::Log("GameComponentFunctions|Missing trigger name parameter, unable to update component");
            return false;
        }

        uint32_t entity_reference = 0;
        const bool found_path_property = FindAttribute(ENTITY_REFERENCE_ATTRIBUTE, properties, entity_reference, FallbackMode::REQUIRE_ATTRIBUTE);
        if(!found_path_property)
            return false;

        mono::IEntityManager* entity_manager = context->GetSystem<mono::IEntityManager>();
        const uint32_t referenced_entity_id = entity_manager->GetEntityIdFromUuid(entity_reference);

        game::CameraSystem* camera_system = context->GetSystem<game::CameraSystem>();
        camera_system->AddCameraAnimationComponent(entity->id, RegisteredTriggerHash(trigger_name), referenced_entity_id);
        return true;
    }

    bool CreateCameraRestore(mono::Entity* entity, mono::SystemContext* context)
    {
        game::CameraSystem* camera_system = context->GetSystem<game::CameraSystem>();
        camera_system->AllocateRestoreComponent(entity->id);
        return true;
    }

    bool ReleaseCameraRestore(mono::Entity* entity, mono::SystemContext* context)
    {
        game::CameraSystem* camera_system = context->GetSystem<game::CameraSystem>();
        camera_system->ReleaseRestoreComponent(entity->id);
        return true;
    }

    bool UpdateCameraRestore(mono::Entity* entity, const std::vector<mono::Attribute>& properties, mono::SystemContext* context)
    {
        mono::Event trigger_name;
        const bool found_trigger_name =
            FindAttribute(TRIGGER_NAME_ATTRIBUTE, properties, trigger_name, FallbackMode::REQUIRE_ATTRIBUTE);
        if(!found_trigger_name)
        {
            System::Log("GameComponentFunctions|Missing trigger name parameter, unable to update component");
            return false;
        }

        game::CameraSystem* camera_system = context->GetSystem<game::CameraSystem>();
        camera_system->AddRestoreComponent(entity->id, RegisteredTriggerHash(trigger_name));
        return true;
    }

    bool CreateInteraction(mono::Entity* entity, mono::SystemContext* context)
    {
        game::InteractionSystem* interaction_system = context->GetSystem<game::InteractionSystem>();
        interaction_system->AllocateComponent(entity->id);
        return true;
    }
    
    bool ReleaseInteraction(mono::Entity* entity, mono::SystemContext* context)
    {
        game::InteractionSystem* interaction_system = context->GetSystem<game::InteractionSystem>();
        interaction_system->ReleaseComponent(entity->id);
        return true;
    }
    
    bool UpdateInteraction(mono::Entity* entity, const std::vector<mono::Attribute>& properties, mono::SystemContext* context)
    {
        mono::Event trigger_name;
        const bool found_trigger_name =
            FindAttribute(TRIGGER_NAME_ATTRIBUTE, properties, trigger_name, FallbackMode::REQUIRE_ATTRIBUTE);
        if(!found_trigger_name)
        {
            System::Log("GameComponentFunctions|Missing trigger name parameter, unable to update component");
            return false;
        }

        game::InteractionType interaction_type;
        bool draw_name = false;
        std::string interaction_sound;

        FindAttribute(INTERACTION_TYPE_ATTRIBUTE, properties, (int&)interaction_type, FallbackMode::SET_DEFAULT);
        FindAttribute(DRAW_NAME_ATTRIBUTE, properties, draw_name, FallbackMode::SET_DEFAULT);
        FindAttribute(SOUND_ATTRIBUTE, properties, interaction_sound, FallbackMode::SET_DEFAULT);

        game::InteractionSystem* interaction_system = context->GetSystem<game::InteractionSystem>();
        interaction_system->AddComponent(
            entity->id,
            RegisteredTriggerHash(trigger_name),
            interaction_type,
            draw_name,
            interaction_sound);

        return true;
    }

    bool UpdateInteractionSwitch(mono::Entity* entity, const std::vector<mono::Attribute>& properties, mono::SystemContext* context)
    {
        mono::Event on_trigger_name;
        mono::Event off_trigger_name;
        const bool found_trigger_name =
            FindAttribute(TRIGGER_NAME_ATTRIBUTE, properties, on_trigger_name, FallbackMode::REQUIRE_ATTRIBUTE) &&
            FindAttribute(TRIGGER_NAME_EXIT_ATTRIBUTE, properties, off_trigger_name, FallbackMode::REQUIRE_ATTRIBUTE);
        if(!found_trigger_name)
        {
            System::Log("GameComponentFunctions|Missing trigger name parameter, unable to update component");
            return false;
        }

        game::InteractionType interaction_type;
        bool draw_name = false;
        std::string interaction_sound;

        FindAttribute(INTERACTION_TYPE_ATTRIBUTE, properties, (int&)interaction_type, FallbackMode::SET_DEFAULT);
        FindAttribute(DRAW_NAME_ATTRIBUTE, properties, draw_name, FallbackMode::SET_DEFAULT);
        FindAttribute(SOUND_ATTRIBUTE, properties, interaction_sound, FallbackMode::SET_DEFAULT);

        game::InteractionSystem* interaction_system = context->GetSystem<game::InteractionSystem>();
        interaction_system->AddComponent(
            entity->id,
            RegisteredTriggerHash(on_trigger_name),
            RegisteredTriggerHash(off_trigger_name),
            interaction_type,
            draw_name,
            interaction_sound);


        return true;
    }

    bool CreateDialog(mono::Entity* entity, mono::SystemContext* context)
    {
        game::DialogSystem* dialog_system = context->GetSystem<game::DialogSystem>();
        dialog_system->AllocateComponent(entity->id);
        return true;
    }
    
    bool ReleaseDialog(mono::Entity* entity, mono::SystemContext* context)
    {
        game::DialogSystem* dialog_system = context->GetSystem<game::DialogSystem>();
        dialog_system->ReleaseComponent(entity->id);
        return true;
    }
    
    bool UpdateDialog(mono::Entity* entity, const std::vector<mono::Attribute>& properties, mono::SystemContext* context)
    {
        mono::Event trigger_name;
        bool emit_once;
        game::DialogData dialog;

        FindAttribute(TRIGGER_NAME_ATTRIBUTE, properties, trigger_name, FallbackMode::SET_DEFAULT);
        FindAttribute(EMIT_ONCE_ATTRIBUTE, properties, emit_once, FallbackMode::SET_DEFAULT);
        FindAttribute(DIALOG_SPEAKER_ATTRIBUTE, properties, dialog.speaker, FallbackMode::SET_DEFAULT);
        FindAttribute(TEXT_ATTRIBUTE, properties, dialog.message, FallbackMode::SET_DEFAULT);
        FindAttribute(SPRITE_ATTRIBUTE, properties, dialog.sprite_file, FallbackMode::SET_DEFAULT);
        FindAttribute(DURATION_ATTRIBUTE, properties, dialog.duration, FallbackMode::SET_DEFAULT);

        char sprite_path[1024] = { 0 };
        std::snprintf(sprite_path, std::size(sprite_path), "res/sprites/%s", dialog.sprite_file.c_str());
        dialog.sprite_file = sprite_path;

        game::DialogSystem* dialog_system = context->GetSystem<game::DialogSystem>();
        dialog_system->SetComponentData(entity->id, RegisteredTriggerHash(trigger_name), emit_once, dialog);

        return true;
    }

    bool CreateDialogOption(mono::Entity* entity, mono::SystemContext* context)
    {
        game::DialogSystem* dialog_system = context->GetSystem<game::DialogSystem>();
        dialog_system->AllocateOption(entity->id);
        return true;
    }

    bool ReleaseDialogOption(mono::Entity* entity, mono::SystemContext* context)
    {
        game::DialogSystem* dialog_system = context->GetSystem<game::DialogSystem>();
        dialog_system->ReleaseOptions(entity->id);
        return true;
    }

    bool UpdateDialogOption(mono::Entity* entity, const std::vector<mono::Attribute>& properties, mono::SystemContext* context)
    {
        game::DialogOption option;
        mono::Event trigger_name;
        FindAttribute(TEXT_ATTRIBUTE, properties, option.text, FallbackMode::SET_DEFAULT);
        FindAttribute(TRIGGER_NAME_ATTRIBUTE, properties, trigger_name, FallbackMode::SET_DEFAULT);

        option.trigger_hash = RegisteredTriggerHash(trigger_name);

        game::DialogSystem* dialog_system = context->GetSystem<game::DialogSystem>();
        dialog_system->SetOptionData(entity->id, option);

        return true;
    }

    bool CreateNothing(mono::Entity* entity, mono::SystemContext* context)
    {
        return true;
    }
    bool DestroyNothing(mono::Entity* entity, mono::SystemContext* context)
    {
        return true;
    }

    bool UpdateWeaponLoadout(mono::Entity* entity, const std::vector<mono::Attribute>& properties, mono::SystemContext* context)
    {
        std::string primary;
        std::string secondary;
        std::string tertiary;
        FindAttribute(WEAPON_PRIMARY_ATTRIBUTE, properties, primary, FallbackMode::SET_DEFAULT);
        FindAttribute(WEAPON_SECONDARY_ATTRIBUTE, properties, secondary, FallbackMode::SET_DEFAULT);
        FindAttribute(WEAPON_TERTIARY_ATTRIBUTE, properties, tertiary, FallbackMode::SET_DEFAULT);

        game::WeaponSystem* weapon_system = context->GetSystem<game::WeaponSystem>();
        weapon_system->SetWeaponLoadout(entity->id, primary, secondary, tertiary);

        return true;
    }

    bool CreateSound(mono::Entity* entity, mono::SystemContext* context)
    {
        game::SoundSystem* sound_system = context->GetSystem<game::SoundSystem>();
        sound_system->AllocateSoundComponent(entity->id);
        return true;
    }

    bool ReleaseSound(mono::Entity* entity, mono::SystemContext* context)
    {
        game::SoundSystem* sound_system = context->GetSystem<game::SoundSystem>();
        sound_system->ReleaseSoundComponent(entity->id);
        return true;
    }

    bool UpdateSound(mono::Entity* entity, const std::vector<mono::Attribute>& properties, mono::SystemContext* context)
    {
        std::string sound_file;
        mono::Event play_trigger;
        mono::Event stop_trigger;
        uint32_t parameters = 0;

        FindAttribute(SOUND_ATTRIBUTE, properties, sound_file, FallbackMode::SET_DEFAULT);
        FindAttribute(SOUND_PLAY_PARAMETERS, properties, parameters, FallbackMode::SET_DEFAULT);
        FindAttribute(ENABLE_TRIGGER_ATTRIBUTE, properties, play_trigger, FallbackMode::SET_DEFAULT);
        FindAttribute(DISABLE_TRIGGER_ATTRIBUTE, properties, stop_trigger, FallbackMode::SET_DEFAULT);

        game::SoundSystem* sound_system = context->GetSystem<game::SoundSystem>();
        sound_system->SetSoundComponentData(
            entity->id,
            sound_file,
            game::SoundInstancePlayParameter(parameters),
            RegisteredTriggerHash(play_trigger),
            RegisteredTriggerHash(stop_trigger));
        return true;
    }


    bool CreateTeleportPlayer(mono::Entity* entity, mono::SystemContext* context)
    {
        game::TeleportSystem* teleport_system = context->GetSystem<game::TeleportSystem>();
        teleport_system->AllocateTeleportPlayer(entity->id);
        return true;
    }

    bool ReleaseTeleportPlayer(mono::Entity* entity, mono::SystemContext* context)
    {
        game::TeleportSystem* teleport_system = context->GetSystem<game::TeleportSystem>();
        teleport_system->ReleaseTeleportPlayer(entity->id);
        return true;
    }

    bool UpdateTeleportPlayer(mono::Entity* entity, const std::vector<mono::Attribute>& properties, mono::SystemContext* context)
    {
        mono::Event trigger_name;
        FindAttribute(TRIGGER_NAME_ATTRIBUTE, properties, trigger_name, FallbackMode::SET_DEFAULT);

        game::TeleportSystem* teleport_system = context->GetSystem<game::TeleportSystem>();
        teleport_system->UpdateTeleportPlayer(entity->id, RegisteredTriggerHash(trigger_name));

        return true;
    }

    bool CreateEntityTracker(mono::Entity* entity, mono::SystemContext* context)
    {
        game::WorldEntityTrackingSystem* tracking_system = context->GetSystem<game::WorldEntityTrackingSystem>();
        tracking_system->AllocateEntityTracker(entity->id);
        return true;
    }

    bool ReleaseEntityTracker(mono::Entity* entity, mono::SystemContext* context)
    {
        game::WorldEntityTrackingSystem* tracking_system = context->GetSystem<game::WorldEntityTrackingSystem>();
        tracking_system->ReleaseEntityTracker(entity->id);
        return true;
    }

    bool UpdateEntityTracker(mono::Entity* entity, const std::vector<mono::Attribute>& properties, mono::SystemContext* context)
    {
        int entity_type;
        bool start_enabled;
        mono::Event enable_trigger;
        mono::Event disable_trigger;
        FindAttribute(ENTITY_TYPE_ATTRIBUTE, properties, entity_type, FallbackMode::SET_DEFAULT);
        FindAttribute(START_ENABLED_ATTRIBUTE, properties, start_enabled, FallbackMode::SET_DEFAULT);
        FindAttribute(ENABLE_TRIGGER_ATTRIBUTE, properties, enable_trigger, FallbackMode::SET_DEFAULT);
        FindAttribute(DISABLE_TRIGGER_ATTRIBUTE, properties, disable_trigger, FallbackMode::SET_DEFAULT);


        game::WorldEntityTrackingSystem* tracking_system = context->GetSystem<game::WorldEntityTrackingSystem>();
        tracking_system->UpdateEntityTracker(
            entity->id,
            game::EntityType(entity_type),
            start_enabled,
            RegisteredTriggerHash(enable_trigger),
            RegisteredTriggerHash(disable_trigger));

        return true;
    }

    bool CreateEntityTarget(mono::Entity* entity, mono::SystemContext* context)
    {
        game::TargetSystem* target_system = context->GetSystem<game::TargetSystem>();
        target_system->AllocateTarget(entity->id);
        return true;
    }

    bool ReleaseEntityTarget(mono::Entity* entity, mono::SystemContext* context)
    {
        game::TargetSystem* target_system = context->GetSystem<game::TargetSystem>();
        target_system->ReleaseTarget(entity->id);
        return true;
    }

    bool UpdateEntityTarget(mono::Entity* entity, const std::vector<mono::Attribute>& properties, mono::SystemContext* context)
    {
        int faction;
        int priority;
        FindAttribute(TARGET_FACTION_ATTRIBUTE, properties, faction, FallbackMode::SET_DEFAULT);
        FindAttribute(PRIORITY_ATTRIBUTE, properties, priority, FallbackMode::SET_DEFAULT);

        game::TargetSystem* target_system = context->GetSystem<game::TargetSystem>();
        target_system->SetTargetData(entity->id, game::TargetFaction(faction), priority);
        return true;
    }

    bool CreateMissionTracker(mono::Entity* entity, mono::SystemContext* context)
    {
        game::MissionSystem* mission_system = context->GetSystem<game::MissionSystem>();
        mission_system->AllocateMission(entity->id);
        return true;
    }
    bool ReleaseMissionTracker(mono::Entity* entity, mono::SystemContext* context)
    {
        game::MissionSystem* mission_system = context->GetSystem<game::MissionSystem>();
        mission_system->ReleaseMission(entity->id);
        return true;
    }
    bool UpdateMissionTracker(mono::Entity* entity, const std::vector<mono::Attribute>& properties, mono::SystemContext* context)
    {
        std::string mission_name;
        std::string mission_description;
        bool time_based;
        float time_s;
        bool fail_on_timeout;
        bool replayable;
        FindAttribute(NAME_ATTRIBUTE, properties, mission_name, FallbackMode::SET_DEFAULT);
        FindAttribute(SUB_TEXT_ATTRIBUTE, properties, mission_description, FallbackMode::SET_DEFAULT);
        FindAttribute(TIME_BASED_ATTRIBUTE, properties, time_based, FallbackMode::SET_DEFAULT);
        FindAttribute(TIME_ATTRIBUTE, properties, time_s, FallbackMode::SET_DEFAULT);
        FindAttribute(FAIL_ON_TIMEOUT_ATTRIBUTE, properties, fail_on_timeout, FallbackMode::SET_DEFAULT);
        FindAttribute(REPLAYABLE_ATTRIBUTE, properties, replayable, FallbackMode::SET_DEFAULT);

        game::MissionSystem* mission_system = context->GetSystem<game::MissionSystem>();
        mission_system->SetMissionData(entity->id, mission_name, mission_description, time_based, time_s, fail_on_timeout, replayable);

        return true;
    }

    bool CreateMissionTriggers(mono::Entity* entity, mono::SystemContext* context)
    {
        return true;
    }

    bool ReleaseMissionTriggers(mono::Entity* entity, mono::SystemContext* context)
    {
        game::MissionSystem* mission_system = context->GetSystem<game::MissionSystem>();
        mission_system->SetMissionTriggers(entity->id, hash::NO_HASH, hash::NO_HASH, hash::NO_HASH);
        return true;
    }

    bool UpdateMissionTriggers(mono::Entity* entity, const std::vector<mono::Attribute>& properties, mono::SystemContext* context)
    {
        mono::Event trigger_name;
        mono::Event completed_trigger_name;
        mono::Event failed_trigger_name;
        FindAttribute(TRIGGER_NAME_ATTRIBUTE, properties, trigger_name, FallbackMode::SET_DEFAULT);
        FindAttribute(COMPLETED_TRIGGER_ATTRIBUTE, properties, completed_trigger_name, FallbackMode::SET_DEFAULT);
        FindAttribute(FAILED_TRIGGER_ATTRIBUTE, properties, failed_trigger_name, FallbackMode::SET_DEFAULT);

        game::MissionSystem* mission_system = context->GetSystem<game::MissionSystem>();
        mission_system->SetMissionTriggers(
            entity->id,
            RegisteredTriggerHash(trigger_name),
            RegisteredTriggerHash(completed_trigger_name),
            RegisteredTriggerHash(failed_trigger_name));

        return true;
    }

    bool CreateMissionWorldStateReset(mono::Entity* entity, mono::SystemContext* context)
    {
        context->GetSystem<game::MissionSystem>()->AllocateMissionWorldStateReset(entity->id);
        return true;
    }

    bool ReleaseMissionWorldStateReset(mono::Entity* entity, mono::SystemContext* context)
    {
        context->GetSystem<game::MissionSystem>()->ReleaseMissionWorldStateReset(entity->id);
        return true;
    }

    bool UpdateMissionWorldStateReset(mono::Entity* entity, const std::vector<mono::Attribute>& properties, mono::SystemContext* context)
    {
        std::string key;
        int value;
        FindAttribute(WORLD_STATE_KEY_ATTRIBUTE, properties, key, FallbackMode::SET_DEFAULT);
        FindAttribute(WORLD_STATE_INT_ATTRIBUTE, properties, value, FallbackMode::SET_DEFAULT);

        context->GetSystem<game::MissionSystem>()->SetMissionWorldStateResetData(entity->id, key, value);
        return true;
    }

    bool CreateMissionWorldState(mono::Entity* entity, mono::SystemContext* context)
    {
        return true;
    }

    bool ReleaseMissionWorldState(mono::Entity* entity, mono::SystemContext* context)
    {
        game::MissionSystem* mission_system = context->GetSystem<game::MissionSystem>();
        mission_system->SetMissionWorldStateKey(entity->id, std::string());
        return true;
    }

    bool UpdateMissionWorldState(mono::Entity* entity, const std::vector<mono::Attribute>& properties, mono::SystemContext* context)
    {
        std::string world_state_key;
        FindAttribute(WORLD_STATE_KEY_ATTRIBUTE, properties, world_state_key, FallbackMode::SET_DEFAULT);

        game::MissionSystem* mission_system = context->GetSystem<game::MissionSystem>();
        mission_system->SetMissionWorldStateKey(entity->id, world_state_key);
        return true;
    }

    bool CreateMissionActivator(mono::Entity* entity, mono::SystemContext* context)
    {
        game::MissionSystem* mission_system = context->GetSystem<game::MissionSystem>();
        mission_system->AllocateMissionActivator(entity->id);
        return true;
    }
    bool ReleaseMissionActivator(mono::Entity* entity, mono::SystemContext* context)
    {
        game::MissionSystem* mission_system = context->GetSystem<game::MissionSystem>();
        mission_system->ReleaseMissionActivator(entity->id);
        return true;
    }
    bool UpdateMissionActivator(mono::Entity* entity, const std::vector<mono::Attribute>& properties, mono::SystemContext* context)
    {
        mono::Event trigger_name;
        bool emit_once;
        FindAttribute(TRIGGER_NAME_ATTRIBUTE, properties, trigger_name, FallbackMode::SET_DEFAULT);
        FindAttribute(EMIT_ONCE_ATTRIBUTE, properties, emit_once, FallbackMode::SET_DEFAULT);

        game::MissionSystem* mission_system = context->GetSystem<game::MissionSystem>();
        mission_system->SetMissionActivatorData(
            entity->id, RegisteredTriggerHash(trigger_name), emit_once);

        return true;
    }

    bool CreateMissionReward(mono::Entity* entity, mono::SystemContext* context)
    {
        game::MissionSystem* mission_system = context->GetSystem<game::MissionSystem>();
        mission_system->AllocateMissionReward(entity->id);
        return true;
    }
    bool ReleaseMissionReward(mono::Entity* entity, mono::SystemContext* context)
    {
        game::MissionSystem* mission_system = context->GetSystem<game::MissionSystem>();
        mission_system->ReleaseMissionReward(entity->id);
        return true;
    }
    bool UpdateMissionReward(mono::Entity* entity, const std::vector<mono::Attribute>& properties, mono::SystemContext* context)
    {
        int chips;
        int rubble;
        int experience;
        FindAttribute(REWARD_CHIPS_ATTRIBUTE, properties, chips, FallbackMode::SET_DEFAULT);
        FindAttribute(REWARD_RUBBLE_ATTRIBUTE, properties, rubble, FallbackMode::SET_DEFAULT);
        FindAttribute(REWARD_EXPERIENCE_ATTRIBUTE, properties, experience, FallbackMode::SET_DEFAULT);

        game::MissionSystem* mission_system = context->GetSystem<game::MissionSystem>();
        mission_system->SetMissionRewardData(entity->id, chips, rubble, experience);

        return true;
    }

    bool CreateMissionLocation(mono::Entity* entity, mono::SystemContext* context)
    {
        game::MissionSystem* mission_system = context->GetSystem<game::MissionSystem>();
        mission_system->AllocateMissionLocation(entity->id);
        return true;
    }
    bool ReleaseMissionLocation(mono::Entity* entity, mono::SystemContext* context)
    {
        game::MissionSystem* mission_system = context->GetSystem<game::MissionSystem>();
        mission_system->ReleaseMissionLocation(entity->id);
        return true;
    }

    bool CreatePhysicsImpulse(mono::Entity* entity, mono::SystemContext* context)
    {
        game::GamePhysicsSystem* game_physics = context->GetSystem<game::GamePhysicsSystem>();
        game_physics->AllocateImpulse(entity->id);
        return true;
    }

    bool ReleasePhysicsImpulse(mono::Entity* entity, mono::SystemContext* context)
    {
        game::GamePhysicsSystem* game_physics = context->GetSystem<game::GamePhysicsSystem>();
        game_physics->ReleaseImpulse(entity->id);
        return true;
    }

    bool UpdatePhysicsImpulse(mono::Entity* entity, const std::vector<mono::Attribute>& properties, mono::SystemContext* context)
    {
        float impulse_strength = 1.0f;
        FindAttribute(STRENGTH_ATTRIBUTE, properties, impulse_strength, FallbackMode::SET_DEFAULT);

        game::GamePhysicsSystem* game_physics = context->GetSystem<game::GamePhysicsSystem>();
        game_physics->UpdateImpulse(entity->id, impulse_strength);

        return true;
    }

    bool CreatePathFollower(mono::Entity* entity, mono::SystemContext* context)
    {
        game::PathFollowerSystem* path_follower_system = context->GetSystem<game::PathFollowerSystem>();
        path_follower_system->AllocatePathFollower(entity->id);
        return true;
    }

    bool ReleasePathFollower(mono::Entity* entity, mono::SystemContext* context)
    {
        game::PathFollowerSystem* path_follower_system = context->GetSystem<game::PathFollowerSystem>();
        path_follower_system->ReleasePathFollower(entity->id);
        return true;
    }

    bool UpdatePathFollower(mono::Entity* entity, const std::vector<mono::Attribute>& properties, mono::SystemContext* context)
    {
        uint32_t path_entity_reference = mono::INVALID_ID;
        float speed;
        bool loop;
        bool ping_pong;
        bool apply_rotation;
        math::Vector offset;
        bool manual_control;
        std::string start_tag;

        FindAttribute(ENTITY_REFERENCE_ATTRIBUTE, properties, path_entity_reference, FallbackMode::SET_DEFAULT);
        FindAttribute(PATH_START_TAG_ATTRIBUTE, properties, start_tag, FallbackMode::SET_DEFAULT);
        FindAttribute(PATH_SPEED_ATTRIBUTE, properties, speed, FallbackMode::SET_DEFAULT);
        FindAttribute(PATH_LOOP_ATTRIBUTE, properties, loop, FallbackMode::SET_DEFAULT);
        FindAttribute(PING_PONG_ATTRIBUTE, properties, ping_pong, FallbackMode::SET_DEFAULT);
        FindAttribute(APPLY_ROTATION_ATTRIBUTE, properties, apply_rotation, FallbackMode::SET_DEFAULT);
        FindAttribute(OFFSET_ATTRIBUTE, properties, offset, FallbackMode::SET_DEFAULT);
        FindAttribute(MANUAL_CONTROL_ATTRIBUTE, properties, manual_control, FallbackMode::SET_DEFAULT);

        game::PathFollowerSystem* path_follower_system = context->GetSystem<game::PathFollowerSystem>();
        path_follower_system->SetPathFollowerData(
            entity->id, path_entity_reference, speed, loop, ping_pong, apply_rotation, offset, manual_control);
        path_follower_system->SetStartTag(entity->id, start_tag);

        return true;
    }

    bool CreateTrainCar(mono::Entity* entity, mono::SystemContext* context)
    {
        game::TrainCarSystem* train_car_system = context->GetSystem<game::TrainCarSystem>();
        train_car_system->AllocateTrainCar(entity->id);
        return true;
    }

    bool ReleaseTrainCar(mono::Entity* entity, mono::SystemContext* context)
    {
        game::TrainCarSystem* train_car_system = context->GetSystem<game::TrainCarSystem>();
        train_car_system->ReleaseTrainCar(entity->id);
        return true;
    }

    bool UpdateTrainCar(mono::Entity* entity, const std::vector<mono::Attribute>& properties, mono::SystemContext* context)
    {
        float coupling_distance;
        bool is_locomotive;
        FindAttribute(COUPLING_DISTANCE_ATTRIBUTE, properties, coupling_distance, FallbackMode::SET_DEFAULT);
        FindAttribute(IS_LOCOMOTIVE_ATTRIBUTE, properties, is_locomotive, FallbackMode::SET_DEFAULT);

        game::TrainCarSystem* train_car_system = context->GetSystem<game::TrainCarSystem>();
        train_car_system->SetTrainCarData(entity->id, coupling_distance, is_locomotive);

        return true;
    }

    bool CreateRailwaySwitch(mono::Entity* entity, mono::SystemContext* context)
    {
        game::RailwaySystem* railway_system = context->GetSystem<game::RailwaySystem>();
        railway_system->AllocateSwitch(entity->id);
        return true;
    }

    bool ReleaseRailwaySwitch(mono::Entity* entity, mono::SystemContext* context)
    {
        game::RailwaySystem* railway_system = context->GetSystem<game::RailwaySystem>();
        railway_system->ReleaseSwitch(entity->id);
        return true;
    }

    bool UpdateRailwaySwitch(mono::Entity* entity, const std::vector<mono::Attribute>& properties, mono::SystemContext* context)
    {
        uint32_t trunk_track_reference = mono::INVALID_ID;
        uint32_t primary_track_reference = mono::INVALID_ID;
        uint32_t alt_track_reference = mono::INVALID_ID;
        bool use_alt_branch;
        mono::Event trigger_name;
        mono::Event primary_trigger_name;
        mono::Event alt_trigger_name;

        FindAttribute(ENTITY_REFERENCE_ATTRIBUTE, properties, trunk_track_reference, FallbackMode::SET_DEFAULT);
        FindAttribute(SWITCH_PRIMARY_TRACK_ATTRIBUTE, properties, primary_track_reference, FallbackMode::SET_DEFAULT);
        FindAttribute(SWITCH_ALT_TRACK_ATTRIBUTE, properties, alt_track_reference, FallbackMode::SET_DEFAULT);
        FindAttribute(SWITCH_USE_ALT_BRANCH_ATTRIBUTE, properties, use_alt_branch, FallbackMode::SET_DEFAULT);
        FindAttribute(TRIGGER_NAME_ATTRIBUTE, properties, trigger_name, FallbackMode::SET_DEFAULT);
        FindAttribute(SWITCH_PRIMARY_TRIGGER_ATTRIBUTE, properties, primary_trigger_name, FallbackMode::SET_DEFAULT);
        FindAttribute(SWITCH_ALT_TRIGGER_ATTRIBUTE, properties, alt_trigger_name, FallbackMode::SET_DEFAULT);

        game::RailwaySystem* railway_system = context->GetSystem<game::RailwaySystem>();
        railway_system->SetSwitchData(
            entity->id, trunk_track_reference, primary_track_reference, alt_track_reference, use_alt_branch,
            RegisteredTriggerHash(trigger_name),
            RegisteredTriggerHash(primary_trigger_name),
            RegisteredTriggerHash(alt_trigger_name));

        return true;
    }

    bool CreateRailwayStation(mono::Entity* entity, mono::SystemContext* context)
    {
        game::RailwaySystem* railway_system = context->GetSystem<game::RailwaySystem>();
        railway_system->AllocateStation(entity->id);
        return true;
    }

    bool ReleaseRailwayStation(mono::Entity* entity, mono::SystemContext* context)
    {
        game::RailwaySystem* railway_system = context->GetSystem<game::RailwaySystem>();
        railway_system->ReleaseStation(entity->id);
        return true;
    }

    bool UpdateRailwayStation(mono::Entity* entity, const std::vector<mono::Attribute>& properties, mono::SystemContext* context)
    {
        std::string name;
        FindAttribute(NAME_ATTRIBUTE, properties, name, FallbackMode::SET_DEFAULT);

        game::RailwaySystem* railway_system = context->GetSystem<game::RailwaySystem>();
        railway_system->SetStationData(entity->id, name);

        return true;
    }

    bool CreateWorldStateSetBool(mono::Entity* entity, mono::SystemContext* context)
    {
        context->GetSystem<game::WorldStateSystem>()->AllocateSetBool(entity->id);
        return true;
    }

    bool ReleaseWorldStateSetBool(mono::Entity* entity, mono::SystemContext* context)
    {
        context->GetSystem<game::WorldStateSystem>()->ReleaseSetBool(entity->id);
        return true;
    }

    bool UpdateWorldStateSetBool(mono::Entity* entity, const std::vector<mono::Attribute>& properties, mono::SystemContext* context)
    {
        mono::Event trigger_name;
        int operation;
        game::WorldStateSetBoolComponent data;
        FindAttribute(TRIGGER_NAME_ATTRIBUTE, properties, trigger_name, FallbackMode::SET_DEFAULT);
        FindAttribute(WORLD_STATE_KEY_ATTRIBUTE, properties, data.key, FallbackMode::SET_DEFAULT);
        FindAttribute(WORLD_STATE_BOOL_OPERATION_ATTRIBUTE, properties, operation, FallbackMode::SET_DEFAULT);
        FindAttribute(WORLD_STATE_BOOL_ATTRIBUTE, properties, data.value, FallbackMode::SET_DEFAULT);

        data.operation = game::WorldStateBoolOperation(operation);
        data.trigger_hash = RegisteredTriggerHash(trigger_name);

        context->GetSystem<game::WorldStateSystem>()->SetSetBoolData(entity->id, data);
        return true;
    }

    bool CreateWorldStateSetInt(mono::Entity* entity, mono::SystemContext* context)
    {
        context->GetSystem<game::WorldStateSystem>()->AllocateSetInt(entity->id);
        return true;
    }

    bool ReleaseWorldStateSetInt(mono::Entity* entity, mono::SystemContext* context)
    {
        context->GetSystem<game::WorldStateSystem>()->ReleaseSetInt(entity->id);
        return true;
    }

    bool UpdateWorldStateSetInt(mono::Entity* entity, const std::vector<mono::Attribute>& properties, mono::SystemContext* context)
    {
        mono::Event trigger_name;
        int operation;
        game::WorldStateSetIntComponent data;
        FindAttribute(TRIGGER_NAME_ATTRIBUTE, properties, trigger_name, FallbackMode::SET_DEFAULT);
        FindAttribute(WORLD_STATE_KEY_ATTRIBUTE, properties, data.key, FallbackMode::SET_DEFAULT);
        FindAttribute(WORLD_STATE_INT_OPERATION_ATTRIBUTE, properties, operation, FallbackMode::SET_DEFAULT);
        FindAttribute(WORLD_STATE_INT_ATTRIBUTE, properties, data.value, FallbackMode::SET_DEFAULT);

        data.operation = game::WorldStateIntOperation(operation);
        data.trigger_hash = RegisteredTriggerHash(trigger_name);

        context->GetSystem<game::WorldStateSystem>()->SetSetIntData(entity->id, data);
        return true;
    }

    bool CreateWorldStateBoolCondition(mono::Entity* entity, mono::SystemContext* context)
    {
        context->GetSystem<game::WorldStateSystem>()->AllocateBoolCondition(entity->id);
        return true;
    }

    bool ReleaseWorldStateBoolCondition(mono::Entity* entity, mono::SystemContext* context)
    {
        context->GetSystem<game::WorldStateSystem>()->ReleaseBoolCondition(entity->id);
        return true;
    }

    bool UpdateWorldStateBoolCondition(mono::Entity* entity, const std::vector<mono::Attribute>& properties, mono::SystemContext* context)
    {
        mono::Event true_trigger;
        mono::Event false_trigger;
        game::WorldStateBoolConditionComponent data;
        FindAttribute(WORLD_STATE_KEY_ATTRIBUTE, properties, data.key, FallbackMode::SET_DEFAULT);
        FindAttribute(WORLD_STATE_BOOL_ATTRIBUTE, properties, data.value, FallbackMode::SET_DEFAULT);
        FindAttribute(WORLD_STATE_TRUE_TRIGGER_ATTRIBUTE, properties, true_trigger, FallbackMode::SET_DEFAULT);
        FindAttribute(WORLD_STATE_FALSE_TRIGGER_ATTRIBUTE, properties, false_trigger, FallbackMode::SET_DEFAULT);

        data.true_trigger_hash = RegisteredTriggerHash(true_trigger);
        data.false_trigger_hash = RegisteredTriggerHash(false_trigger);

        context->GetSystem<game::WorldStateSystem>()->SetBoolConditionData(entity->id, data);
        return true;
    }

    bool CreateWorldStateIntCondition(mono::Entity* entity, mono::SystemContext* context)
    {
        context->GetSystem<game::WorldStateSystem>()->AllocateIntCondition(entity->id);
        return true;
    }

    bool ReleaseWorldStateIntCondition(mono::Entity* entity, mono::SystemContext* context)
    {
        context->GetSystem<game::WorldStateSystem>()->ReleaseIntCondition(entity->id);
        return true;
    }

    bool UpdateWorldStateIntCondition(mono::Entity* entity, const std::vector<mono::Attribute>& properties, mono::SystemContext* context)
    {
        int comparison;
        mono::Event true_trigger;
        mono::Event false_trigger;
        game::WorldStateIntConditionComponent data;
        FindAttribute(WORLD_STATE_KEY_ATTRIBUTE, properties, data.key, FallbackMode::SET_DEFAULT);
        FindAttribute(WORLD_STATE_COMPARISON_ATTRIBUTE, properties, comparison, FallbackMode::SET_DEFAULT);
        FindAttribute(WORLD_STATE_INT_ATTRIBUTE, properties, data.value, FallbackMode::SET_DEFAULT);
        FindAttribute(WORLD_STATE_TRUE_TRIGGER_ATTRIBUTE, properties, true_trigger, FallbackMode::SET_DEFAULT);
        FindAttribute(WORLD_STATE_FALSE_TRIGGER_ATTRIBUTE, properties, false_trigger, FallbackMode::SET_DEFAULT);

        data.comparison = game::WorldStateComparison(comparison);
        data.true_trigger_hash = RegisteredTriggerHash(true_trigger);
        data.false_trigger_hash = RegisteredTriggerHash(false_trigger);

        context->GetSystem<game::WorldStateSystem>()->SetIntConditionData(entity->id, data);
        return true;
    }

    bool CreateLevelExit(mono::Entity* entity, mono::SystemContext* context)
    {
        context->GetSystem<game::LevelTransitionSystem>()->AllocateLevelExit(entity->id);
        return true;
    }

    bool ReleaseLevelExit(mono::Entity* entity, mono::SystemContext* context)
    {
        context->GetSystem<game::LevelTransitionSystem>()->ReleaseLevelExit(entity->id);
        return true;
    }

    bool UpdateLevelExit(mono::Entity* entity, const std::vector<mono::Attribute>& properties, mono::SystemContext* context)
    {
        mono::Event trigger_name;
        std::string target_level;
        std::string entry_tag;
        FindAttribute(TRIGGER_NAME_ATTRIBUTE, properties, trigger_name, FallbackMode::SET_DEFAULT);
        FindAttribute(TARGET_LEVEL_ATTRIBUTE, properties, target_level, FallbackMode::SET_DEFAULT);
        FindAttribute(ENTRY_TAG_ATTRIBUTE, properties, entry_tag, FallbackMode::SET_DEFAULT);

        context->GetSystem<game::LevelTransitionSystem>()->SetLevelExitData(
            entity->id, RegisteredTriggerHash(trigger_name), target_level, entry_tag);
        return true;
    }

    bool CreateBoidSwarm(mono::Entity* entity, mono::SystemContext* context)
    {
        context->GetSystem<game::BoidSystem>()->AllocateSwarm(entity->id);
        return true;
    }

    bool ReleaseBoidSwarm(mono::Entity* entity, mono::SystemContext* context)
    {
        context->GetSystem<game::BoidSystem>()->ReleaseSwarm(entity->id);
        return true;
    }

    bool UpdateBoidSwarm(mono::Entity* entity, const std::vector<mono::Attribute>& properties, mono::SystemContext* context)
    {
        std::vector<uint32_t> member_uuids;
        float wander_radius;
        float speed;
        FindAttribute(ENTITY_REFERENCE_LIST_ATTRIBUTE, properties, member_uuids, FallbackMode::SET_DEFAULT);
        FindAttribute(RADIUS_ATTRIBUTE, properties, wander_radius, FallbackMode::SET_DEFAULT);
        FindAttribute(MOVE_SPEED_ATTRIBUTE, properties, speed, FallbackMode::SET_DEFAULT);

        context->GetSystem<game::BoidSystem>()->SetSwarmData(entity->id, member_uuids, wander_radius, speed);
        return true;
    }

    bool CreateWander(mono::Entity* entity, mono::SystemContext* context)
    {
        return true;
    }

    bool ReleaseWander(mono::Entity* entity, mono::SystemContext* context)
    {
        game::EntityLogicSystem* logic_system = context->GetSystem<game::EntityLogicSystem>();
        if(logic_system->HasLogic(entity->id))
            logic_system->ReleaseLogic(entity->id);
        return true;
    }

    bool UpdateWander(mono::Entity* entity, const std::vector<mono::Attribute>& properties, mono::SystemContext* context)
    {
        game::WanderSettings settings;
        FindAttribute(ENTITY_REFERENCE_ATTRIBUTE, properties, settings.path_entity_uuid, FallbackMode::SET_DEFAULT);
        FindAttribute(PAUSE_INTERVAL_ATTRIBUTE, properties, settings.pause_interval, FallbackMode::SET_DEFAULT);
        FindAttribute(APPROACH_DISTANCE_ATTRIBUTE, properties, settings.approach_distance, FallbackMode::SET_DEFAULT);
        FindAttribute(MOVE_SPEED_ATTRIBUTE, properties, settings.speed, FallbackMode::SET_DEFAULT);

        // The logic is the component, it's made again with the new settings.
        game::EntityLogicSystem* logic_system = context->GetSystem<game::EntityLogicSystem>();
        if(logic_system->HasLogic(entity->id))
            logic_system->ReleaseLogic(entity->id);

        logic_system->AddLogic(entity->id, new game::WanderController(entity->id, settings, context));
        return true;
    }

    bool CreateCargo(mono::Entity* entity, mono::SystemContext* context)
    {
        game::TrainZoneSystem* zone_system = context->GetSystem<game::TrainZoneSystem>();
        zone_system->AllocateCargo(entity->id);
        return true;
    }

    bool ReleaseCargo(mono::Entity* entity, mono::SystemContext* context)
    {
        game::TrainZoneSystem* zone_system = context->GetSystem<game::TrainZoneSystem>();
        zone_system->ReleaseCargo(entity->id);
        return true;
    }

    bool UpdateCargo(mono::Entity* entity, const std::vector<mono::Attribute>& properties, mono::SystemContext* context)
    {
        std::string name;
        int value;
        std::string destination;
        FindAttribute(NAME_ATTRIBUTE, properties, name, FallbackMode::SET_DEFAULT);
        FindAttribute(CARGO_VALUE_ATTRIBUTE, properties, value, FallbackMode::SET_DEFAULT);
        FindAttribute(CARGO_DESTINATION_ATTRIBUTE, properties, destination, FallbackMode::SET_DEFAULT);

        game::TrainZoneSystem* zone_system = context->GetSystem<game::TrainZoneSystem>();
        zone_system->SetCargoData(entity->id, name, value, destination);

        return true;
    }

    bool CreateLoadingZone(mono::Entity* entity, mono::SystemContext* context)
    {
        game::TrainZoneSystem* zone_system = context->GetSystem<game::TrainZoneSystem>();
        zone_system->AllocateLoadingZone(entity->id);
        return true;
    }

    bool ReleaseLoadingZone(mono::Entity* entity, mono::SystemContext* context)
    {
        game::TrainZoneSystem* zone_system = context->GetSystem<game::TrainZoneSystem>();
        zone_system->ReleaseLoadingZone(entity->id);
        return true;
    }

    bool UpdateLoadingZone(mono::Entity* entity, const std::vector<mono::Attribute>& properties, mono::SystemContext* context)
    {
        math::Vector size;
        float transfer_duration_s;
        mono::Event trigger_name;
        FindAttribute(SIZE_ATTRIBUTE, properties, size, FallbackMode::SET_DEFAULT);
        FindAttribute(TRANSFER_DURATION_ATTRIBUTE, properties, transfer_duration_s, FallbackMode::SET_DEFAULT);
        FindAttribute(TRIGGER_NAME_ATTRIBUTE, properties, trigger_name, FallbackMode::SET_DEFAULT);

        game::TrainZoneSystem* zone_system = context->GetSystem<game::TrainZoneSystem>();
        zone_system->SetLoadingZoneData(entity->id, size, transfer_duration_s, RegisteredTriggerHash(trigger_name));

        return true;
    }

    bool CreateDropOffZone(mono::Entity* entity, mono::SystemContext* context)
    {
        game::TrainZoneSystem* zone_system = context->GetSystem<game::TrainZoneSystem>();
        zone_system->AllocateDropOffZone(entity->id);
        return true;
    }

    bool ReleaseDropOffZone(mono::Entity* entity, mono::SystemContext* context)
    {
        game::TrainZoneSystem* zone_system = context->GetSystem<game::TrainZoneSystem>();
        zone_system->ReleaseDropOffZone(entity->id);
        return true;
    }

    bool UpdateDropOffZone(mono::Entity* entity, const std::vector<mono::Attribute>& properties, mono::SystemContext* context)
    {
        math::Vector size;
        float transfer_duration_s;
        std::string destination;
        std::string world_state_key;
        FindAttribute(SIZE_ATTRIBUTE, properties, size, FallbackMode::SET_DEFAULT);
        FindAttribute(TRANSFER_DURATION_ATTRIBUTE, properties, transfer_duration_s, FallbackMode::SET_DEFAULT);
        FindAttribute(CARGO_DESTINATION_ATTRIBUTE, properties, destination, FallbackMode::SET_DEFAULT);
        FindAttribute(WORLD_STATE_KEY_ATTRIBUTE, properties, world_state_key, FallbackMode::SET_DEFAULT);

        game::TrainZoneSystem* zone_system = context->GetSystem<game::TrainZoneSystem>();
        zone_system->SetDropOffZoneData(entity->id, size, transfer_duration_s, destination, world_state_key);

        return true;
    }
}

void game::RegisterGameComponents(mono::IEntityManager* entity_manager)
{
    entity_manager->RegisterComponent(PHYSICS_COMPONENT, CreatePhysics, ReleasePhysics, UpdatePhysics);
    entity_manager->RegisterComponent(CIRCLE_SHAPE_COMPONENT, CreateShape, ReleaseShape, UpdateCircleShape);
    entity_manager->RegisterComponent(BOX_SHAPE_COMPONENT, CreateShape, ReleaseShape, UpdateBoxShape);
    entity_manager->RegisterComponent(SEGMENT_SHAPE_COMPONENT, CreateShape, ReleaseShape, UpdateSegmentShape);
    entity_manager->RegisterComponent(POLYGON_SHAPE_COMPONENT, CreateShape, ReleaseShape, UpdatePolygonShape);
    entity_manager->RegisterComponent(HEALTH_COMPONENT, CreateHealth, ReleaseHealth, UpdateHealth);
    entity_manager->RegisterComponent(SHOCKWAVE_COMPONENT, CreateShockwave, ReleaseShockwave, UpdateShockwave);
    entity_manager->RegisterComponent(BEHAVIOUR_COMPONENT, CreateEntityLogic, ReleaseEntityLogic, UpdateEntityLogic);
    entity_manager->RegisterComponent(SPAWN_POINT_COMPONENT, CreateSpawnPoint, ReleaseSpawnPoint, UpdateSpawnPoint);
    entity_manager->RegisterComponent(ENTITY_SPAWN_POINT_COMPONENT, CreateEntitySpawnPoint, ReleaseEntitySpawnPoint, UpdateEntitySpawnPoint);
    entity_manager->RegisterComponent(DESPAWN_ENTITY_COMPONENT, CreateDespawnEntity, ReleaseDespawnEntity, UpdateDespawnEntity);
    entity_manager->RegisterComponent(SHAPE_TRIGGER_COMPONENT, CreateShapeTrigger, ReleaseShapeTrigger, UpdateShapeTrigger);
    entity_manager->RegisterComponent(DESTROYED_TRIGGER_COMPONENT, CreateDestroyedTrigger, ReleaseDestroyedTrigger, UpdateDestroyedTrigger);
    entity_manager->RegisterComponent(AREA_TRIGGER_COMPONENT, CreateAreaTrigger, ReleaseAreaTrigger, UpdateAreaTrigger);
    entity_manager->RegisterComponent(TIME_TRIGGER_COMPONENT, CreateTimeTrigger, ReleaseTimeTrigger, UpdateTimeTrigger);
    entity_manager->RegisterComponent(COUNTER_TRIGGER_COMPONENT, CreateCounterTrigger, ReleaseCounterTrigger, UpdateCounterTrigger);
    entity_manager->RegisterComponent(RELAY_TRIGGER_COMPONENT, CreateRelayTrigger, ReleaseRelayTrigger, UpdateRelayTrigger);
    entity_manager->RegisterComponent(ANIM_NOTIFY_TRIGGER_COMPONENT, CreateAnimNotifyTrigger, ReleaseAnimNotifyTrigger, UpdateAnimNotifyTrigger);
    entity_manager->RegisterComponent(PICKUP_COMPONENT, CreatePickup, ReleasePickup, UpdatePickup);
    entity_manager->RegisterComponent(WEAPON_PICKUP_COMPONENT, CreatePickup, ReleasePickup, UpdateWeaponPickup);
    entity_manager->RegisterComponent(LOOTBOX_COMPONENT, CreateLootBox, ReleaseLootBox, UpdateLootBox);
    entity_manager->RegisterComponent(ANIMATION_COMPONENT, CreateAnimation, ReleaseAnimation, UpdateSpriteAnimation);
    entity_manager->RegisterComponent(TRANSLATION_COMPONENT, CreateAnimation, ReleaseAnimation, UpdateTranslationAnimation);
    entity_manager->RegisterComponent(ROTATION_COMPONENT, CreateAnimation, ReleaseAnimation, UpdateRotationAnimation);
    entity_manager->RegisterComponent(SCALE_COMPONENT, CreateAnimation, ReleaseAnimation, UpdateScaleAnimation);
    entity_manager->RegisterComponent(CAMERA_ZOOM_COMPONENT, CreateCameraAnimation, ReleaseCameraAnimation, UpdateCameraZoom);
    entity_manager->RegisterComponent(CAMERA_POINT_COMPONENT, CreateCameraAnimation, ReleaseCameraAnimation, UpdateCameraPoint);
    entity_manager->RegisterComponent(CAMERA_TRACK_ENTITY_COMPONENT, CreateCameraAnimation, ReleaseCameraAnimation, UpdateCameraTrackEntity);
    entity_manager->RegisterComponent(CAMERA_RESTORE_COMPONENT, CreateCameraRestore, ReleaseCameraRestore, UpdateCameraRestore);
    entity_manager->RegisterComponent(INTERACTION_COMPONENT, CreateInteraction, ReleaseInteraction, UpdateInteraction);
    entity_manager->RegisterComponent(INTERACTION_SWITCH_COMPONENT, CreateInteraction, ReleaseInteraction, UpdateInteractionSwitch);
    entity_manager->RegisterComponent(DIALOG_COMPONENT, CreateDialog, ReleaseDialog, UpdateDialog);
    entity_manager->RegisterComponent(DIALOG_OPTIONS_COMPONENT, CreateDialogOption, ReleaseDialogOption, UpdateDialogOption);
    entity_manager->RegisterComponent(WEAPON_LOADOUT_COMPONENT, CreateNothing, DestroyNothing, UpdateWeaponLoadout);
    entity_manager->RegisterComponent(SOUND_COMPONENT, CreateSound, ReleaseSound, UpdateSound);
    entity_manager->RegisterComponent(TELEPORT_PLAYER_COMPONENT, CreateTeleportPlayer, ReleaseTeleportPlayer, UpdateTeleportPlayer);
    entity_manager->RegisterComponent(ENTITY_TRACKING_COMPONENT, CreateEntityTracker, ReleaseEntityTracker, UpdateEntityTracker);
    entity_manager->RegisterComponent(TARGET_COMPONENT, CreateEntityTarget, ReleaseEntityTarget, UpdateEntityTarget);
    entity_manager->RegisterComponent(MISSION_TRACKER_COMPONENT, CreateMissionTracker, ReleaseMissionTracker, UpdateMissionTracker);
    entity_manager->RegisterComponent(MISSION_TRIGGERS_COMPONENT, CreateMissionTriggers, ReleaseMissionTriggers, UpdateMissionTriggers);
    entity_manager->RegisterComponent(MISSION_WORLD_STATE_COMPONENT, CreateMissionWorldState, ReleaseMissionWorldState, UpdateMissionWorldState);
    entity_manager->RegisterComponent(
        MISSION_WORLD_STATE_RESET_COMPONENT, CreateMissionWorldStateReset, ReleaseMissionWorldStateReset, UpdateMissionWorldStateReset);
    entity_manager->RegisterComponent(MISSION_ACTIVATION_COMPONENT, CreateMissionActivator, ReleaseMissionActivator, UpdateMissionActivator);
    entity_manager->RegisterComponent(MISSION_REWARD_COMPONENT, CreateMissionReward, ReleaseMissionReward, UpdateMissionReward);
    entity_manager->RegisterComponent(MISSION_LOCATION_COMPONENT, CreateMissionLocation, ReleaseMissionLocation);
    entity_manager->RegisterComponent(PHYSICS_IMPULSE_COMPONENT, CreatePhysicsImpulse, ReleasePhysicsImpulse, UpdatePhysicsImpulse);
    entity_manager->RegisterComponent(PATH_FOLLOWER_COMPONENT, CreatePathFollower, ReleasePathFollower, UpdatePathFollower);
    entity_manager->RegisterComponent(TRAIN_CAR_COMPONENT, CreateTrainCar, ReleaseTrainCar, UpdateTrainCar);
    entity_manager->RegisterComponent(RAILWAY_SWITCH_COMPONENT, CreateRailwaySwitch, ReleaseRailwaySwitch, UpdateRailwaySwitch);
    entity_manager->RegisterComponent(RAILWAY_STATION_COMPONENT, CreateRailwayStation, ReleaseRailwayStation, UpdateRailwayStation);
    entity_manager->RegisterComponent(CARGO_COMPONENT, CreateCargo, ReleaseCargo, UpdateCargo);
    entity_manager->RegisterComponent(WORLD_STATE_SET_BOOL_COMPONENT, CreateWorldStateSetBool, ReleaseWorldStateSetBool, UpdateWorldStateSetBool);
    entity_manager->RegisterComponent(WORLD_STATE_SET_INT_COMPONENT, CreateWorldStateSetInt, ReleaseWorldStateSetInt, UpdateWorldStateSetInt);
    entity_manager->RegisterComponent(
        WORLD_STATE_BOOL_CONDITION_COMPONENT, CreateWorldStateBoolCondition, ReleaseWorldStateBoolCondition, UpdateWorldStateBoolCondition);
    entity_manager->RegisterComponent(
        WORLD_STATE_INT_CONDITION_COMPONENT, CreateWorldStateIntCondition, ReleaseWorldStateIntCondition, UpdateWorldStateIntCondition);
    entity_manager->RegisterComponent(LEVEL_EXIT_COMPONENT, CreateLevelExit, ReleaseLevelExit, UpdateLevelExit);
    entity_manager->RegisterComponent(WANDER_COMPONENT, CreateWander, ReleaseWander, UpdateWander);
    entity_manager->RegisterComponent(BOID_SWARM_COMPONENT, CreateBoidSwarm, ReleaseBoidSwarm, UpdateBoidSwarm);
    entity_manager->RegisterComponent(LOADING_ZONE_COMPONENT, CreateLoadingZone, ReleaseLoadingZone, UpdateLoadingZone);
    entity_manager->RegisterComponent(DROP_OFF_ZONE_COMPONENT, CreateDropOffZone, ReleaseDropOffZone, UpdateDropOffZone);
}
