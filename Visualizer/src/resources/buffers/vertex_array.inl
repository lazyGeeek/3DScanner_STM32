#pragma once
#ifndef VISUALIZER_RESOUCES_BUFFER_VERTEX_ARRAY_INL_
#define VISUALIZER_RESOUCES_BUFFER_VERTEX_ARRAY_INL_

#include "resources/buffers/vertex_array.hpp"

namespace Visualizer::Resources::Buffers
{
    template < typename T >
    inline void VertexArray::bindAttribute( uint32_t attribute, VertexBuffer< T >& vertexBuffer,
                                            EType type, uint64_t count,
                                            uint64_t stride, intptr_t offset )
    {
        bind();
        vertexBuffer.bind();
        glEnableVertexAttribArray( attribute );
        glVertexAttribPointer( static_cast< GLuint >( attribute ),
                               static_cast< GLint >( count ),
                               static_cast< GLenum >( type ), GL_FALSE,
                               static_cast< GLsizei >( stride ),
                               reinterpret_cast< const GLvoid* >( offset ) );
    }
}

#endif // VISUALIZER_RESOUCES_BUFFER_VERTEX_ARRAY_INL_
