#pragma once

#include "visualizer/render/orbit_camera.hpp"
#include "visualizer/render/scene_geometry.hpp"

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <span>
#include <vector>

namespace OpenGL
{
    class Renderer;
}

namespace OpenGL::Buffers
{
    class FrameBuffer;
}

namespace OpenGL::Resources
{
    class Shader;
}

namespace Visualizer::Render
{
    class LineMesh;

    struct SceneOptions
    {
        bool ShowGrid = true;
        bool ShowTrajectory = true;
        bool ShowCloud = true;
        bool ShowDevice = true;
        float PointSize = 3.0f;
    };

    struct DevicePose
    {
        glm::vec3 Position { 0.0f };
        glm::quat Orientation { 1.0f, 0.0f, 0.0f, 0.0f };
        float RangeHit = -1.0f; // m along +X, or negative
    };

    // Draws the scene into an offscreen framebuffer with the OpenGL library,
    // for the viewport panel to show as an ImGui image. Needs a current OpenGL
    // 3.3+ context with GLEW initialized.
    class SceneRenderer
    {
    public:
        // Loads resources/shaders/scene.{vert,frag} from `shaderFolder`.
        // Throws std::runtime_error if they don't compile.
        explicit SceneRenderer(const std::filesystem::path& shaderFolder);
        ~SceneRenderer();

        SceneRenderer(const SceneRenderer&) = delete;
        SceneRenderer& operator=(const SceneRenderer&) = delete;
        SceneRenderer(SceneRenderer&&) = delete;
        SceneRenderer& operator=(SceneRenderer&&) = delete;

        // Replace the trajectory and the cloud (only when they changed).
        void SetTrajectory(std::span<const glm::vec3> points);
        void SetCloud(std::span<const glm::vec3> points);

        // Renders at `width` x `height` pixels; returns the colour texture.
        std::uint32_t Render(const OrbitCamera& camera, const std::optional<DevicePose>& device,
                             const SceneOptions& options, int width, int height);

    private:
        std::unique_ptr<OpenGL::Renderer> m_renderer;
        std::unique_ptr<OpenGL::Buffers::FrameBuffer> m_frameBuffer;
        std::unique_ptr<OpenGL::Resources::Shader> m_shader;
        std::shared_ptr<LineMesh> m_grid;
        std::shared_ptr<LineMesh> m_axes;
        std::shared_ptr<LineMesh> m_trajectory;
        std::shared_ptr<LineMesh> m_cloud;
        std::shared_ptr<LineMesh> m_device;
        int m_width = 0;
        int m_height = 0;
    };
} // namespace Visualizer::Render
