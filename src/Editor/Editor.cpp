
#include "Editor.h"
#include "EditorServer.h"
#include "EditorConfig.h"
#include "Camera/ICamera.h"

#include "Rendering/RenderSystem.h"
#include "Rendering/IRenderer.h"
#include "Rendering/Lights/LightSystem.h"
#include "Rendering/Lights/LightSystemDrawer.h"
#include "Rendering/Sprite/ISprite.h"
#include "Rendering/Sprite/ISpriteFactory.h"
#include "Rendering/Sprite/SpriteBatchDrawer.h"
#include "Rendering/Sprite/SpriteSystem.h"
#include "Rendering/Text/TextSystem.h"
#include "Rendering/Text/TextBatchDrawer.h"

#include "RoadSystem/RoadSystem.h"
#include "RoadSystem/RoadBatchDrawer.h"
#include "RiverSystem/RiverSystem.h"
#include "RiverSystem/RiverBatchDrawer.h"
#include "Particle/ParticleSystem.h"
#include "Particle/ParticleSystemDrawer.h"

#include "Events/EventFuncFwd.h"
#include "Events/SurfaceChangedEvent.h"
#include "Events/QuitEvent.h"
#include "EventHandler/EventHandler.h"

#include "SystemContext.h"
#include "TransformSystem/TransformSystem.h"
#include "Paths/PathSystem.h"
#include "Paths/PathTypes.h"
#include "World/GroundPaint.h"
#include "World/WorldBoundsDrawer.h"
#include "World/WorldBoundsSystem.h"
#include "UI/UISystem.h"
#include "UI/UISystemDrawer.h"

#include "UserInputController.h"
#include "UI/ImGuiInterfaceDrawer.h"
#include "UI/UIDecorators.h"
#include "ImGuiImpl/ImGuiInputHandler.h"
#include "Resources.h"
#include "RenderLayers.h"
#include "Entity/Component.h"

#include "ObjectProxies/ComponentProxy.h"
#include "EntitySystem/IEntityManager.h"
#include "EntitySystem/EntitySystem.h"

#include "Visualizers/GridVisualizer.h"
#include "Visualizers/GameCameraVisualizer.h"
#include "Visualizers/GrabberVisualizer.h"
#include "Visualizers/ObjectNameVisualizer.h"
#include "Visualizers/SelectionVisualizer.h"

#include "Visualizers/ComponentDrawFuncs.h"
#include "Visualizers/ComponentDetailVisualizer.h"

#include "Serializer/WorldSerializer.h"

#include "Util/Algorithm.h"
#include "Util/FpsCounter.h"
#include "Math/MathFunctions.h"

#include "System/File.h"
#include "System/Debug.h"

#include <algorithm>
#include <limits>

namespace
{
    void SetupIcons(editor::UIContext& context)
    {
        context.ui_icons[editor::placeholder_texture] = {
            mono::CreateImGuiImage(mono::RenderSystem::GetTextureFactory()->CreateTexture(editor::placeholder_texture)),
            math::Vector(0.0f, 1.0f),
            math::Vector(1.0f, 0.0f),
            math::Vector(1.0f, 1.0f),
            "ui"
        };

        context.ui_icons[editor::export_texture] = {
            mono::CreateImGuiImage(mono::RenderSystem::GetTextureFactory()->CreateTexture(editor::export_texture)),
            math::Vector(0.0f, 1.0f),
            math::Vector(1.0f, 0.0f),
            math::Vector(1.0f, 1.0f),
            "ui"
        };

        context.ui_icons[editor::import_texture] = {
            mono::CreateImGuiImage(mono::RenderSystem::GetTextureFactory()->CreateTexture(editor::import_texture)),
            math::Vector(0.0f, 1.0f),
            math::Vector(1.0f, 0.0f),
            math::Vector(1.0f, 1.0f),
            "ui"
        };

        context.ui_icons[editor::information_texture] = {
            mono::CreateImGuiImage(mono::RenderSystem::GetTextureFactory()->CreateTexture(editor::information_texture)),
            math::Vector(0.0f, 1.0f),
            math::Vector(1.0f, 0.0f),
            math::Vector(1.0f, 1.0f),
            "ui"
        };

        context.ui_icons[editor::save_texture] = {
            mono::CreateImGuiImage(mono::RenderSystem::GetTextureFactory()->CreateTexture(editor::save_texture)),
            math::Vector(0.0f, 1.0f),
            math::Vector(1.0f, 0.0f),
            math::Vector(1.0f, 1.0f),
            "ui"
        };

        context.ui_icons[editor::wrench_texture] = {
            mono::CreateImGuiImage(mono::RenderSystem::GetTextureFactory()->CreateTexture(editor::wrench_texture)),
            math::Vector(0.0f, 1.0f),
            math::Vector(1.0f, 0.0f),
            math::Vector(1.0f, 1.0f),
            "ui"
        };

        context.ui_icons[editor::event_in_texture] = {
            mono::CreateImGuiImage(mono::RenderSystem::GetTextureFactory()->CreateTexture(editor::event_in_texture)),
            math::Vector(0.0f, 1.0f),
            math::Vector(1.0f, 0.0f),
            math::Vector(1.0f, 1.0f),
            "ui"
        };

        context.ui_icons[editor::event_out_texture] = {
            mono::CreateImGuiImage(mono::RenderSystem::GetTextureFactory()->CreateTexture(editor::event_out_texture)),
            math::Vector(0.0f, 1.0f),
            math::Vector(1.0f, 0.0f),
            math::Vector(1.0f, 1.0f),
            "ui"
        };
    }

    void SetupSpriteIcons(const std::vector<std::string>& sprite_files, editor::UIContext& context)
    {
        for(const std::string& sprite_file : sprite_files)
        {
            const std::string full_sprite_path = "res/sprites/" + sprite_file;
            const mono::SpriteData* sprite_data =
                mono::RenderSystem::GetSpriteFactory()->GetSpriteDataForFile(full_sprite_path.c_str());

            std::string category = sprite_data->source_folder;

            const size_t pos = category.find("res/images/");
            if(pos != std::string::npos)
            {
                const size_t offset = std::size("res/images/");
                const size_t slash_pos = category.find_first_of('/', offset);
                category = category.substr(offset - 1, slash_pos - offset + 1);
            }

            context.ui_icons[sprite_file] = {
                mono::CreateImGuiImage(mono::RenderSystem::GetTextureFactory()->CreateTexture(sprite_data->texture_file.c_str())),
                sprite_data->frames.front().uv_upper_left,
                sprite_data->frames.front().uv_lower_right,
                sprite_data->frames.front().size,
                category
            };
        }
    }

    void SetupComponents(editor::UIContext& context)
    {
        for(const Component* component : component::GetAllDefaultComponents())
            context.component_items.push_back({component->hash, component->allow_multiple, component::ComponentNameFromHash(component->hash), component->category});

        context.component_decorators[AREA_EMITTER_COMPONENT] = { nullptr, editor::AreaEmitterFooter };
        context.component_decorators[TEXTURED_POLYGON_COMPONENT] = { nullptr, editor::TexturedPolygonFooter };
    }

    class SyncPoint : public mono::IUpdatable
    {
    public:
        SyncPoint(mono::IEntityManager& entity_manager, editor::UIContext& ui_context)
            : m_entity_manager(entity_manager)
            , m_ui_context(ui_context)
        { }

        void Update(const mono::UpdateContext& update_context) override
        {
            //m_entity_manager.Sync();
            m_fps++;

            m_ui_context.fps = m_fps.Fps();
        }

        mono::IEntityManager& m_entity_manager;
        editor::UIContext& m_ui_context;
        mono::FpsCounter m_fps;
    };
}

using namespace editor;

