#pragma once
#ifndef VISUALIZER_RESOUCES_BUFFER_VERTEX_BUFFER_HPP_
#define VISUALIZER_RESOUCES_BUFFER_VERTEX_BUFFER_HPP_

#include <vector>

namespace Visualizer::Resources::Buffers
{
    template < typename T >
    class VertexBuffer
    {
    public:
        VertexBuffer( T* vertices, size_t size );
        VertexBuffer( std::vector< T >& vertices );

        ~VertexBuffer();

        void bind();
        void unbind();

        void addVertices( std::vector< T >& vertices );

        uint32_t getId();

    private:
        uint32_t m_bufferId = 0;
    };    
}

#include "resources/buffers/vertex_buffer.inl"

#endif // VISUALIZER_RESOUCES_BUFFER_VERTEX_BUFFER_HPP_
