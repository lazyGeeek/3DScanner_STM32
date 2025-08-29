#pragma once
#ifndef VISUALIZER_CORE_OPEN_GL_RENDERER_HPP_
#define VISUALIZER_CORE_OPEN_GL_RENDERER_HPP_

#include <string>

namespace Visualizer::Core::OpenGL
{
    class Renderer
    {
    public:
        Renderer();
        ~Renderer() { }

        Renderer( const Renderer& other )             = delete;
        Renderer( Renderer&& other )                  = delete;
        Renderer& operator=( const Renderer& other )  = delete;
        Renderer& operator=( const Renderer&& other ) = delete;

        void prepareFrame() const;

        void setViewPort( uint32_t x, uint32_t y, uint32_t width, uint32_t height );
    };
}

#endif // VISUALIZER_CORE_OPEN_GL_RENDERER_HPP_