Editor::Editor(
    System::IWindow* window,
    mono::IEntityManager& entity_manager,
    mono::EventHandler& event_handler,
    mono::SystemContext& system_context,
    Config& editor_config,
    uint32_t max_entities)
    : m_window(window)
    , m_entity_manager(entity_manager)
    , m_event_handler(event_handler)
    , m_system_context(system_context)
    , m_editor_config(editor_config)
    , m_preselected_id(NO_SELECTION)
    , m_pick_target(nullptr)
    , m_pick_list_attribute_id(0)
    , m_pick_list_index(0)
    , m_ground_paint_data(std::make_shared<game::GroundPaintData>())
{
    m_mode_stack.push(EditorMode::DEFAULT);

    using namespace std::placeholders;

    m_context.system_context = &system_context;
    m_context.max_entities = max_entities;
    m_context.all_proxy_objects = &m_proxies;

    m_context.context_menu_callback = std::bind(&Editor::OnContextMenu, this, _1, _2);
    m_context.modal_selection_callback = std::bind(&Editor::SelectItemCallback, this, _1);
    m_context.pick_callback = [this](uint32_t component_hash, uint32_t* target_data){
        SetPickingTarget(component_hash, target_data);
        EnterMode(EditorMode::REFERENCE_PICKING);
    };

    m_context.select_reference_callback = [this](uint32_t entity_reference) {
        const uint32_t entity_id = m_entity_manager.GetEntityIdFromUuid(entity_reference);
        SetSelection({ entity_id });
    };

    m_context.quit_callback = [this]() {
        m_event_handler.DispatchEvent(event::QuitEvent());
    };

    m_context.delete_callback = std::bind(&Editor::OnDeleteObject, this);
    m_context.switch_world = std::bind(&Editor::SwitchWorld, this, _1);
    m_context.create_new_world = std::bind(&Editor::CreateNewWorld, this, _1);
    m_context.select_object_callback = [this](uint32_t entity_id) {
        const System::ModifierState& state = System::GetModifierState();
        (state.ctrl) ? AddToSelection({ entity_id }) : SetSelection({ entity_id });
    };
    m_context.select_objects_callback = [this](const std::vector<uint32_t>& entity_ids) {
        const System::ModifierState& state = System::GetModifierState();
        (state.ctrl) ? AddToSelection(entity_ids) : SetSelection(entity_ids);
    };
    m_context.preselect_object_callback = std::bind(&Editor::PreselectProxyObject, this, _1);
    m_context.teleport_to_object_callback = [this](uint32_t entity_id) {
        IObjectProxy* proxy = FindProxyObject(entity_id);
        TeleportToProxyObject(proxy);
    };

    m_context.add_component = std::bind(&Editor::AddComponentToSelection, this, _1);
    m_context.delete_component = std::bind(&Editor::DeleteComponent, this, _1);

    m_context.editor_menu_callback = std::bind(&Editor::EditorMenuCallback, this, _1);
    m_context.tools_menu_callback = std::bind(&Editor::ToolsMenuCallback, this, _1);
    m_context.reset_zoom_callback = std::bind(&Editor::ResetCameraZoom, this);
    m_context.reset_position_callback = std::bind(&Editor::ResetCameraPosition, this);

    m_context.draw_object_names_callback = std::bind(&Editor::EnableDrawObjectNames, this, _1);
    m_context.draw_snappers_callback = std::bind(&Editor::EnableDrawSnappers, this, _1);
    m_context.draw_lights_callback = std::bind(&Editor::EnableLights, this, _1);
    m_context.background_color_callback = std::bind(&Editor::SetBackgroundColor, this, _1);
    m_context.ambient_shade_callback = std::bind(&Editor::SetAmbientShade, this, _1);

    m_context.entity_name_callback = [&entity_manager](uint32_t entity_uuid_hash){
        const uint32_t entity_id = entity_manager.GetEntityIdFromUuid(entity_uuid_hash);
        return entity_manager.GetEntityName(entity_id);
    };

    editor::LoadAllSprites("res/sprites/all_sprite_files.json");
    editor::LoadAllMusicTracks("res/configs/sound_config.json");
    editor::LoadAllSounds("res/sound/all_sounds.json");
    editor::LoadAllWeapons("res/configs/weapon_config.json");
    editor::LoadAllLevels("res/configs/level_config.json");
    editor::LoadAllEntities("res/entities/all_entities.json");
    editor::LoadAllTextures("res/textures/all_textures.json");
    editor::LoadAllWorlds("res/worlds/all_worlds.json");

    SetupIcons(m_context);
    SetupSpriteIcons(editor::GetAllSprites(), m_context);
    SetupComponents(m_context);

    m_context.all_worlds = editor::GetAllWorlds();
}

Editor::~Editor()
{ }

