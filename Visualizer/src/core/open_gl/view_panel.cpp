#include "core/open_gl/view_panel.hpp"

#include <iostream>

#include "resources/levels/base_scene.hpp"

namespace Visualizer::Core::OpenGL
{
    ViewPanel::ViewPanel()
    {
        m_textureID = { m_fbo.getRenderTextureID() };
        
        m_renderer = std::make_unique< OpenGL::Renderer >();
        m_scene = std::make_unique< Resources::Levels::BaseScene >();
    }

    ViewPanel::~ViewPanel()
    {
        if ( m_scene )
            m_scene = nullptr;

        if ( m_renderer )
            m_renderer = nullptr;
    }

    void ViewPanel::draw( float dt )
    {
        int windowFlags = ImGuiWindowFlags_HorizontalScrollbar;

        ImGui::PushStyleVar( ImGuiStyleVar_WindowPadding, ImVec2( 0, 0 ) );

        if ( ImGui::Begin( "ViewPanel", nullptr, windowFlags ) )
        {
            ImVec2 size = ImGui::GetContentRegionAvail();
            m_fbo.resize( size.x, size.y );
            m_fbo.bind();
            
            m_renderer->prepareFrame();
            m_renderer->setViewPort( 0, 0, size.x, size.y );
            m_scene->draw( dt, this );
            
            ImGui::Image( m_textureID.raw, size, ImVec2( 0.f, 1.f ), ImVec2( 1.f, 0.f ) );
            
            m_fbo.unbind();

            ImGui::End();
        }

        ImGui::PopStyleVar();
    }

    glm::vec2 ViewPanel::getSize() const
    {
        ImVec2 size = ImGui::GetContentRegionAvail();
        return glm::vec2( size.x, size.y );
    }
}
