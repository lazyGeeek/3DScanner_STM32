#include "shader_reader.hpp"

#include <iostream>
#include <fstream>
#include <sstream>

namespace Parsers = Visualizer::Core::Parsers;
namespace Shaders = Visualizer::Resources::Shaders;

namespace Visualizer::Core::Parsers
{
    uint32_t ShaderReader::readShader( Shaders::ShaderLocation location )
    {
        const uint32_t newShader = glCreateProgram();

        const uint32_t vs = compileShader( location.VertexShaderPath, Shaders::EShaderType::eST_Vertex );
        const uint32_t fs = compileShader( location.FragmentShaderPath, Shaders::EShaderType::eST_Fragment );

        bool hasGeometryShader = location.GeometryPath.has_value();
        uint32_t gs = 0;
        if ( hasGeometryShader )
            gs = compileShader( location.GeometryPath.value(), Shaders::EShaderType::eST_Geometry );

        if ( vs == 0 || fs == 0 )
        {
            std::cout << "ERROR: Shaders are 0" << std::endl; 
            throw std::runtime_error( "Shaders are 0" );
        }

        glAttachShader( newShader, vs );
        glAttachShader( newShader, fs );
        
        if ( hasGeometryShader )
            glAttachShader( newShader, gs );
        
        glLinkProgram( newShader );

        GLint linkStatus;
        glGetProgramiv( newShader, GL_LINK_STATUS, &linkStatus );

        if ( linkStatus == GL_FALSE )
            raiseProgramError( newShader );

        glValidateProgram( newShader );
        glDeleteShader( vs );
        glDeleteShader( fs );

        if ( hasGeometryShader )
            glDeleteShader( gs );

        return newShader;
    }

    uint32_t ShaderReader::compileShader( std::filesystem::path path, Shaders::EShaderType type )
    {
        const uint32_t id = glCreateShader( static_cast< int >( type ) );

        std::ifstream file;
        file.exceptions( std::ifstream::failbit | std::ifstream::badbit );
        file.open( path.string() );

        std::stringstream stream;
        stream << file.rdbuf();
        file.close();
        std::string code = stream.str();
        const char* tmp = code.c_str();
        glShaderSource( id, 1, &tmp, nullptr );
        glCompileShader( id );

        GLint compileStatus;
        glGetShaderiv( id, GL_COMPILE_STATUS, &compileStatus );

        if ( compileStatus == GL_FALSE )
            raiseShaderError( id, type );

        return id;
    }

    void ShaderReader::raiseProgramError( uint32_t id )
    {
        GLint maxLength;
        glGetProgramiv( id, GL_INFO_LOG_LENGTH, &maxLength );

        std::string errorLog( maxLength, ' ' );
        glGetProgramInfoLog( id, maxLength, &maxLength, errorLog.data() );

        glDeleteProgram( id );

        std::cout << errorLog << std::endl;
        throw std::runtime_error( errorLog );
    }

    void ShaderReader::raiseShaderError( uint32_t id, Shaders::EShaderType type )
    {
        GLint maxLength;
        glGetShaderiv( id, GL_INFO_LOG_LENGTH, &maxLength );

        std::string errorLog( maxLength, ' ' );
        glGetShaderInfoLog( id, maxLength, &maxLength, errorLog.data() );

        std::string shaderTypeString = "VERTEX SHADER";

        if ( type == Shaders::EShaderType::eST_Fragment )
            shaderTypeString = "FRAGMENT SHADER";
        else if ( type == Shaders::EShaderType::eST_Geometry )
            shaderTypeString = "GEOMETRY SHADER";

        std::string errorHeader = "[" + shaderTypeString + "] \"" + errorLog + "\"";

        glDeleteShader( id );

        std::cout << errorHeader << std::endl;
        throw std::runtime_error( errorHeader );
    }
}
