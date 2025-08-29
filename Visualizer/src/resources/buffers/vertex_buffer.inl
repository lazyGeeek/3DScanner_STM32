#pragma once
#ifndef VISUALIZER_RESOUCES_BUFFER_VERTEX_BUFFER_INL_
#define VISUALIZER_RESOUCES_BUFFER_VERTEX_BUFFER_INL_

#include "resources/buffers/vertex_buffer.hpp"

#include <GL/glew.h>

namespace Visualizer::Resources::Buffers
{
    template < typename T >
    inline VertexBuffer< T >::VertexBuffer( T* vertices, size_t size )
    {
        glGenBuffers( 1, &m_bufferId );
        glBindBuffer( GL_ARRAY_BUFFER, m_bufferId );
        glBufferData( GL_ARRAY_BUFFER, size * sizeof( T ), vertices, GL_STATIC_DRAW );
    }

    template< typename T >
    inline VertexBuffer< T >::VertexBuffer( std::vector< T >& vertices ) :
        VertexBuffer( vertices.data(), vertices.size() ) { }

    template< typename T >
    inline VertexBuffer< T >::~VertexBuffer()
    {
        glDeleteBuffers( 1, &m_bufferId );
    }

    template < typename T >
    inline void VertexBuffer< T >::bind()
    {
        glBindBuffer( GL_ARRAY_BUFFER, m_bufferId );
    }

    template < typename T >
    inline void VertexBuffer< T >::unbind()
    {
        glBindBuffer( GL_ARRAY_BUFFER, 0 );
    }

    template < typename T >
    void VertexBuffer< T >::addVertices( std::vector< T >& vertices )
    {
        glBindBuffer( GL_ARRAY_BUFFER, m_bufferId );
        glBufferSubData( GL_ARRAY_BUFFER, 0, vertices.size() * sizeof( T ), vertices.data() );
    }

    template < typename T >
    inline uint32_t VertexBuffer< T >::getId()
    {
        return m_bufferId;
    }
}

#endif // VISUALIZER_RESOUCES_BUFFER_VERTEX_BUFFER_INL_