void Editor::OnLoad(mono::ICamera* camera, mono::IRenderer* renderer)
{
    m_renderer = renderer;

    SetLastLightingLayer(game::LayerId::POST_GAMEOBJECTS);

    EnableDrawObjectNames(m_editor_config.draw_object_names);
    EnableDrawSnappers(m_editor_config.draw_snappers);
    EnableDrawOutline(m_editor_config.draw_outline);
    EnableDrawLevelMetadata(m_editor_config.draw_metadata);
    EnableSnapToGrid(m_editor_config.snap_to_grid);
    SwitchWorld(m_editor_config.selected_world);
    
    camera->SetPosition(m_editor_config.camera_position);
    camera->SetViewportSize(m_editor_config.camera_viewport);
    m_camera = camera;

    m_context.grid_size = m_editor_config.grid_size;

    m_input_handler = std::make_unique<mono::ImGuiInputHandler>(m_event_handler);
    m_user_input_controller =
        std::make_unique<editor::UserInputController>(camera, this, &m_context, m_event_handler);

    mono::TransformSystem* transform_system = m_system_context.GetSystem<mono::TransformSystem>();
    mono::RenderSystem* render_system = m_system_context.GetSystem<mono::RenderSystem>();
    mono::TextSystem* text_system = m_system_context.GetSystem<mono::TextSystem>();
    mono::SpriteSystem* sprite_system = m_system_context.GetSystem<mono::SpriteSystem>();
    mono::LightSystem* light_system = m_system_context.GetSystem<mono::LightSystem>();
    mono::PathSystem* path_system = m_system_context.GetSystem<mono::PathSystem>();
    mono::RoadSystem* road_system = m_system_context.GetSystem<mono::RoadSystem>();
    mono::RiverSystem* river_system = m_system_context.GetSystem<mono::RiverSystem>();
    mono::ParticleSystem* particle_system = m_system_context.GetSystem<mono::ParticleSystem>();
    game::WorldBoundsSystem* world_bounds_system = m_system_context.GetSystem<game::WorldBoundsSystem>();
    game::UISystem* ui_system = m_system_context.GetSystem<game::UISystem>();

    editor::SetPathSystemForDebugDraw(path_system);

    ComponentDrawMap draw_funcs;
    draw_funcs[CIRCLE_SHAPE_COMPONENT] = editor::DrawCircleShapeDetails;
    draw_funcs[BOX_SHAPE_COMPONENT] = editor::DrawBoxShapeDetails;
    draw_funcs[SEGMENT_SHAPE_COMPONENT] = editor::DrawSegmentShapeDetails;
    draw_funcs[POLYGON_SHAPE_COMPONENT] = editor::DrawPolygonShapeDetails;
    draw_funcs[SPAWN_POINT_COMPONENT] = editor::DrawSpawnPointDetails;
    draw_funcs[ENTITY_SPAWN_POINT_COMPONENT] = editor::DrawEntitySpawnPointDetails;

    draw_funcs[SHAPE_TRIGGER_COMPONENT] = editor::DrawShapeTriggerComponentDetails;
    draw_funcs[AREA_TRIGGER_COMPONENT] = editor::DrawAreaTriggerComponentDetails;
    draw_funcs[DESTROYED_TRIGGER_COMPONENT] = editor::DrawDestroyedTriggerComponentDetails;
    draw_funcs[TIME_TRIGGER_COMPONENT] = editor::DrawTimeTriggerComponentDetails;
    draw_funcs[COUNTER_TRIGGER_COMPONENT] = editor::DrawCounterTriggerComponentDetails;
    draw_funcs[RELAY_TRIGGER_COMPONENT] = editor::DrawRelayTriggerComponentDetails;

    draw_funcs[TRANSLATION_COMPONENT] = editor::DrawSetTranslationDetails;
    draw_funcs[ROTATION_COMPONENT] = editor::DrawSetRotationDetails;
    draw_funcs[LAYER_COMPONENT] = editor::DrawLayerDetails;
    draw_funcs[AREA_EMITTER_COMPONENT] = editor::DrawAreaEmitterDetails;

    draw_funcs[LOADING_ZONE_COMPONENT] = editor::DrawLoadingZoneDetails;
    draw_funcs[DROP_OFF_ZONE_COMPONENT] = editor::DrawDropOffZoneDetails;
    draw_funcs[WANDER_COMPONENT] = editor::DrawWanderDetails;
    draw_funcs[BOID_SWARM_COMPONENT] = editor::DrawBoidSwarmDetails;
    draw_funcs[CARGO_COMPONENT] = editor::DrawCargoDetails;
    draw_funcs[PATH_COMPONENT] = editor::DrawPath;
    draw_funcs[PATH_NOTIFIER_COMPONENT] = editor::DrawPathNotifierDetails;
    draw_funcs[CAMERA_POINT_COMPONENT] = editor::DrawCameraPoint;
    draw_funcs[TELEPORT_PLAYER_COMPONENT] = editor::DrawTeleportPlayerPoint;
    draw_funcs[SHOCKWAVE_COMPONENT] = editor::DrawShockwaveComponentDetails;
    draw_funcs[PHYSICS_IMPULSE_COMPONENT] = editor::DrawPhysicsImpulseComponentDetails;
    draw_funcs[RAILWAY_SWITCH_COMPONENT] = editor::DrawRailwaySwitch;
    draw_funcs[RAILWAY_STATION_COMPONENT] = editor::DrawRailwayStation;

    m_selection_visualizer = new SelectionVisualizer(m_selected_ids, m_preselected_id, transform_system);
    m_component_detail_visualizer = std::make_unique<ComponentDetailVisualizer>(draw_funcs, transform_system);

    AddUpdatable(new SyncPoint(m_entity_manager, m_context));

    AddDrawable(new game::GroundPaintDrawer(m_context.level_metadata.ground_paint, m_ground_paint_data), game::LayerId::BACKGROUND);
    AddDrawable(new GridVisualizer(m_context.draw_grid), game::LayerId::BACKGROUND);
    AddDrawable(new GrabberVisualizer(m_grabbers), game::LayerId::UI_DEBUG);
    AddDrawable(m_selection_visualizer, game::LayerId::UI);
    AddDrawable(new ObjectNameVisualizer(m_context.draw_object_names, m_proxies), game::LayerId::UI);
    AddDrawable(m_component_detail_visualizer.get(), game::LayerId::GAMEOBJECTS_UI);
    AddDrawable(new GameCameraVisualizer(m_context.draw_level_metadata, m_context.level_metadata), game::LayerId::UI);
    AddDrawable(new mono::SpriteBatchDrawer(transform_system, sprite_system, render_system), game::LayerId::GAMEOBJECTS);
    AddDrawable(new mono::ParticleSystemDrawer(particle_system, transform_system, mono::ParticleDrawLayer::PRE_GAMEOBJECTS), game::LayerId::PRE_GAMEOBJECTS);
    AddDrawable(new mono::ParticleSystemDrawer(particle_system, transform_system, mono::ParticleDrawLayer::POST_GAMEOBJECTS), game::LayerId::POST_GAMEOBJECTS);
    AddDrawable(new editor::ImGuiInterfaceDrawer(m_context), game::LayerId::UI);
    AddDrawable(new mono::LightSystemDrawer(light_system, transform_system), game::LayerId::GAMEOBJECTS);
    AddDrawable(new game::WorldBoundsDrawer(transform_system, world_bounds_system, game::PolygonDrawLayer::PRE_GAMEOBJECTS), game::LayerId::BACKGROUND);
    AddDrawable(new game::WorldBoundsDrawer(transform_system, world_bounds_system, game::PolygonDrawLayer::POST_GAMEOBJECTS), game::LayerId::POST_GAMEOBJECTS);
    AddDrawable(new mono::RoadBatchDrawer(road_system, path_system, transform_system), game::LayerId::BACKGROUND);
    AddDrawable(new mono::RiverBatchDrawer(river_system, path_system, transform_system), game::LayerId::BACKGROUND);
    AddDrawable(new mono::TextBatchDrawer(text_system, transform_system), game::LayerId::POST_GAMEOBJECTS);
    AddDrawable(new game::UISystemDrawer(ui_system, transform_system), game::LayerId::UI);

    if(m_editor_config.server_port > 0)
        m_server = std::make_unique<EditorServer>(static_cast<uint16_t>(m_editor_config.server_port));
}

int Editor::OnUnload()
{
    m_server = nullptr;
    RemoveDrawable(m_component_detail_visualizer.get());

    m_editor_config.camera_position = m_camera->GetPosition();
    m_editor_config.camera_viewport = m_camera->GetViewportSize();
    m_editor_config.draw_object_names = DrawObjectNames();
    m_editor_config.draw_snappers = DrawSnappers();
    m_editor_config.draw_outline = DrawOutline();
    m_editor_config.draw_metadata = DrawLevelMetadata();
    m_editor_config.snap_to_grid = SnapToGrid();
    m_editor_config.grid_size = m_context.grid_size;
    m_editor_config.selected_world = m_world_filename;

    Save();
    return 0;
}

void Editor::PostUpdate()
{
    if(m_world_filename != m_new_world_filename)
        LoadWorld(m_new_world_filename);

    if(m_server)
        m_server->ProcessRequests(*this);
}

const std::vector<IObjectProxyPtr>& Editor::GetProxies() const
{
    return m_proxies;
}

IObjectProxy* Editor::CreateEntityProxy(const std::string& name, const std::string& folder, const math::Vector& position)
{
    mono::TransformSystem* transform_system = m_system_context.GetSystem<mono::TransformSystem>();
    const mono::Entity new_entity = m_entity_manager.CreateEntity(name.c_str(), {});

    std::unique_ptr<ComponentProxy> proxy = std::make_unique<ComponentProxy>(new_entity.id, &m_entity_manager, transform_system, this);

    AddComponentWithProperties(NAME_FOLDER_COMPONENT, {}, proxy.get());
    AddComponentWithProperties(TRANSFORM_COMPONENT, { { POSITION_ATTRIBUTE, position } }, proxy.get());
    proxy->SetName(name);
    proxy->SetFolder(folder);

    IObjectProxy* proxy_object = proxy.get();
    m_proxies.push_back(std::move(proxy));

    return proxy_object;
}

void Editor::RemoveComponentFromProxy(IObjectProxy* proxy_object, size_t component_index)
{
    std::vector<Component>& components = proxy_object->GetComponents();
    if(component_index >= components.size())
        return;

    m_entity_manager.RemoveComponent(proxy_object->Id(), components[component_index].hash);
    components.erase(components.begin() + component_index);
}

void Editor::RegisterTriggers(const std::vector<mono::Attribute>& attributes)
{
    std::vector<std::string>& triggers = m_context.level_metadata.triggers;
    const size_t n_triggers = triggers.size();

    for(const mono::Attribute& attribute : attributes)
    {
        const mono::Event* event = std::get_if<mono::Event>(&attribute.value);
        if(event && !event->text.empty())
            triggers.push_back(event->text);
    }

    if(triggers.size() == n_triggers)
        return;

    mono::make_unique(triggers);
}

