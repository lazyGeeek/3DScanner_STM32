#pragma once
#ifndef VISUALIZER_UI_UI_MANAGER_HPP_
#define VISUALIZER_UI_UI_MANAGER_HPP_

#include "core/eventing/event.hpp"

#include <filesystem>
#include <memory>
#include <string>

namespace Visualizer::Window { class SDL2; }

namespace Visualizer::UI
{
    class UIManager
    {
    public:
        UIManager( const std::filesystem::path& projectPath, 
                   const std::string& glslVersion = "#version 330" );
        virtual ~UIManager();

        UIManager( const UIManager& other )             = delete;
        UIManager( UIManager&& other )                  = delete;
        UIManager& operator=( const UIManager& other )  = delete;
        UIManager& operator=( const UIManager&& other ) = delete;

        void newFrame();
        void render();

    private:
        std::shared_ptr< Window::SDL2 > m_window = nullptr;
        std::string m_configPath = "";

        Core::Eventing::ListenerID m_inputEvnetID = 0;
    };
}

#endif // VISUALIZER_UI_UI_MANAGER_HPP_
