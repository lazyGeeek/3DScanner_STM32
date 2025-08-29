#include "core/engine.hpp"
#include "core/open_gl/driver.hpp"
#include "core/open_gl/view_panel.hpp"
#include "core/services/service_locator.hpp"
#include "core/utils/clock.hpp"
#include "peripherals/scanner.hpp"
#include "ui/ui_manager.hpp"
#include "window/sdl2.hpp"

#include <iostream>
#include <stdexcept>

namespace Visualizer::Core
{
    std::filesystem::path Engine::m_currentPath = "";

    Engine::Engine( const std::filesystem::path& currentPath )
    {
        m_currentPath = currentPath;

        m_clock = std::make_unique< Utils::Clock >();

        Window::Settings::SDL2Settings settings;
        settings.Name               = "Visualizer";
        settings.Size               = { 1280, 720 };
        settings.MajorVersionOpenGL = 3;
        settings.MinorVersionOpenGL = 3; 
        settings.Samples            = 4;
        settings.DoubleBuffer       = 1;
        settings.DepthSize          = 24;

        settings.Flags = Window::Settings::ESDL2WindowFlags::eSDL2WF_OpenGL    |
                         Window::Settings::ESDL2WindowFlags::eSDL2WF_Resizable |
                         Window::Settings::ESDL2WindowFlags::eSDL2WF_Shown;

        std::shared_ptr< Window::SDL2 > window = Services::ServiceLocator::provide< Window::SDL2 >( settings );
        Services::ServiceLocator::provide< Peripherals::Scanner >( currentPath );

        m_driver = std::make_unique< OpenGL::Driver >();
        m_uiManager = std::make_unique< UI::UIManager >( currentPath );
        m_viewPanel = std::make_unique< OpenGL::ViewPanel >();
    }

    Engine::~Engine()
    {
        Services::ServiceLocator::unregisterService< Peripherals::Scanner >();
        Services::ServiceLocator::get< Window::SDL2 >()->closeEvent -= m_closeWindowEvent;
        Services::ServiceLocator::unregisterService< Window::SDL2 >();

        if ( m_uiManager )
            m_uiManager = nullptr;

        if ( m_viewPanel )
            m_viewPanel = nullptr;

        if ( m_driver )
            m_driver = nullptr;

        if ( m_clock )
            m_clock = nullptr;
    }

    void Engine::run()
    {
        while ( true )
        {
            std::shared_ptr< Window::SDL2 > window = Services::ServiceLocator::get< Window::SDL2 >();
            std::shared_ptr< Peripherals::Scanner > scanner = Services::ServiceLocator::get< Peripherals::Scanner >();

            if ( !window ) return;

            m_clock->update();
            window->pollEvents();
            
            if ( window->shouldClose() )
                break;

            m_uiManager->newFrame();
            m_viewPanel->draw( m_clock->getDeltaTime() );

            if ( scanner )
                scanner->draw( m_clock->getDeltaTime() );
            
            m_uiManager->render();
            window->swapBuffers();
        }
    }
}
