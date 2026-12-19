// GLEW before any other OpenGL header.
#include <GL/glew.h>

#include "visualizer/core/application.hpp"

#include "visualizer/render/scene_renderer.hpp"
#include "visualizer/ui/app_context.hpp"
#include "visualizer/ui/calibration_panel.hpp"
#include "visualizer/ui/connection_panel.hpp"
#include "visualizer/ui/telemetry_panel.hpp"
#include "visualizer/ui/viewport_panel.hpp"

#include <open_gl/buffers/frame_buffer.hpp>
#include <open_gl/driver.hpp>
#include <ui/renderers/opengl_renderer.hpp>
#include <ui/styling/style.hpp>
#include <ui/ui_manager.hpp>
#include <window/sdl3.hpp>

#include <SDL3/SDL_hints.h>

#include <cstddef>
#include <exception>
#include <fstream>
#include <iostream>
#include <vector>
#include <stdexcept>
#include <string>
#include <utility>

namespace Visualizer::Core
{
    namespace
    {
        const char* const SettingsFileName = "visualizer.cfg";
        const char* const LayoutFileName = "layout.ini";

        void chooseVideoDriver()
        {
#if defined(__linux__)
            // GLEW (used by the OpenGL library) is built for GLX, so prefer X11
            // (XWayland on Wayland desktops). SDL_VIDEO_DRIVER still wins.
            SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "x11,wayland");
            SDL_SetHint(SDL_HINT_VIDEO_FORCE_EGL, "0");
#endif
        }
    } // namespace

    Application::Application(ApplicationOptions options)
        : m_options(std::move(options))
        , m_connections(m_session)
    {
        const auto settingsFile = m_options.ConfigFolder / SettingsFileName;
        if (!m_settings.Load(settingsFile))
            std::cerr << "Can't read " << settingsFile << "; using defaults\n";

        chooseVideoDriver();
        m_window = std::make_unique<Window::SDL3>(Window::WindowInit {
            .Title = "Scanner Visualizer",
            .Size = { .Width = 1380, .Height = 900 },
        });
        m_window->SetMinimumSize({ .Width = 800, .Height = 600 });
        m_window->SetVsync(true);
        m_window->MakeCurrentContext();

        glewExperimental = GL_TRUE;
        try {
            m_driver = std::make_unique<OpenGL::Driver>(false);
        } catch (const std::exception& error) {
            throw std::runtime_error(
                std::string(error.what()) +
                " (on Linux, GLEW needs an X11/GLX context: try SDL_VIDEO_DRIVER=x11)");
        }

        m_ui = std::make_unique<UI::UIManager>(
            std::make_unique<UI::Renderers::OpenGLRenderer>(UI::Renderers::OpenGLRendererInit {
                .Window = m_window->GetWindow(),
                .GLContext = m_window->GetContext(),
                .GlslVersion = "#version 330",
                .InstallCallbacks = true,
            }),
            m_options.ConfigFolder / LayoutFileName);
        m_ui->EnableDocking(true);
        m_ui->ApplyStyle(UI::Styling::EStyle::CustomDark);
        m_ui->GetCanvas().SetDockspace(true);

        m_sceneRenderer =
            std::make_unique<Render::SceneRenderer>(m_options.ResourceFolder / "shaders");

        m_context = std::make_unique<Ui::AppContext>(m_session, m_connections, m_settings,
                                                     settingsFile);

        UI::Canvas& canvas = m_ui->GetCanvas();
        canvas.CreatePanel<Ui::ViewportPanel>(*m_context, *m_sceneRenderer);
        canvas.CreatePanel<Ui::ConnectionPanel>(*m_context);
        canvas.CreatePanel<Ui::TelemetryPanel>(*m_context);
        canvas.CreatePanel<Ui::CalibrationPanel>(*m_context);

        if (m_options.ConnectAtStart) {
            Links::LinkSettings& link = m_context->GetLinkSettings();
            link.Link = *m_options.ConnectAtStart;
            m_connections.Connect(link);
        }
    }

    Application::~Application()
    {
        m_connections.Disconnect();
        if (m_context)
            m_context->SaveSettings();

        // Panels hold references to the context and the renderer.
        if (m_ui)
            m_ui->GetCanvas().RemoveAllPanels();
        m_context.reset();
        m_sceneRenderer.reset();
        m_ui.reset();
        m_driver.reset();
        m_window.reset();
    }

    bool Application::saveScreenshot(const std::filesystem::path& file, int width, int height)
    {
        if (width <= 0 || height <= 0)
            return false;

        const auto w = static_cast<std::size_t>(width);
        const auto h = static_cast<std::size_t>(height);
        std::vector<std::uint8_t> pixels(w * h * 3);
        glPixelStorei(GL_PACK_ALIGNMENT, 1);
        glReadBuffer(GL_COLOR_ATTACHMENT0);
        glReadPixels(0, 0, width, height, GL_RGB, GL_UNSIGNED_BYTE, pixels.data());

        std::ofstream out(file, std::ios::binary);
        out << "P6\n" << width << ' ' << height << "\n255\n";
        // OpenGL rows start at the bottom; PPM rows at the top.
        for (std::size_t row = h; row-- > 0;)
            out.write(reinterpret_cast<const char*>(pixels.data() + row * w * 3), // NOLINT
                      static_cast<std::streamsize>(w * 3));
        return static_cast<bool>(out);
    }

    int Application::Run()
    {
        std::uint64_t frames = 0;
        while (!m_window->ShouldClose()) {
            m_window->PollEvents();

            const auto size = m_window->GetFramebufferSize();
            const bool last = m_options.MaxFrames != 0 && ++frames >= m_options.MaxFrames;

            // A screenshot frame is drawn offscreen: some drivers (VMs, hidden
            // windows) don't give the window's pixels back.
            std::unique_ptr<OpenGL::Buffers::FrameBuffer> capture;
            if (last && !m_options.ScreenshotFile.empty() && size.Width > 0 && size.Height > 0) {
                capture = std::make_unique<OpenGL::Buffers::FrameBuffer>(
                    static_cast<std::uint16_t>(size.Width), static_cast<std::uint16_t>(size.Height));
                capture->Bind();
            }

            glViewport(0, 0, size.Width, size.Height);
            glClearColor(0.08f, 0.08f, 0.09f, 1.0f);
            glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

            m_ui->Render();

            if (capture) {
                if (!saveScreenshot(m_options.ScreenshotFile, size.Width, size.Height))
                    std::cerr << "Can't write " << m_options.ScreenshotFile << '\n';
                capture->Unbind();
            }

            m_window->SwapBuffers();
            if (last)
                break;
        }
        return 0;
    }
} // namespace Visualizer::Core
