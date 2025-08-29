#include "resources/buffers/vertex_array.hpp"

#include <GL/glew.h>

namespace Visualizer::Resources::Buffers
{
    VertexArray::VertexArray()
    {
        glGenVertexArrays( 1, &m_bufferId );
        glBindVertexArray( m_bufferId );
    }

    VertexArray::~VertexArray()
    {
        glDeleteVertexArrays( 1, &m_bufferId );
    }

    void VertexArray::bind()
    {
        glBindVertexArray( m_bufferId );
    }

    void VertexArray::unbind()
    {
        glBindVertexArray( 0 );
    }

    GLuint VertexArray::getId()
    {
        return m_bufferId;
    }
}
