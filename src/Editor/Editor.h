
#pragma once

#include "System/System.h"
#include "ISelectionHandler.h"
#include "Zone/ZoneBase.h"
#include "Events/EventFwd.h"

#include "UI/MainMenuOptions.h"
#include "UI/UIContext.h"

#include "ObjectProxies/IObjectProxy.h"
#include "EntitySystem/ObjectAttribute.h"
#include "Grabber.h"

#include <memory>
#include <stack>

namespace mono
{
    class StaticBackground;
    class ImGuiInputHandler;
}

namespace game
{
    class GroundPaintData;
}

namespace editor
{
    constexpr uint32_t NO_SELECTION = std::numeric_limits<uint32_t>::max();

    enum class EditorMode
    {
        DEFAULT,
        REFERENCE_PICKING,
    };

    class Editor : public mono::ZoneBase, public editor::ISelectionHandler
    {
    public:

        Editor(
            System::IWindow* window,
            mono::IEntityManager& entity_manager,
            mono::EventHandler& event_handler,
            mono::SystemContext& system_context,
            struct Config& editor_config,
            uint32_t max_entities
        );

        virtual ~Editor();

        void OnLoad(mono::ICamera* camera, mono::IRenderer* renderer) override;
        int OnUnload() override;
        void PostUpdate() override;

        void SwitchWorld(const std::string& new_world_filename);
        void CreateNewWorld(const std::string& new_world);
        void LoadWorld(const std::string& world_filename);

        void Quit();
        void Save();
        void ImportEntity();

        // Places an entity that refers to an entity file, picked from a list, instead of copying it in.
        void PlacePrefab();
        void ExportAsIndividualEntities();
        void ExportAsEntityCollection();

        void SetSelection(const Selection& selected_ids) override;
        const Selection& GetSelection() const override;
        void AddToSelection(const Selection& selected_ids) override;
        void RemoveFromSelection(const Selection& selected_ids) override;
        void ClearSelection() override;
        void UpdateSelection();
        void MoveSelectionToHere();

        void SetSelectionPoint(const math::Vector& selection_point);
        void SetSelectionBox(const math::Quad& selection_box);

        void PreselectProxyObject(IObjectProxy* proxy_object);

        void TeleportToProxyObject(const IObjectProxy* proxy_object);
        void TeleportToProxyObject(const std::vector<const IObjectProxy*>& proxies);
        void TeleportToSelectedProxyObject();
        IObjectProxy* FindProxyObject(const math::Vector& position);
        std::vector<IObjectProxy*> FindProxiesFromBox(const math::Quad& world_bb) const;
        IObjectProxy* FindProxyObject(uint32_t proxy_id) const;

        void SelectGrabber(const math::Vector& position);
        Grabber* FindGrabber(const math::Vector& position);

        void UpdateGrabbers();

        float GetPickingDistance() const;
        math::Vector AlignToGrid(const math::Vector& position) const;

        void NewEntityInternal(bool with_sprite);
        void OnDeleteObject();

        // Deletes the selection right away when skip_confirmation is set, otherwise asks first.
        void RequestDeleteSelection(bool skip_confirmation);

        void AddComponentToProxy(uint32_t component_hash, IObjectProxy* proxy_object);

        // Like AddComponentToProxy, but with property_overrides applied to the new component and the
        // entity updated with the data of everything added. Returns the hashes of the added components,
        // the requested one last, any dependencies it pulled in before it.
        std::vector<uint32_t> AddComponentWithProperties(
            uint32_t component_hash, const std::vector<mono::Attribute>& property_overrides, IObjectProxy* proxy_object);
        void AddComponentToSelection(uint32_t component_hash);
        void DeleteComponent(uint32_t index);
        void AddComponentUI();

        void OnContextMenu(int index, const math::Vector& menu_world_position);
        void AppendContextMenuItems(std::vector<std::string>& items) const;
        void AddPathPoint(const math::Vector& world_position);
        void RemovePathPoint(const math::Vector& world_position);
        void SelectItemCallback(int index);
        void EditorMenuCallback(EditorMenuOptions index);
        void ToolsMenuCallback(ToolsMenuOptions index);

        bool DrawObjectNames() const;
        void EnableDrawObjectNames(bool enable);

        bool DrawSnappers() const;
        void EnableDrawSnappers(bool enable);

        bool DrawOutline() const;
        void EnableDrawOutline(bool enable);

        bool DrawLevelMetadata() const;
        void EnableDrawLevelMetadata(bool enable);

        bool DrawLights() const;
        void EnableLights(bool enable);

        const mono::Color::RGBA& BackgroundColor() const;
        void SetBackgroundColor(const mono::Color::RGBA& color);
        const mono::Color::RGBA& AmbientShade() const;
        void SetAmbientShade(const mono::Color::RGBA& color);

        void ResetCameraZoom();
        void ResetCameraPosition();

        bool DrawGrid() const;
        void EnableDrawGrid(bool enable);

        bool SnapToGrid() const;
        void EnableSnapToGrid(bool enable);
        math::Vector GridSize() const;

        void EnableDrawAllObjects(bool enable);
        bool DrawAllObjects() const;

        void DuplicateSelected();
        void ReExportEntities();

        void SetPickingTarget(uint32_t component_hash, uint32_t* target_data);

        void EnterMode(EditorMode new_mode);
        void PopMode();

        const std::vector<IObjectProxyPtr>& GetProxies() const;

        // A new entity with name_folder and transform components, at the exact position (no grid snapping).
        IObjectProxy* CreateEntityProxy(const std::string& name, const std::string& folder, const math::Vector& position);

        // Removes the component at component_index from the entity.
        void RemoveComponentFromProxy(IObjectProxy* proxy_object, size_t component_index);

        // Adds the trigger names used by event attributes to the level's trigger list, so they can be
        // picked in the property panel. Names already in the list are skipped.
        void RegisterTriggers(const std::vector<mono::Attribute>& attributes);
        const std::string& GetWorldFilename() const;
        game::GroundPaintData* GetGroundPaintData();

    private:

        System::IWindow* m_window;
        mono::IEntityManager& m_entity_manager;
        mono::EventHandler& m_event_handler;
        mono::SystemContext& m_system_context;
        Config& m_editor_config;

        std::string m_world_filename;
        std::string m_new_world_filename;

        mono::ICamera* m_camera;
        mono::IRenderer* m_renderer;

        editor::UIContext m_context;

        std::unique_ptr<mono::ImGuiInputHandler> m_input_handler;
        std::unique_ptr<class UserInputController> m_user_input_controller;
        std::unique_ptr<class ComponentDetailVisualizer> m_component_detail_visualizer;
        class SelectionVisualizer* m_selection_visualizer; 

        Selection m_selected_ids;
        uint32_t m_preselected_id;
        std::stack<EditorMode> m_mode_stack;

        uint32_t m_pick_component_hash;
        uint32_t* m_pick_target;
        uint32_t m_pick_list_attribute_id;
        uint32_t m_pick_list_index;

        std::vector<IObjectProxyPtr> m_proxies;
        std::vector<editor::Grabber> m_grabbers;

        std::unique_ptr<class EditorServer> m_server;
        std::shared_ptr<game::GroundPaintData> m_ground_paint_data;

        // The entity list is shared by Import Entity and Place Entity, this says which one opened it.
        bool m_modal_places_prefab = false;
    };
}
