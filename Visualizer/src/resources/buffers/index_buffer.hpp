#pragma once
#ifndef VISUALIZER_RESOURCES_BUFFER_INDEX_BUFFER_HPP_
#define VISUALIZER_RESOURCES_BUFFER_INDEX_BUFFER_HPP_

#include <vector>

namespace Visualizer::Resources::Buffers
{
    class IndexBuffer
    {
    public:
        IndexBuffer( unsigned* data, size_t elements );
        IndexBuffer( std::vector< uint32_t >& data ) : IndexBuffer( data.data(), data.size() ) { }
        ~IndexBuffer();

        IndexBuffer( const IndexBuffer& other )             = delete;
        IndexBuffer( IndexBuffer&& other )                  = delete;
        IndexBuffer& operator=( const IndexBuffer& other )  = delete;
        IndexBuffer& operator=( const IndexBuffer&& other ) = delete;

        void bind();
        void unbind();
        uint32_t getId();

    private:
        uint32_t m_bufferId = 0;
    };
}

#endif // VISUALIZER_RESOURCES_BUFFER_INDEX_BUFFER_HPP_
