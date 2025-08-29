#pragma once
#ifndef VISUALIZER_RESOURCES_SHADERS_SHADER_HPP_
#define VISUALIZER_RESOURCES_SHADERS_SHADER_HPP_

#include <filesystem>
#include <optional>

#include <glm/glm.hpp>

namespace Visualizer::Resources::Shaders
{
    struct ShaderLocation
    {
        std::filesystem::path VertexShaderPath;
        std::filesystem::path FragmentShaderPath;
        std::optional<std::filesystem::path> GeometryPath;
    };

    class Shader
    {
    public:
        Shader( ShaderLocation location );
        ~Shader();

        Shader( const Shader& other )             = delete;
        Shader( Shader&& other )                  = delete;
        Shader& operator=( const Shader& other )  = delete;
        Shader& operator=( const Shader&& other ) = delete;

        void bind() const;
        void unbind() const;

        void setBool( const std::string& name, bool value ) const;
        void setInt( const std::string& name, int value ) const;
        void setFloat( const std::string& name, float value ) const;
        void setVec2( const std::string& name, const glm::vec2& value ) const;
        void setVec2( const std::string& name, float x, float y ) const;
        void setVec3( const std::string& name, const glm::vec3& value ) const;
        void setVec3( const std::string& name, float x, float y, float z ) const;
        void setVec4( const std::string& name, const glm::vec4& value ) const;
        void setVec4( const std::string& name, float x, float y, float z, float w ) const;
        void setMat2( const std::string& name, const glm::mat2& mat ) const;
        void setMat3( const std::string& name, const glm::mat3& mat ) const;
        void setMat4( const std::string& name, const glm::mat4& mat ) const;

        const uint32_t Id;

    private:
        ShaderLocation m_shaderLocation;
    };
}

#endif // VISUALIZER_RESOURCES_SHADERS_SHADER_HPP_