const std::string& Editor::GetWorldFilename() const
{
    return m_world_filename;
}

game::GroundPaintData* Editor::GetGroundPaintData()
{
    return m_ground_paint_data.get();
}

void Editor::SwitchWorld(const std::string& new_world_filename)
{
    m_new_world_filename = new_world_filename;
}

void Editor::CreateNewWorld(const std::string& new_world)
{
    const std::string world_filename = "res/worlds/" + new_world + ".components";
    const bool file_exists_already = file::Exists(world_filename.c_str());
    if(file_exists_already)
    {
        System::Log("'%s' already exists.", world_filename.c_str());
        return;
    }

    System::Log("%s", world_filename.c_str());

    game::LevelMetadata level_metadata;
    level_metadata.level_name = new_world;
    level_metadata.camera_size = m_context.level_metadata.camera_size;

    SaveWorld(world_filename.c_str(), { }, level_metadata);
    AddNewWorld(world_filename.c_str());

    m_context.all_worlds = editor::GetAllWorlds();
}

void Editor::LoadWorld(const std::string& world_filename)
{
    const bool world_exists = file::Exists(world_filename.c_str());
    if(!world_exists)
    {
        System::Log("'%s' does not exist. Abort loading...", world_filename.c_str());
        return;
    }

    ClearSelection();
    PreselectProxyObject(nullptr);

    if(!m_proxies.empty())
    {
        Save();
        m_proxies.clear();
    }

    m_system_context.SyncSystems();

    mono::TransformSystem* transform_system = m_system_context.GetSystem<mono::TransformSystem>();
    editor::World world = ::LoadWorld(world_filename.c_str(), &m_entity_manager, transform_system, this);
    m_proxies = std::move(world.loaded_proxies);

    m_context.level_metadata = world.leveldata.metadata;
    m_ground_paint_data->Load(game::GroundPaintFilename(world_filename), m_context.level_metadata.ground_paint);

    // Triggers used by the entities but missing from the saved list would show as empty in the property panel.
    for(const IObjectProxyPtr& proxy : m_proxies)
    {
        for(const Component& component : proxy->GetComponents())
            RegisterTriggers(component.properties);
    }

    m_world_filename = world_filename;
    m_context.selected_world = world_filename;

    SetBackgroundColor(world.leveldata.metadata.background_color);
    SetAmbientShade(world.leveldata.metadata.ambient_shade);
}

void Editor::Quit()
{
    m_context.wants_quit = true;
}

void Editor::Save()
{
    if(m_world_filename.empty())
    {
        System::Log("editor|Unable to save world, empty filename.");
        return;
    }

    std::vector<IObjectProxy*> proxies;
    for(const IObjectProxyPtr& proxy_ptr : m_proxies)
    {
        std::vector<Component>& components = proxy_ptr->GetComponents();
        Component* sprite_component = component::FindComponentFromHash(SPRITE_COMPONENT, components);
        if(sprite_component)
        {
            int sprite_layer;
            const bool found_layer =
                FindAttribute(LAYER_ATTRIBUTE, sprite_component->properties, sprite_layer, FallbackMode::REQUIRE_ATTRIBUTE);
            if(found_layer && sprite_layer != 0)
            {
                Component* layer_component = component::FindComponentFromHash(LAYER_COMPONENT, components);
                if(!layer_component)
                    layer_component = component::AddComponent(LAYER_COMPONENT, components).front();
                SetAttribute(LAYER_ATTRIBUTE, layer_component->properties, sprite_layer);
            }

            float sort_offset;
            const bool found_sort_offset = 
                FindAttribute(SORT_OFFSET_ATTRIBUTE, sprite_component->properties, sort_offset, FallbackMode::REQUIRE_ATTRIBUTE);
            if(found_sort_offset && sort_offset != 0.0f)
            {
                Component* layer_component = component::FindComponentFromHash(LAYER_COMPONENT, components);
                if(!layer_component)
                    layer_component = component::AddComponent(LAYER_COMPONENT, components).front();
                SetAttribute(SORT_OFFSET_ATTRIBUTE, layer_component->properties, sort_offset);
            }
        }

        proxies.push_back(proxy_ptr.get());
    }

    std::sort(m_context.level_metadata.triggers.begin(), m_context.level_metadata.triggers.end());
    SaveWorld(m_world_filename.c_str(), proxies, m_context.level_metadata);
    if(game::IsGroundPaintEnabled(m_context.level_metadata.ground_paint))
        m_ground_paint_data->Save(game::GroundPaintFilename(m_world_filename));
    m_context.notifications.emplace_back(save_texture, "Saved...", 2.0f);
}

void Editor::ExportAsIndividualEntities()
{
    for(uint32_t id : m_selected_ids)
    {
        IObjectProxy* proxy = FindProxyObject(id);
        if(!proxy)
            continue;

        proxy->SetPosition(math::ZeroVec);

        std::string filename = "res/entities/" + std::string(proxy->Name()) + ".entity";
        std::replace(filename.begin(), filename.end(), ' ', '_');

        const auto to_lower = [](unsigned char c) {
            return std::tolower(c);
        };
        std::transform(filename.begin(), filename.end(), filename.begin(), to_lower);

        game::LevelMetadata metadata;

        for(const Component& component : proxy->GetComponents())
        {
            for(const mono::Attribute& attribute : component.properties)
            {
                const mono::Event* event = std::get_if<mono::Event>(&attribute.value);
                if(event && !event->text.empty())
                    metadata.triggers.push_back(event->text);
            }
        }

        mono::make_unique(metadata.triggers);
        editor::WriteComponentEntities(filename, metadata, { proxy });

        editor::AddNewEntity(filename.c_str());
        m_context.notifications.emplace_back(export_texture, "Exported entity...", 2.0f);
    }
}

void Editor::ExportAsEntityCollection()
{
    if(m_selected_ids.empty())
        return;

    std::vector<math::Vector> proxy_positions;
    std::vector<IObjectProxy*> proxies;
    for(uint32_t id : m_selected_ids)
    {
        IObjectProxy* proxy = FindProxyObject(id);
        if(!proxy)
            continue;

        proxies.push_back(proxy);
        proxy_positions.push_back(proxy->GetPosition());
    }

    const math::Vector center_point = math::CentroidOfPolygon(proxy_positions);
    for(IObjectProxy* proxy : proxies)
    {
        const math::Vector new_position = proxy->GetPosition() - center_point;
        proxy->SetPosition(new_position);
    }

    game::LevelMetadata metadata;
    std::string entity_collection_name;

    for(const IObjectProxy* proxy : proxies)
    {
        for(const Component& component : proxy->GetComponents())
        {
            for(const mono::Attribute& attribute : component.properties)
            {
                const mono::Event* event = std::get_if<mono::Event>(&attribute.value);
                if(event && !event->text.empty())
                    metadata.triggers.push_back(event->text);
            }

            if(component.hash == ENTITY_NAME_COMPONENT && entity_collection_name.empty())
            {
                FindAttribute(NAME_ATTRIBUTE, component.properties, entity_collection_name, FallbackMode::SET_DEFAULT);
            }
        }
    }

    if(entity_collection_name.empty())
    {
        m_context.notifications.emplace_back(information_texture, "Failed to Exported entity collection, unable to find a name", 2.0f);
        return;
    }

    mono::make_unique(metadata.triggers);

    std::string filename = "res/entities/" + entity_collection_name + ".collection.entity";
    std::replace(filename.begin(), filename.end(), ' ', '_');

    const auto to_lower = [](unsigned char c) {
        return std::tolower(c);
    };
    std::transform(filename.begin(), filename.end(), filename.begin(), to_lower);

    editor::WriteComponentEntities(filename, metadata, proxies);
    editor::AddNewEntity(filename.c_str());
    
    m_context.notifications.emplace_back(export_texture, "Exported entity collection...", 2.0f);
}

