#pragma once
#ifndef VISUALIZER_RESOURCES_GEOMETRY_VERTEX_HPP_
#define VISUALIZER_RESOURCES_GEOMETRY_VERTEX_HPP_

#include <array>

namespace Visualizer::Resources::Geometry
{
    struct Vertex
    {
        std::array< float, 3 > Position;
        // std::array< float, 2 > TexCoords;
        // std::array< float, 3 > Normals;
        // std::array< float, 3 > Tangent;
        // std::array< float, 3 > Bitangent;
    };
}

#endif // VISUALIZER_RESOURCES_GEOMETRY_VERTEX_HPP_