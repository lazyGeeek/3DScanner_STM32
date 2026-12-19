// GLEW first: the OpenGL library's headers use its types.
#include <GL/glew.h>

#include "visualizer/render/scene_renderer.hpp"

#include <open_gl/buffers/frame_buffer.hpp>
#include <open_gl/buffers/vertex_array.hpp>
#include <open_gl/buffers/vertex_buffer.hpp>
#include <open_gl/renderer.hpp>
#include <open_gl/resources/mesh_interface.hpp>
#include <open_gl/resources/shader.hpp>

#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <limits>
#include <stdexcept>

namespace Visualizer::Render
{
    // Coloured vertices (position, colour) in a vertex array, drawn by
    // OpenGL::Renderer as lines or points. Update() replaces the data.
    class LineMesh final : public OpenGL::Resources::IMesh
    {
    public:
        LineMesh() = default;
        LineMesh(const LineMesh&) = delete;
        LineMesh& operator=(const LineMesh&) = delete;
        LineMesh(LineMesh&&) = delete;
        LineMesh& operator=(LineMesh&&) = delete;
        ~LineMesh() = default;

        void Update(const std::vector<ColoredVertex>& vertices)
        {
            m_count = static_cast<std::uint32_t>(vertices.size());
            if (vertices.empty()) {
                m_array.reset();
                m_buffer.reset();
                return;
            }

            std::vector<float> data;
            data.reserve(vertices.size() * 6);
            for (const ColoredVertex& vertex : vertices) {
                data.insert(data.end(), { vertex.Position.x, vertex.Position.y,
                                          vertex.Position.z, vertex.Color.r, vertex.Color.g,
                                          vertex.Color.b });
            }

            // A new vertex array per update: the library's buffers are static.
            m_array = std::make_unique<OpenGL::Buffers::VertexArray>();
            m_buffer = std::make_unique<OpenGL::Buffers::VertexBuffer<float>>(data);
            constexpr auto stride = static_cast<std::uint64_t>(sizeof(float) * 6);
            m_array->BindAttribute(0, *m_buffer, OpenGL::Buffers::EType::Float, 3, stride, 0);
            m_array->BindAttribute(1, *m_buffer, OpenGL::Buffers::EType::Float, 3, stride,
                                   static_cast<intptr_t>(sizeof(float) * 3));
            m_array->Unbind();
        }

        void Bind() override
        {
            if (m_array)
                m_array->Bind();
        }

        void Unbind() override
        {
            if (m_array)
                m_array->Unbind();
        }

        std::uint32_t GetVertexCount() override
        {
            return m_count;
        }

        std::uint32_t GetIndexCount() override
        {
            return 0;
        }

    private:
        std::unique_ptr<OpenGL::Buffers::VertexArray> m_array;
        std::unique_ptr<OpenGL::Buffers::VertexBuffer<float>> m_buffer;
        std::uint32_t m_count = 0;
    };

    SceneRenderer::SceneRenderer(const std::filesystem::path& shaderFolder)
        : m_renderer(std::make_unique<OpenGL::Renderer>())
        , m_frameBuffer(std::make_unique<OpenGL::Buffers::FrameBuffer>(16, 16))
        , m_grid(std::make_shared<LineMesh>())
        , m_axes(std::make_shared<LineMesh>())
        , m_trajectory(std::make_shared<LineMesh>())
        , m_cloud(std::make_shared<LineMesh>())
        , m_device(std::make_shared<LineMesh>())
    {
        m_shader = OpenGL::Resources::Shader::CreateUniquePtr(OpenGL::Resources::ShaderInfo {
            .Name = "scene",
            .Vertex = shaderFolder / "scene.vert",
            .Fragment = shaderFolder / "scene.frag",
            .Geometry = std::nullopt,
        });
        if (!m_shader)
            throw std::runtime_error("Can't build the scene shader from " +
                                     shaderFolder.string());

        m_grid->Update(MakeGrid(10.0f, 0.5f));
        m_axes->Update(MakeAxes(1.0f));
    }