void Editor::ImportEntity()
{
    m_modal_places_prefab = false;
    m_context.modal_items = GetAllEntities();
    m_context.show_modal_item_selection = true;
}

void Editor::PlacePrefab()
{
    m_modal_places_prefab = true;
    m_context.modal_items = GetAllEntities();
    m_context.show_modal_item_selection = true;
}

void Editor::NewEntityInternal(bool with_sprite)
{
    mono::TransformSystem* transform_system = m_system_context.GetSystem<mono::TransformSystem>();
    mono::Entity new_entity = m_entity_manager.CreateEntity("unnamed", { NAME_FOLDER_COMPONENT, TRANSFORM_COMPONENT });

    auto proxy = std::make_unique<ComponentProxy>(new_entity.id, &m_entity_manager, transform_system, this);

    AddComponentToProxy(NAME_FOLDER_COMPONENT, proxy.get());
    AddComponentToProxy(TRANSFORM_COMPONENT, proxy.get());
    if(with_sprite)
        AddComponentToProxy(SPRITE_COMPONENT, proxy.get());

    proxy->SetPosition(m_camera->GetPosition());
    m_proxies.push_back(std::move(proxy));

    const Selection new_selection = { new_entity.id };
    SetSelection(new_selection);
}

void Editor::SetSelection(const Selection& selected_ids)
{
    m_context.draw_all_objects = false;

    const EditorMode mode = m_mode_stack.top();
    if(mode == EditorMode::REFERENCE_PICKING)
    {
        if(!selected_ids.empty())
        {
            MONO_ASSERT_MESSAGE(!m_selected_ids.empty(), "No selected object to set reference on.");

            const uint32_t selected_entity_id = selected_ids.front();
            const uint32_t entity_uuid = m_entity_manager.GetEntityUuid(selected_entity_id);

            const uint32_t selected_id = m_selected_ids.front();
            IObjectProxy* proxy = FindProxyObject(selected_id);
            Component* changed_component = proxy->GetComponentFromHash(m_pick_component_hash);

            uint32_t changed_attribute_id = ENTITY_REFERENCE_ATTRIBUTE;
            if(m_pick_target)
            {
                *m_pick_target = entity_uuid;
            }
            else if(changed_component)
            {
                mono::Attribute* list_attribute = nullptr;
                FindAttribute(m_pick_list_attribute_id, changed_component->properties, list_attribute);
                std::vector<uint32_t>* list = list_attribute ? std::get_if<std::vector<uint32_t>>(&list_attribute->value) : nullptr;
                if(list && m_pick_list_index < list->size())
                    (*list)[m_pick_list_index] = entity_uuid;
                changed_attribute_id = m_pick_list_attribute_id;
            }

            m_pick_target = nullptr;
            m_mode_stack.pop();

            if(changed_component)
                proxy->ComponentChanged(*changed_component, changed_attribute_id);
        }

        return;
    }

    m_selected_ids = selected_ids;
    UpdateSelection();
}

const Selection& Editor::GetSelection() const
{
    return m_selected_ids;
}

void Editor::AddToSelection(const Selection& selected_ids)
{
    m_selected_ids.insert(m_selected_ids.end(), selected_ids.begin(), selected_ids.end());
    UpdateSelection();
}

void Editor::RemoveFromSelection(const Selection& selected_ids)
{
    const auto remove_check = [&selected_ids](uint32_t id) {
        return (std::find(selected_ids.begin(), selected_ids.end(), id) != selected_ids.end());
    };
    mono::remove_if(m_selected_ids, remove_check);
    UpdateSelection();
}

void Editor::ClearSelection()
{
    m_context.draw_all_objects = false;

    m_selected_ids.clear();
    UpdateSelection();
}

void Editor::UpdateSelection()
{
    std::vector<IObjectProxy*> selected_proxies;
    for(uint32_t id : m_selected_ids)
    {
        IObjectProxy* proxy = FindProxyObject(id);
        if(proxy)
            selected_proxies.push_back(proxy);
    }

    m_context.selected_proxies = selected_proxies;
    m_component_detail_visualizer->SetObjectProxies(selected_proxies);

    UpdateGrabbers();
}

void Editor::MoveSelectionToHere()
{
    for(uint32_t id : GetSelection())
    {
        IObjectProxy* proxy = FindProxyObject(id);
        if(proxy)
            proxy->SetPosition(m_camera->GetPosition());
    }
}

void Editor::SetSelectionPoint(const math::Vector& selection_point)
{
    m_selection_visualizer->SetClickPoint(selection_point);
}

void Editor::SetSelectionBox(const math::Quad& selection_box)
{
    m_selection_visualizer->SetSelectionBox(selection_box);
}

void Editor::PreselectProxyObject(IObjectProxy* proxy_object)
{
    m_preselected_id = (proxy_object != nullptr) ? proxy_object->Id() : NO_SELECTION;
    m_context.preselected_proxy_object = proxy_object;
}

void Editor::TeleportToProxyObject(const IObjectProxy* proxy_object)
{
    const std::vector<const IObjectProxy*> proxies = { proxy_object };
    TeleportToProxyObject(proxies);
}

void Editor::TeleportToProxyObject(const std::vector<const IObjectProxy*>& proxies)
{
    if(proxies.empty())
        return;

    math::Quad bb = math::InverseInfQuad;

    for(const IObjectProxy* proxy : proxies)
    {
        const math::Quad& proxy_bounding_box = proxy->GetBoundingBox();
        math::ExpandBy(bb, proxy_bounding_box);
    }

    const math::Vector position = math::Center(bb);
    m_camera->SetTargetPosition(position);

    const math::Quad viewport = m_camera->GetViewport();
    const float ratio = math::Width(viewport) / math::Height(viewport);

    float width = 0.0f;
    float height = 0.0f;

    // Make the width/height min 1.0f, so that the zoom level is not too close.
    const float bb_width = std::max(math::Width(bb), 1.0f);
    const float bb_height = std::max(math::Height(bb), 1.0f);

    if(bb_width > bb_height)
    {
        width = bb_width;
        height = bb_width / ratio;
    }
    else
    {
        width = bb_height * ratio;
        height = bb_height;
    }

    m_camera->SetTargetViewportSize(math::Vector(width, height) * 3.0f);
}

void Editor::TeleportToSelectedProxyObject()
{
    std::vector<const IObjectProxy*> proxies;

    for(uint32_t id : m_selected_ids)
    {
        IObjectProxy* proxy = FindProxyObject(id);
        if(proxy)
            proxies.push_back(proxy);
    }
    
    TeleportToProxyObject(proxies);
}

IObjectProxy* Editor::FindProxyObject(const math::Vector& position)
{
    std::vector<IObjectProxy*> found_proxies;
    for(const auto& proxy : m_proxies)
    {
        const bool intersects = proxy->Intersects(position);
        if(intersects)
            found_proxies.push_back(proxy.get());
    }

    if(found_proxies.empty())
        return nullptr;

    const mono::EntitySystem* entity_system = m_system_context.GetSystem<mono::EntitySystem>();
    const mono::RenderSystem* render_system = m_system_context.GetSystem<mono::RenderSystem>();

    const auto sort_on_y = [entity_system, render_system](const IObjectProxy* first, const IObjectProxy* second) {

        const mono::Entity* first_entity = entity_system->GetEntity(first->Id());
        const mono::Entity* second_entity = entity_system->GetEntity(second->Id());

        if(first_entity && second_entity)
        {
            const bool first_has_sprite = entity_system->HasComponent(first_entity, SPRITE_COMPONENT);
            const bool second_has_sprite = entity_system->HasComponent(second_entity, SPRITE_COMPONENT);
            if(first_has_sprite && second_has_sprite)
            {
                const int first_sprite_layer = render_system->GetRenderLayerOrDefault(first_entity->id);
                const int second_sprite_layer = render_system->GetRenderLayerOrDefault(second_entity->id);
                if(first_sprite_layer != second_sprite_layer)
                    return first_sprite_layer < second_sprite_layer;
            }
        }

        const math::Vector& first_position = first->GetPosition();
        const math::Vector& second_position = second->GetPosition();

        return first_position.y > second_position.y;
    };

    std::sort(found_proxies.begin(), found_proxies.end(), sort_on_y);
    return found_proxies.back();
}

