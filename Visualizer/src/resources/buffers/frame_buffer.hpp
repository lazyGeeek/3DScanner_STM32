#pragma once
#ifndef VISUALIZER_RESOURCES_BUFFER_FRAME_BUFFER_HPP_
#define VISUALIZER_RESOURCES_BUFFER_FRAME_BUFFER_HPP_

#include <stdint.h>

namespace Visualizer::Resources::Buffers
{
    class FrameBuffer
    {
    public:
        FrameBuffer( uint16_t width = 0, uint16_t height = 0 );
        ~FrameBuffer();

        FrameBuffer( const FrameBuffer& other )             = delete;
        FrameBuffer( FrameBuffer&& other )                  = delete;
        FrameBuffer& operator=( const FrameBuffer& other )  = delete;
        FrameBuffer& operator=( const FrameBuffer&& other ) = delete;

        void bind();
        void unbind();

        void resize( uint16_t width, uint16_t height );

        uint32_t getRenderTextureID() const;

    private:
        uint32_t m_bufferID             = 0;
        uint32_t m_renderTextureID      = 0;
        uint32_t m_depthStencilBufferID = 0;
    };
}

#endif // VISUALIZER_RESOURCES_BUFFER_FRAME_BUFFER_HPP_
