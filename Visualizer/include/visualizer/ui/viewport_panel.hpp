#pragma once

#include "visualizer/render/orbit_camera.hpp"
#include "visualizer/render/scene_renderer.hpp"
#include "visualizer/ui/app_context.hpp"

#include <ui/panels/panel.hpp>

#include <glm/glm.hpp>

#include <cstdint>
#include <vector>

namespace Visualizer::Ui
{
    // The 3D view: grid, trajectory, point cloud and the device, drawn by the
    // SceneRenderer into a texture. Drag with the left button to orbit, the
    // right or middle button to pan; the wheel zooms.
    class ViewportPanel final : public UI::Panels::IPanel
    {
    public:
        ViewportPanel(AppContext& context, Render::SceneRenderer& renderer);

        void Draw() override;

    private:
        void drawToolbar();
        void handleInput();

        AppContext& m_context;
        Render::SceneRenderer& m_renderer;
        Render::OrbitCamera m_camera;
        Render::SceneOptions m_options;
        bool m_follow = false;

        std::uint64_t m_geometryRevision = 0;
        Device::SessionGeometry m_geometry;
    };
} // namespace Visualizer::Ui