std::vector<IObjectProxy*> Editor::FindProxiesFromBox(const math::Quad& world_bb) const
{
    std::vector<IObjectProxy*> found_proxies;

    for(const auto& proxy : m_proxies)
    {
        const bool intersects = proxy->Intersects(world_bb);
        if(intersects)
            found_proxies.push_back(proxy.get());
    }

    return found_proxies;
}

IObjectProxy* Editor::FindProxyObject(uint32_t proxy_id) const
{
    if(proxy_id == NO_SELECTION)
        return nullptr;

    const auto find_func = [proxy_id](const IObjectProxyPtr& proxy) {
        return proxy_id == proxy->Id();
    };

    auto it = std::find_if(m_proxies.begin(), m_proxies.end(), find_func);
    if(it != m_proxies.end())
        return it->get();

    return nullptr;
}

void Editor::SelectGrabber(const math::Vector& position)
{
    for(auto& grabber : m_grabbers)
        grabber.hoover = false;

    editor::Grabber* grabber = FindGrabber(position);
    if(grabber)
        grabber->hoover = true;
}

editor::Grabber* Editor::FindGrabber(const math::Vector& position)
{
    const float threshold = GetPickingDistance();

    for(auto& grabber : m_grabbers)
    {
        const float distance = math::DistanceBetween(grabber.position, position);
        if(distance <= threshold)
            return &grabber;
    }

    return nullptr;
}

void Editor::UpdateGrabbers()
{
    m_grabbers.clear();

    for(uint32_t id : m_selected_ids)
    {
        IObjectProxy* proxy_object = FindProxyObject(id);
        if(proxy_object)
        {
            const std::vector<editor::Grabber>& proxy_grabbers = proxy_object->GetGrabbers();
            m_grabbers.insert(m_grabbers.end(), proxy_grabbers.begin(), proxy_grabbers.end());
        }
    }
}

float Editor::GetPickingDistance() const
{
    const System::Size& size = m_window->Size();
    return math::Width(m_camera->GetViewport()) / size.width * 10.0f;
}

math::Vector Editor::AlignToGrid(const math::Vector& position) const
{
    const bool snap_position = SnapToGrid();
    if(!snap_position)
        return position;
    
    const math::Vector grid_size = GridSize();

    math::Vector aligned_position = position;
    aligned_position.x = math::Align(position.x, grid_size.x);
    aligned_position.y = math::Align(position.y, grid_size.y);

    return aligned_position;
}

void Editor::OnDeleteObject()
{
    const auto find_func = [this](const IObjectProxyPtr& proxy) {
        return (std::find(m_selected_ids.begin(), m_selected_ids.end(), proxy->Id()) != m_selected_ids.end());
    };

    mono::remove_if(m_proxies, find_func);
    ClearSelection();
    PreselectProxyObject(nullptr);
    m_grabbers.clear();
}

void Editor::RequestDeleteSelection(bool skip_confirmation)
{
    if(m_selected_ids.empty())
        return;

    if(skip_confirmation)
    {
        OnDeleteObject();
        return;
    }

    m_context.wants_delete = true;
    m_context.n_entities_to_delete = m_selected_ids.size();
}

void Editor::AddComponentToProxy(uint32_t component_hash, IObjectProxy* proxy_object)
{
    std::vector<Component>& components = proxy_object->GetComponents();

    const std::vector<Component*> added_components = component::AddComponent(component_hash, components);
    for(Component* component : added_components)
        m_entity_manager.AddComponent(proxy_object->Id(), component->hash);

    component::SortComponentsByPriority(components);
}

std::vector<uint32_t> Editor::AddComponentWithProperties(
    uint32_t component_hash, const std::vector<mono::Attribute>& property_overrides, IObjectProxy* proxy_object)
{
    std::vector<Component>& components = proxy_object->GetComponents();

    const std::vector<Component*> added_components = component::AddComponent(component_hash, components);

    // The requested component is added last, after any dependencies.
    Component* requested_component = added_components.back();
    for(const mono::Attribute& override_attribute : property_overrides)
    {
        for(mono::Attribute& attribute : requested_component->properties)
        {
            if(attribute.id == override_attribute.id)
                attribute.value = override_attribute.value;
        }
    }

    std::vector<uint32_t> added_hashes;
    for(const Component* component : added_components)
    {
        m_entity_manager.AddComponent(proxy_object->Id(), component->hash);
        added_hashes.push_back(component->hash);
    }

    // Sorting moves the components around, so the added ones are looked up again after it. The sort is
    // stable, so a new component of a kind the entity already has is still the last one of its kind.
    component::SortComponentsByPriority(components);

    for(uint32_t added_hash : added_hashes)
    {
        for(auto it = components.rbegin(); it != components.rend(); ++it)
        {
            if(it->hash == added_hash)
            {
                proxy_object->ComponentChanged(*it, 0);
                break;
            }
        }
    }

    return added_hashes;
}

void Editor::AddComponentToSelection(uint32_t component_hash)
{
    for(uint32_t id : m_selected_ids)
    {
        IObjectProxy* proxy_object = FindProxyObject(id);
        if(proxy_object)
            AddComponentToProxy(component_hash, proxy_object);
    }
}

void Editor::DeleteComponent(uint32_t index)
{
    for(uint32_t id : m_selected_ids)
    {
        IObjectProxy* proxy_object = FindProxyObject(id);
        if(!proxy_object)
            continue;

        std::vector<Component>& components = proxy_object->GetComponents();
        m_entity_manager.RemoveComponent(id, components[index].hash);
        components.erase(components.begin() + index);
    }
}

void Editor::AddComponentUI()
{
    m_context.open_add_component = true;
}

void Editor::OnContextMenu(int index, const math::Vector& menu_world_position)
{
    const bool handled = m_user_input_controller->HandleContextMenu(index, menu_world_position);
    if(!handled)
    {
        const std::string& menu_item = m_context.context_menu_items[index];
        if(menu_item == "Add Path Point")
            AddPathPoint(menu_world_position);
        else if(menu_item == "Remove Path Point")
            RemovePathPoint(menu_world_position);
    }
}

void Editor::AppendContextMenuItems(std::vector<std::string>& items) const
{
    for(uint32_t id : GetSelection())
    {
        IObjectProxy* proxy = FindProxyObject(id);
        if(proxy)
            proxy->AppendContextMenuItems(items);
    }
}

