#pragma once
#ifndef VISUALIZER_RESOURCES_SHADERS_SHADER_TYPE_HPP_
#define VISUALIZER_RESOURCES_SHADERS_SHADER_TYPE_HPP_

#include <GL/glew.h>

namespace Visualizer::Resources::Shaders
{
    enum class EShaderType
    {
        eST_Vertex   = GL_VERTEX_SHADER,
        eST_Fragment = GL_FRAGMENT_SHADER,
        eST_Geometry = GL_GEOMETRY_SHADER
    };
}

#endif // VISUALIZER_RESOURCES_SHADERS_SHADER_TYPE_HPP_
