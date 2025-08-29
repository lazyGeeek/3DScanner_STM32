#include "ui/ui_manager.hpp"

#include "core/services/service_locator.hpp"
#include "window/sdl2.hpp"

#include <imgui/imgui.h>
#include <imgui/backends/imgui_impl_opengl3.h>
#include <imgui/backends/imgui_impl_sdl2.h>

namespace Visualizer::UI
{
    UIManager::UIManager( const std::filesystem::path& projectPath,
                          const std::string& glslVersion )
    {
        if ( !std::filesystem::exists( projectPath / "Config" ) )
            std::filesystem::create_directory( projectPath / "Config" );

        m_configPath = ( projectPath / "Config/imgui.ini" ).string();
        ImGui::CreateContext();
        
        ImGuiIO& io = ImGui::GetIO(); (void)io;
        io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard | ImGuiConfigFlags_DockingEnable;
        io.ConfigWindowsMoveFromTitleBarOnly = true;
        io.IniFilename = m_configPath.c_str(); 
        m_window = Core::Services::ServiceLocator::get< Window::SDL2 >();

        ImGui_ImplSDL2_InitForOpenGL( m_window->getWindow(), m_window->getContext() );
        ImGui_ImplOpenGL3_Init( glslVersion.c_str() );
    }

    UIManager::~UIManager()
    {   
        ImGui_ImplOpenGL3_Shutdown();
        ImGui_ImplSDL2_Shutdown();
        ImGui::DestroyContext();
    }

    void UIManager::newFrame()
    {
        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplSDL2_NewFrame();
        ImGui::NewFrame();

        ImGuiViewport* viewport = ImGui::GetMainViewport();
        ImGui::SetNextWindowPos( viewport->Pos );
        ImGui::SetNextWindowSize( viewport->Size );
        ImGui::SetNextWindowViewport( viewport->ID );
        ImGui::PushStyleVar( ImGuiStyleVar_WindowRounding, 0.0f );
        ImGui::PushStyleVar( ImGuiStyleVar_WindowBorderSize, 0.0f );
        ImGui::PushStyleVar( ImGuiStyleVar_WindowPadding, ImVec2( 0.0f, 0.0f ) );

        ImGui::Begin( "##dockspace", nullptr, ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoCollapse |
            ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove |
            ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_MenuBar |
            ImGuiWindowFlags_NoDocking );
            
        ImGuiID dockspace_id = ImGui::GetID( "MyDockspace" );
        ImGui::DockSpace( dockspace_id, ImVec2( 0.0f, 0.0f ), ImGuiDockNodeFlags_PassthruCentralNode );
        ImGui::SetWindowPos( { 0.0f, 0.0f } );
        ImVec2 displaySize = ImGui::GetIO().DisplaySize;
        ImGui::SetWindowSize( { static_cast< float >( displaySize.x ), static_cast< float >( displaySize.y ) } );
        ImGui::End();

        ImGui::PopStyleVar( 3 );
    }

    void UIManager::render()
    {
        ImGui::Render();
        ImGui_ImplOpenGL3_RenderDrawData( ImGui::GetDrawData() );
    }
}