void Editor::AddPathPoint(const math::Vector& world_position)
{
    for(uint32_t id : m_selected_ids)
    {
        IObjectProxy* proxy = FindProxyObject(id);
        if(!proxy)
            continue;

        Component* path_component = proxy->GetComponentFromHash(PATH_COMPONENT);
        if(!path_component)
            continue;

        int path_type_int = 0;
        FindAttribute(PATH_TYPE_ATTRIBUTE, path_component->properties, path_type_int, FallbackMode::SET_DEFAULT);
        const mono::PathType path_type = mono::PathType(path_type_int);

        std::vector<math::Vector>* points = nullptr;
        for(mono::Attribute& attr : path_component->properties)
        {
            if(attr.id == PATH_POINTS_ATTRIBUTE)
            {
                points = &std::get<std::vector<math::Vector>>(attr.value);
                break;
            }
        }
        if(!points)
            continue;

        mono::TransformSystem* transform_system = m_system_context.GetSystem<mono::TransformSystem>();
        const math::Matrix& local_to_world = transform_system->GetTransform(id);
        const math::Matrix world_to_local = math::Inverse(local_to_world);
        const math::Vector local_pos = math::Transformed(world_to_local, world_position);

        if(path_type == mono::PathType::REGULAR)
        {
            if(points->size() < 2)
            {
                points->push_back(local_pos);
            }
            else
            {
                // Insert after the nearest segment.
                float best_dist = math::INF;
                int insert_after = int(points->size()) - 1;
                for(int i = 0; i < int(points->size()) - 1; ++i)
                {
                    const math::PointOnLineResult r = math::ClosestPointOnLine((*points)[i], (*points)[i + 1], local_pos);
                    const float d = math::DistanceBetween(r.point, local_pos);
                    if(d < best_dist)
                    {
                        best_dist = d;
                        insert_after = i;
                    }
                }
                points->insert(points->begin() + insert_after + 1, local_pos);
            }
        }
        else if(path_type == mono::PathType::BEZIER_CUBIC || path_type == mono::PathType::BEZIER_QUADRATIC)
        {
            // Find the anchor-to-anchor segment (straight-line approximation between anchor
            // positions) that the click landed nearest to, then split that segment in two.
            std::vector<int> anchors;
            for(int index = 0; index < int(points->size()); ++index)
            {
                if(mono::IsAnchorPoint(path_type, index))
                    anchors.push_back(index);
            }

            if(anchors.size() >= 2)
            {
                float best_dist = math::INF;
                int best_j = 0;
                for(int j = 0; j < int(anchors.size()) - 1; ++j)
                {
                    const math::Vector& a = (*points)[anchors[j]];
                    const math::Vector& b = (*points)[anchors[j + 1]];
                    const math::PointOnLineResult r = math::ClosestPointOnLine(a, b, local_pos);
                    const float d = math::DistanceBetween(r.point, local_pos);
                    if(d < best_dist)
                    {
                        best_dist = d;
                        best_j = j;
                    }
                }

                const int idx_a = anchors[best_j];
                const math::Vector p_a = (*points)[idx_a];
                const math::Vector p_b = (*points)[anchors[best_j + 1]];

                if(path_type == mono::PathType::BEZIER_CUBIC)
                {
                    // Layout: P0, C1out, C2in, P3, [C2in, P3]*
                    // Split segment [p_a, p_b] into two, placing new controls a third of the
                    // way in from each anchor toward the new anchor at the click position.
                    const math::Vector c_end = local_pos + (p_b - local_pos) * (2.0f / 3.0f);

                    if(idx_a == 0)
                    {
                        // First segment carries both controls explicitly; rebuild it in full.
                        const math::Vector c1 = p_a + (local_pos - p_a) * (1.0f / 3.0f);
                        const math::Vector c2 = p_a + (local_pos - p_a) * (2.0f / 3.0f);
                        points->erase(points->begin() + 1, points->begin() + 4);
                        points->insert(points->begin() + 1, { c1, c2, local_pos, c_end, p_b });
                    }
                    else
                    {
                        // Later segments store only the incoming control; replace it with the
                        // new anchor's pair of controls.
                        const math::Vector c2 = p_a + (local_pos - p_a) * (2.0f / 3.0f);
                        points->erase(points->begin() + idx_a + 1, points->begin() + idx_a + 2);
                        points->insert(points->begin() + idx_a + 1, { c2, local_pos, c_end });
                    }
                }
                else
                {
                    // Layout: A0, C0, A1, C1, ... — replace the segment's control with a
                    // control/anchor/control triple straddling the new anchor.
                    const math::Vector c1 = p_a + (local_pos - p_a) * 0.5f;
                    const math::Vector c2 = local_pos + (p_b - local_pos) * 0.5f;
                    points->erase(points->begin() + idx_a + 1, points->begin() + idx_a + 2);
                    points->insert(points->begin() + idx_a + 1, { c1, local_pos, c2 });
                }
            }
        }

        proxy->ComponentChanged(*path_component, PATH_POINTS_ATTRIBUTE);
        UpdateGrabbers();
        break;
    }
}

void Editor::RemovePathPoint(const math::Vector& world_position)
{
    for(uint32_t id : m_selected_ids)
    {
        IObjectProxy* proxy = FindProxyObject(id);
        if(!proxy)
            continue;

        Component* path_component = proxy->GetComponentFromHash(PATH_COMPONENT);
        if(!path_component)
            continue;

        int path_type_int = 0;
        FindAttribute(PATH_TYPE_ATTRIBUTE, path_component->properties, path_type_int, FallbackMode::SET_DEFAULT);
        const mono::PathType path_type = mono::PathType(path_type_int);

        std::vector<math::Vector>* points = nullptr;
        for(mono::Attribute& attr : path_component->properties)
        {
            if(attr.id == PATH_POINTS_ATTRIBUTE)
            {
                points = &std::get<std::vector<math::Vector>>(attr.value);
                break;
            }
        }
        if(!points)
            continue;

        const int num_points = int(points->size());
        const int min_points =
            (path_type == mono::PathType::BEZIER_CUBIC) ? 4 :
            (path_type == mono::PathType::BEZIER_QUADRATIC) ? 3 : 2;
        if(num_points <= min_points)
            continue;

        mono::TransformSystem* transform_system = m_system_context.GetSystem<mono::TransformSystem>();
        const math::Matrix& local_to_world = transform_system->GetTransform(id);
        const math::Matrix world_to_local = math::Inverse(local_to_world);
        const math::Vector local_pos = math::Transformed(world_to_local, world_position);

        // Only consider anchor (on-curve) points, never control points.
        float best_dist = math::INF;
        int closest_anchor = -1;
        for(int index = 0; index < num_points; ++index)
        {
            if(!mono::IsAnchorPoint(path_type, index))
                continue;

            // The first cubic anchor carries both explicit controls for the first segment;
            // there's no clean way to fold it away, so it's not a removal candidate.
            if(path_type == mono::PathType::BEZIER_CUBIC && index == 0)
                continue;

            const float d = math::DistanceBetween((*points)[index], local_pos);
            if(d < best_dist)
            {
                best_dist = d;
                closest_anchor = index;
            }
        }

        if(closest_anchor == -1)
            continue;

        if(path_type == mono::PathType::REGULAR)
        {
            points->erase(points->begin() + closest_anchor);
        }
        else if(path_type == mono::PathType::BEZIER_QUADRATIC)
        {
            // Layout: A0, C0, A1, C1, ... — drop the anchor with the control tying it to
            // its previous neighbour (or the following control when removing A0).
            if(closest_anchor == 0)
                points->erase(points->begin(), points->begin() + 2);
            else
                points->erase(points->begin() + closest_anchor - 1, points->begin() + closest_anchor + 1);
        }
        else if(path_type == mono::PathType::BEZIER_CUBIC)
        {
            // Layout: P0, C1out, C2in, P3, [C2in, P3]* — drop the anchor with the control
            // that was appended alongside it (or the preceding control for the last anchor).
            if(closest_anchor == num_points - 1)
                points->erase(points->begin() + closest_anchor - 1, points->begin() + closest_anchor + 1);
            else
                points->erase(points->begin() + closest_anchor, points->begin() + closest_anchor + 2);
        }

        proxy->ComponentChanged(*path_component, PATH_POINTS_ATTRIBUTE);
        UpdateGrabbers();
        break;
    }
}

