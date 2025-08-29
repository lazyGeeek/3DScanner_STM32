#include "resources/buffers/frame_buffer.hpp"

#include <GL/glew.h>

namespace Visualizer::Resources::Buffers
{
    FrameBuffer::FrameBuffer( uint16_t width, uint16_t height )
    {
        glGenFramebuffers( 1, &m_bufferID );
        glGenTextures( 1, &m_renderTextureID );
        glGenRenderbuffers( 1, &m_depthStencilBufferID );

        glBindTexture( GL_TEXTURE_2D, m_renderTextureID );
        glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST );
        glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST );
        glBindTexture( GL_TEXTURE_2D, 0 );

        bind();
        glFramebufferTexture( GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, m_renderTextureID, 0 );
        unbind();

        resize( width, height );
    }

    FrameBuffer::~FrameBuffer()
    {
        glDeleteBuffers( 1, &m_bufferID );
        glDeleteTextures( 1, &m_renderTextureID );
        glDeleteRenderbuffers( 1, &m_depthStencilBufferID );
    }

    void FrameBuffer::bind()
    {
        glBindFramebuffer( GL_FRAMEBUFFER, m_bufferID );
    }

    void FrameBuffer::unbind()
    {
        glBindFramebuffer( GL_FRAMEBUFFER, 0 );
    }

    void FrameBuffer::resize( uint16_t width, uint16_t height )
    {
        glBindTexture( GL_TEXTURE_2D, m_renderTextureID );
        glTexImage2D( GL_TEXTURE_2D, 0, GL_RGB, width, height, 0, GL_RGB, GL_UNSIGNED_BYTE, 0 );
        glBindTexture( GL_TEXTURE_2D, 0 );

        glBindRenderbuffer( GL_RENDERBUFFER, m_depthStencilBufferID );
        glRenderbufferStorage( GL_RENDERBUFFER, GL_DEPTH_STENCIL, width, height );
        glBindRenderbuffer( GL_RENDERBUFFER, 0 );

        bind();
        glFramebufferRenderbuffer( GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, m_depthStencilBufferID );
        glFramebufferRenderbuffer( GL_FRAMEBUFFER, GL_STENCIL_ATTACHMENT, GL_RENDERBUFFER, m_depthStencilBufferID );
        unbind();
    }

    uint32_t FrameBuffer::getRenderTextureID() const
    {
        return m_renderTextureID;
    }
}
