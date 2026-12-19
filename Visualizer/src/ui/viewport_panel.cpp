#include "visualizer/ui/viewport_panel.hpp"

#include <imgui.h>

#include <algorithm>

namespace Visualizer::Ui
{
    ViewportPanel::ViewportPanel(AppContext& context, Render::SceneRenderer& renderer)
        : m_context(context)
        , m_renderer(renderer)
    {
    }

    void ViewportPanel::drawToolbar()
    {
        ImGui::Checkbox("Grid", &m_options.ShowGrid);
        ImGui::SameLine();
        ImGui::Checkbox("Path", &m_options.ShowTrajectory);
        ImGui::SameLine();
        ImGui::Checkbox("Points", &m_options.ShowCloud);
        ImGui::SameLine();
        ImGui::Checkbox("Device", &m_options.ShowDevice);
        ImGui::SameLine();
        ImGui::Checkbox("Follow", &m_follow);

        ImGui::SetNextItemWidth(80.0f);
        ImGui::SliderFloat("##PointSize", &m_options.PointSize, 1.0f, 8.0f, "%.0f px");
        ImGui::SameLine();
        if (ImGui::Button("Reset view"))
            m_camera.Reset();
        ImGui::SameLine();
        if (ImGui::Button("Clear"))
            m_context.GetSession().ClearGeometry();

        const Device::SessionSnapshot snapshot = m_context.GetSession().GetSnapshot();
        ImGui::TextDisabled("%zu path points, %zu scan points. Drag: orbit (left), pan "
                            "(right); wheel: zoom.",
                            snapshot.TrajectoryPoints, snapshot.CloudPoints);
    }

    void ViewportPanel::handleInput()
    {
        if (!ImGui::IsItemHovered())
            return;

        const ImGuiIO& io = ImGui::GetIO();
        const ImVec2 size = ImGui::GetItemRectSize();
        const float scale = 1.0f / std::max(size.y, 1.0f);

        if (io.MouseWheel != 0.0f)
            m_camera.Zoom(io.MouseWheel);

        if (ImGui::IsMouseDragging(ImGuiMouseButton_Left))
            m_camera.Orbit(glm::vec2 { -io.MouseDelta.x, io.MouseDelta.y } * scale * 3.0f);

        if (ImGui::IsMouseDragging(ImGuiMouseButton_Right) ||
            ImGui::IsMouseDragging(ImGuiMouseButton_Middle)) {
            m_follow = false;
            m_camera.Pan(glm::vec2 { -io.MouseDelta.x, io.MouseDelta.y } * scale);
        }
    }

    void ViewportPanel::Draw()
    {
        ImGui::SetNextWindowPos({ 380.0f, 30.0f }, ImGuiCond_FirstUseEver);
        ImGui::SetNextWindowSize({ 610.0f, 860.0f }, ImGuiCond_FirstUseEver);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, { 4.0f, 4.0f });
        const bool open = ImGui::Begin("3D View");
        ImGui::PopStyleVar();
        if (!open) {
            ImGui::End();
            return;
        }

        drawToolbar();

        Device::Session& session = m_context.GetSession();
        if (session.CopyGeometry(m_geometryRevision, m_geometry)) {
            m_renderer.SetTrajectory(m_geometry.Trajectory);
            m_renderer.SetCloud(m_geometry.Cloud);
        }

        std::optional<Render::DevicePose> pose;
        if (const auto snapshot = session.GetSnapshot(); snapshot.State) {
            const Device::DeviceState& state = *snapshot.State;
            pose = Render::DevicePose {
                .Position = state.Position,
                .Orientation = state.Orientation,
                .RangeHit = state.Distance.value_or(-1.0f),
            };
            if (m_follow)
                m_camera.Target = state.Position;
        }

        const ImVec2 available = ImGui::GetContentRegionAvail();
        const int width = std::max(static_cast<int>(available.x), 1);
        const int height = std::max(static_cast<int>(available.y), 1);
        const std::uint32_t texture = m_renderer.Render(m_camera, pose, m_options, width, height);

        // OpenGL textures start at the bottom row.
        ImGui::Image(static_cast<ImTextureID>(texture),
                     { static_cast<float>(width), static_cast<float>(height) }, { 0.0f, 1.0f },
                     { 1.0f, 0.0f });
        handleInput();

        ImGui::End();
    }
} // namespace Visualizer::Ui
