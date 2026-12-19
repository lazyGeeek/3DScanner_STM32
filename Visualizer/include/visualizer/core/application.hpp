#pragma once

#include "visualizer/core/settings.hpp"
#include "visualizer/device/session.hpp"
#include "visualizer/links/connection_manager.hpp"

#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>

namespace Window
{
    class SDL3;
}

namespace OpenGL
{
    class Driver;
}

namespace UI
{
    class UIManager;
}

namespace Visualizer::Render
{
    class SceneRenderer;
}

namespace Visualizer::Ui
{
    class AppContext;
}

namespace Visualizer::Core
{
    struct ApplicationOptions
    {
        // Holds shaders/ (next to the executable by default).
        std::filesystem::path ResourceFolder;
        // Settings and the window layout go here.
        std::filesystem::path ConfigFolder;
        // Connect to this link at start-up (e.g. the simulator).
        std::optional<Device::ELink> ConnectAtStart;
        // Stop after this many frames (0: until the window is closed).
        std::uint64_t MaxFrames = 0;
        // With MaxFrames: save the last frame here (binary PPM).
        std::filesystem::path ScreenshotFile;
    };

    // The Visualizer: an SDL3 window (Window library) with an OpenGL context,
    // the OpenGL library for the 3D view, and the UI library for the panels.
    class Application
    {
    public:
        explicit Application(ApplicationOptions options);
        ~Application();

        Application(const Application&) = delete;
        Application& operator=(const Application&) = delete;
        Application(Application&&) = delete;
        Application& operator=(Application&&) = delete;

        // Runs until the window is closed. Returns the exit code.
        int Run();

    private:
        // Reads the bound framebuffer's colour back and writes it as a PPM.
        static bool saveScreenshot(const std::filesystem::path& file, int width, int height);

        ApplicationOptions m_options;
        Settings m_settings;
        Device::Session m_session;
        Links::ConnectionManager m_connections;

        // Destroyed in reverse: the UI and renderer before the GL context.
        std::unique_ptr<Window::SDL3> m_window;
        std::unique_ptr<OpenGL::Driver> m_driver;
        std::unique_ptr<UI::UIManager> m_ui;
        std::unique_ptr<Render::SceneRenderer> m_sceneRenderer;
        std::unique_ptr<Ui::AppContext> m_context;
    };
} // namespace Visualizer::Core
