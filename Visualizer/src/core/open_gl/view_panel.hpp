#pragma once
#ifndef VISUALIZER_CORE_OPEN_GL_VIEW_PANEL_HPP_
#define VISUALIZER_CORE_OPEN_GL_VIEW_PANEL_HPP_

#include <stdint.h>
#include <memory>

#include "core/open_gl/renderer.hpp"
#include "resources/buffers/frame_buffer.hpp"

#include <glm/glm.hpp>

#include <imgui/imgui.h>

namespace Visualizer::Resources::Levels { class BaseScene; }

namespace Visualizer::Core::OpenGL
{
    class ViewPanel
    {
    public:
        ViewPanel();
        virtual ~ViewPanel();

        ViewPanel( const ViewPanel& other )             = delete;
        ViewPanel( ViewPanel&& other )                  = delete;
        ViewPanel& operator=( const ViewPanel& other )  = delete;
        ViewPanel& operator=( const ViewPanel&& other ) = delete;

        void draw( float dt );

        glm::vec2 getSize() const;

    private:
        union TextureID
        {
            uint32_t Id;
            ImTextureID raw;
        };

        TextureID m_textureID;

        Resources::Buffers::FrameBuffer m_fbo;

        std::unique_ptr< OpenGL::Renderer > m_renderer = nullptr;
        std::unique_ptr< Resources::Levels::BaseScene > m_scene = nullptr;
    };
}

#endif // VISUALIZER_CORE_OPEN_GL_VIEW_PANEL_HPP_
