#pragma once
#ifndef VISUALIZER_CORE_ENGINE_HPP_
#define VISUALIZER_CORE_ENGINE_HPP_

#include <filesystem>
#include <memory>

#include "core/eventing/event.hpp"

namespace Visualizer::Core::OpenGL { class Driver; class Renderer; class ViewPanel; }
namespace Visualizer::Core::Utils { class Clock; }
namespace Visualizer::UI { class UIManager; }
namespace Visualizer::Window { class SDL2; }

namespace Visualizer::Core
{
    class Engine
    {
    public:
        Engine( const std::filesystem::path& currentPath );
        ~Engine();

        Engine( const Engine& other )             = delete;
        Engine( Engine&& other )                  = delete;
        Engine& operator=( const Engine& other )  = delete;
        Engine& operator=( const Engine&& other ) = delete;

        static std::filesystem::path GetCurrentPath() { return m_currentPath; }

        void run();

    private:

        std::unique_ptr< Utils::Clock > m_clock = nullptr;
        std::unique_ptr< OpenGL::Driver > m_driver = nullptr;
        std::unique_ptr< UI::UIManager > m_uiManager = nullptr;
        std::unique_ptr< OpenGL::ViewPanel > m_viewPanel = nullptr;
        static std::filesystem::path m_currentPath;

        Core::Eventing::ListenerID m_closeWindowEvent;
    };
}

#endif // VISUALIZER_CORE_ENGINE_HPP_