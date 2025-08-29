#include "resources/buffers/index_buffer.hpp"

#include <GL/glew.h>

namespace Visualizer::Resources::Buffers
{
    Buffers::IndexBuffer::IndexBuffer( unsigned* data, size_t elements )
    {
        glGenBuffers( 1, &m_bufferId);
        glBindBuffer( GL_ELEMENT_ARRAY_BUFFER, m_bufferId );
        glBufferData( GL_ELEMENT_ARRAY_BUFFER, elements * sizeof( unsigned ), data, GL_STATIC_DRAW );
    }

    Buffers::IndexBuffer::~IndexBuffer()
    {
        glDeleteBuffers( 1, &m_bufferId );
    }

    void Buffers::IndexBuffer::bind()
    {
        glBindBuffer( GL_ELEMENT_ARRAY_BUFFER, m_bufferId );
    }

    void Buffers::IndexBuffer::unbind()
    {
        glBindBuffer( GL_ELEMENT_ARRAY_BUFFER, 0 );
    }

    uint32_t Buffers::IndexBuffer::getId()
    {
        return m_bufferId;
    }
}