    SceneRenderer::~SceneRenderer() = default;

    void SceneRenderer::SetTrajectory(std::span<const glm::vec3> points)
    {
        m_trajectory->Update(MakePath(points));
    }

    void SceneRenderer::SetCloud(std::span<const glm::vec3> points)
    {
        float zMin = std::numeric_limits<float>::max();
        float zMax = std::numeric_limits<float>::lowest();
        for (const glm::vec3& point : points) {
            zMin = std::min(zMin, point.z);
            zMax = std::max(zMax, point.z);
        }
        m_cloud->Update(MakeCloud(points, zMin, zMax));
    }

    std::uint32_t SceneRenderer::Render(const OrbitCamera& camera,
                                        const std::optional<DevicePose>& device,
                                        const SceneOptions& options, int width, int height)
    {
        width = std::clamp(width, 1, 8192);
        height = std::clamp(height, 1, 8192);
        if (width != m_width || height != m_height) {
            m_frameBuffer->Resize(static_cast<std::uint16_t>(width),
                                  static_cast<std::uint16_t>(height));
            m_width = width;
            m_height = height;
        }

        if (options.ShowDevice && device)
            m_device->Update(MakeDevice(device->Position, device->Orientation, device->RangeHit));

        // Keep the caller's target and viewport: this runs while the UI is
        // being built, and the UI is drawn afterwards into whatever was bound.
        std::array<GLint, 4> previousViewport {};
        glGetIntegerv(GL_VIEWPORT, previousViewport.data());
        GLint previousFramebuffer = 0;
        glGetIntegerv(GL_FRAMEBUFFER_BINDING, &previousFramebuffer);

        m_frameBuffer->Bind();
        m_renderer->SetViewPort(0, 0, static_cast<std::uint32_t>(width),
                                static_cast<std::uint32_t>(height));
        m_renderer->SetClearColor(0.11f, 0.12f, 0.14f);
        m_renderer->Clear(true, true, false);
        m_renderer->SetCapability(OpenGL::Settings::ERenderingCapability::DepthTest, true);
        m_renderer->SetCapability(OpenGL::Settings::ERenderingCapability::CullFace, false);
        glEnable(GL_PROGRAM_POINT_SIZE);

        const glm::mat4 viewProjection =
            camera.GetProjection(static_cast<float>(width) / static_cast<float>(height)) *
            camera.GetView();

        m_shader->Bind();
        m_shader->SetUniformMat4("u_ViewProjection", viewProjection);
        m_shader->SetUniformFloat("u_PointSize", options.PointSize);

        using OpenGL::Settings::EPrimitiveMode;
        const auto draw = [&](const std::shared_ptr<LineMesh>& mesh, EPrimitiveMode mode) {
            if (mesh->GetVertexCount() > 0)
                m_renderer->Draw(mesh, mode);
        };

        if (options.ShowGrid)
            draw(m_grid, EPrimitiveMode::Lines);
        draw(m_axes, EPrimitiveMode::Lines);
        if (options.ShowTrajectory)
            draw(m_trajectory, EPrimitiveMode::Lines);
        if (options.ShowCloud)
            draw(m_cloud, EPrimitiveMode::Points);
        if (options.ShowDevice && device)
            draw(m_device, EPrimitiveMode::Lines);

        m_shader->Unbind();
        glBindVertexArray(0);
        m_renderer->SetCapability(OpenGL::Settings::ERenderingCapability::DepthTest, false);
        glDisable(GL_PROGRAM_POINT_SIZE);
        glBindFramebuffer(GL_FRAMEBUFFER, static_cast<GLuint>(previousFramebuffer));
        glViewport(previousViewport[0], previousViewport[1], previousViewport[2],
                   previousViewport[3]);

        return m_frameBuffer->GetRenderTextureId();
    }
} // namespace Visualizer::Render
