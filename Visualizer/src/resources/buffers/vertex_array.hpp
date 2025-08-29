#pragma once
#ifndef VISUALIZER_RESOUCES_BUFFER_VERTEX_ARRAY_HPP_
#define VISUALIZER_RESOUCES_BUFFER_VERTEX_ARRAY_HPP_

#include "vertex_buffer.hpp"

namespace Visualizer::Resources::Buffers
{
    enum class EType
    {
        eT_Byte          = 0x1400,
        eT_UnsignedByte  = 0x1401,
        eT_Short         = 0x1402,
        eT_UnsignedShort = 0x1403,
        eT_Int           = 0x1404,
        eT_UnsignedInt   = 0x1405,
        eT_Float         = 0x1406,
        eT_Double        = 0x140A
    };

    class VertexArray
    {
    public:
        VertexArray();
        ~VertexArray();

        template< typename T >
        void bindAttribute( uint32_t attribute,
                            VertexBuffer< T >& vertexBuffer,
                            EType type, uint64_t count,
                            uint64_t stride, intptr_t offset );

        void bind();
        void unbind();

        uint32_t getId();

    private:
        uint32_t m_bufferId = 0;
    };    
}

#include "resources/buffers/vertex_array.inl"

#endif // VISUALIZER_RESOUCES_BUFFER_VERTEX_ARRAY_HPP_
