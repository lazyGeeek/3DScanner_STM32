#include "core/open_gl/renderer.hpp"

#include <GL/glew.h>

namespace Visualizer::Core::OpenGL
{
    Renderer::Renderer()
    {
        glEnable( GL_DEPTH_TEST );
        glDepthFunc( GL_LESS );
    }

    void Renderer::prepareFrame() const
    {
        glClearColor( 0.0f, 0.2f, 0.4f, 1.0f );
        glClear( GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT );
    }

    void Renderer::setViewPort( uint32_t x, uint32_t y, uint32_t width, uint32_t height )
    {
        glViewport( x, y, width, height );
    }
}