void Editor::SelectItemCallback(int index)
{
    mono::TransformSystem* transform_system = m_system_context.GetSystem<mono::TransformSystem>();

    const std::string& selected_item = m_context.modal_items[index];

    if(m_modal_places_prefab)
    {
        const size_t slash_pos = selected_item.find_last_of('/');
        const size_t dot_pos = selected_item.find('.', (slash_pos == std::string::npos) ? 0 : slash_pos);
        const size_t name_start = (slash_pos == std::string::npos) ? 0 : slash_pos + 1;
        const std::string prefab_name = selected_item.substr(name_start, dot_pos - name_start);

        IObjectProxy* proxy = CreateEntityProxy(prefab_name, "", AlignToGrid(m_camera->GetPosition()));
        AddComponentWithProperties(PREFAB_COMPONENT, { { ENTITY_FILE_ATTRIBUTE, selected_item } }, proxy);

        SetSelection({ proxy->Id() });
        m_context.notifications.emplace_back(import_texture, "Placed Prefab...", 2.0f);
        return;
    }

    editor::World loaded_world = ::LoadWorld(selected_item.c_str(), &m_entity_manager, transform_system, this);
    if(loaded_world.loaded_proxies.empty())
        return;

    std::vector<const IObjectProxy*> loaded_proxies;

    Selection new_selection;
    for(IObjectProxyPtr& object : loaded_world.loaded_proxies)
    {
        new_selection.push_back(object->Id());
        loaded_proxies.push_back(object.get());
        m_proxies.push_back(std::move(object));
    }

    for(const std::string& trigger : loaded_world.leveldata.metadata.triggers)
        m_context.level_metadata.triggers.push_back(trigger);

    mono::make_unique(m_context.level_metadata.triggers);

    SetSelection(new_selection);
    TeleportToProxyObject(loaded_proxies);
    m_context.notifications.emplace_back(import_texture, "Imported Entity...", 2.0f);
}

void Editor::EditorMenuCallback(EditorMenuOptions option)
{
    if(option == EditorMenuOptions::NEW)
        NewEntityInternal(false);
    if(option == EditorMenuOptions::NEW_SPRITE)
        NewEntityInternal(true);
    else if(option == EditorMenuOptions::SAVE)
        Save();
    else if(option == EditorMenuOptions::IMPORT_ENTITY)
        ImportEntity();
    else if(option == EditorMenuOptions::PLACE_PREFAB)
        PlacePrefab();
    else if(option == EditorMenuOptions::EXPORT_ENTITY)
        ExportAsIndividualEntities();
    else if(option == EditorMenuOptions::EXPORT_ENTITY_COLLECTION)
        ExportAsEntityCollection();
    else if(option == EditorMenuOptions::DUPLICATE)
        DuplicateSelected();
    else if(option == EditorMenuOptions::REEXPORTENTITIES)
        ReExportEntities();
}

void Editor::ToolsMenuCallback(ToolsMenuOptions option)
{
    m_user_input_controller->SelectTool(option);
}

bool Editor::DrawObjectNames() const
{
    return m_context.draw_object_names;
}

void Editor::EnableDrawObjectNames(bool enable)
{
    m_context.draw_object_names = enable;
}

bool Editor::DrawSnappers() const
{
    return m_context.draw_snappers;
}

void Editor::EnableDrawSnappers(bool enable)
{
    m_context.draw_snappers = enable;
}

bool Editor::DrawOutline() const
{
    return m_context.draw_outline;
}

void Editor::EnableDrawOutline(bool enable)
{
    m_context.draw_outline = enable;
}

bool Editor::DrawLevelMetadata() const
{
    return m_context.draw_level_metadata;
}

void Editor::EnableDrawLevelMetadata(bool enable)
{
    m_context.draw_level_metadata = enable;
}

bool Editor::DrawLights() const
{
    return m_context.draw_lights;
}

void Editor::EnableLights(bool enable)
{
    m_context.draw_lights = enable;
    m_renderer->ToggleLighting();
}

const mono::Color::RGBA& Editor::BackgroundColor() const
{
    return m_context.level_metadata.background_color;
}

void Editor::SetBackgroundColor(const mono::Color::RGBA& color)
{
    m_context.level_metadata.background_color = color;
    m_renderer->SetClearColor(color);
}

const mono::Color::RGBA& Editor::AmbientShade() const
{
    return m_context.level_metadata.background_color;
}

void Editor::SetAmbientShade(const mono::Color::RGBA& color)
{
    m_context.level_metadata.ambient_shade = color;
    m_renderer->SetAmbientShade(color);
}

void Editor::ResetCameraZoom()
{
    m_camera->SetTargetViewportSize(m_context.level_metadata.camera_size);
}

void Editor::ResetCameraPosition()
{
    m_camera->SetTargetPosition(m_context.level_metadata.camera_position);
}

bool Editor::DrawGrid() const
{
    return m_context.draw_grid;
}

void Editor::EnableDrawGrid(bool enable)
{
    m_context.draw_grid = enable;
}

bool Editor::SnapToGrid() const
{
    return m_context.snap_to_grid;
}

void Editor::EnableSnapToGrid(bool enable)
{
    m_context.snap_to_grid = enable;

    char text_buffer[128];
    std::snprintf(text_buffer, std::size(text_buffer), "Snap to Grid: %s", enable ? "Enabled" : "Disabled");
    m_context.notifications.push_back({information_texture, text_buffer, 1.0f});
}

math::Vector Editor::GridSize() const
{
    return m_context.grid_size;
}

void Editor::EnableDrawAllObjects(bool enable)
{
    m_context.draw_all_objects = enable;

    std::vector<IObjectProxy*> proxies;
    
    if(m_context.draw_all_objects)
    {
        for(IObjectProxyPtr& proxy_ptr : m_proxies)
            proxies.push_back(proxy_ptr.get());
    }
    
    m_component_detail_visualizer->SetObjectProxies(proxies);
}

bool Editor::DrawAllObjects() const
{
    return m_context.draw_all_objects;
}

void Editor::DuplicateSelected()
{
    Selection duplicated_selection;

    for(uint32_t id : m_selected_ids)
    {
        IObjectProxy* proxy_object = FindProxyObject(id);
        if(!proxy_object)
            continue;

        IObjectProxyPtr cloned_proxy = proxy_object->Clone();
        if(cloned_proxy)
        {
            const uint32_t cloned_entity_id = cloned_proxy->Id();
            
            mono::TransformSystem* transform_system = m_system_context.GetSystem<mono::TransformSystem>();
            math::Matrix& transform = transform_system->GetTransform(cloned_entity_id);
            math::Translate(transform, math::Vector(1.0f, 1.0f));

            m_proxies.push_back(std::move(cloned_proxy));
            duplicated_selection.push_back(cloned_entity_id);
        }
    }

    SetSelection(duplicated_selection);
}

void Editor::ReExportEntities()
{
    mono::TransformSystem* transform_system = m_system_context.GetSystem<mono::TransformSystem>();

    const std::vector<std::string>& all_entities = GetAllEntities();

    for(auto entity_file : all_entities)
    {
        editor::World loaded_world = ::LoadWorld(entity_file.c_str(), &m_entity_manager, transform_system, this);

        for(IObjectProxyPtr& proxy : loaded_world.loaded_proxies)
        {
            std::string filename = "res/entities/" + std::string(proxy->Name()) + ".entity";
            std::replace(filename.begin(), filename.end(), ' ', '_');

            game::LevelMetadata metadata;
            editor::WriteComponentEntities(filename, metadata, { proxy.get() });
        }
    }
}

void Editor::SetPickingTarget(uint32_t component_hash, uint32_t* target_data)
{
    m_pick_component_hash = component_hash;
    m_pick_target = target_data;
}

void Editor::EnterMode(EditorMode new_mode)
{
    m_mode_stack.push(new_mode);

    const char* mode_text = nullptr;
    if(new_mode == EditorMode::DEFAULT)
        mode_text = "Default";
    else if(new_mode == EditorMode::REFERENCE_PICKING)
        mode_text = "Reference Picking";

    char text_buffer[128] = {};
    std::snprintf(text_buffer, std::size(text_buffer), "%s", mode_text);
    m_context.notifications.push_back({information_texture, text_buffer, 5.0f});
}

void Editor::PopMode()
{
    MONO_ASSERT(m_mode_stack.size() > 1);
    m_mode_stack.pop();
}
