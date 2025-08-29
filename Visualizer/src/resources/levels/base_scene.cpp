#include "base_scene.hpp"

#include "core/engine.hpp"
#include "core/open_gl/view_panel.hpp"
#include "core/services/service_locator.hpp"
#include "peripherals/scanner.hpp"
#include "resources/buffers/vertex_array.hpp"
#include "resources/buffers/vertex_buffer.hpp"
#include "resources/cameras/camera.hpp"
#include "resources/cameras/camera_movement.hpp"
#include "resources/geometry/vertex.hpp"
#include "resources/shaders/shader.hpp"
#include "window/sdl2.hpp"

#include <GL/glew.h>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>

#include <array>
#include <cmath>
#include <iostream>
#include <string>

namespace Visualizer::Resources::Levels
{
    std::vector< Geometry::Vertex > vertices =
    {
        Geometry::Vertex { -0.5f, -0.5f, -0.5f },
        Geometry::Vertex {  0.5f, -0.5f, -0.5f },
        Geometry::Vertex {  0.5f,  0.5f, -0.5f },
        Geometry::Vertex {  0.5f,  0.5f, -0.5f },
        Geometry::Vertex { -0.5f,  0.5f, -0.5f },
        Geometry::Vertex { -0.5f, -0.5f, -0.5f },

        Geometry::Vertex { -0.5f, -0.5f,  0.5f },
        Geometry::Vertex {  0.5f, -0.5f,  0.5f },
        Geometry::Vertex {  0.5f,  0.5f,  0.5f },
        Geometry::Vertex {  0.5f,  0.5f,  0.5f },
        Geometry::Vertex { -0.5f,  0.5f,  0.5f },
        Geometry::Vertex { -0.5f, -0.5f,  0.5f },

        Geometry::Vertex { -0.5f,  0.5f,  0.5f },
        Geometry::Vertex { -0.5f,  0.5f, -0.5f },
        Geometry::Vertex { -0.5f, -0.5f, -0.5f },
        Geometry::Vertex { -0.5f, -0.5f, -0.5f },
        Geometry::Vertex { -0.5f, -0.5f,  0.5f },
        Geometry::Vertex { -0.5f,  0.5f,  0.5f },

        Geometry::Vertex {  0.5f,  0.5f,  0.5f },
        Geometry::Vertex {  0.5f,  0.5f, -0.5f },
        Geometry::Vertex {  0.5f, -0.5f, -0.5f },
        Geometry::Vertex {  0.5f, -0.5f, -0.5f },
        Geometry::Vertex {  0.5f, -0.5f,  0.5f },
        Geometry::Vertex {  0.5f,  0.5f,  0.5f },

        Geometry::Vertex { -0.5f, -0.5f, -0.5f },
        Geometry::Vertex {  0.5f, -0.5f, -0.5f },
        Geometry::Vertex {  0.5f, -0.5f,  0.5f },
        Geometry::Vertex {  0.5f, -0.5f,  0.5f },
        Geometry::Vertex { -0.5f, -0.5f,  0.5f },
        Geometry::Vertex { -0.5f, -0.5f, -0.5f },

        Geometry::Vertex { -0.5f,  0.5f, -0.5f },
        Geometry::Vertex {  0.5f,  0.5f, -0.5f },
        Geometry::Vertex {  0.5f,  0.5f,  0.5f },
        Geometry::Vertex {  0.5f,  0.5f,  0.5f },
        Geometry::Vertex { -0.5f,  0.5f,  0.5f },
        Geometry::Vertex { -0.5f,  0.5f, -0.5f }
    };

    std::vector< Geometry::Vertex > dataVertices = 
    {
        Geometry::Vertex { 2.0f, 2.0f, 2.0f }
    };

    BaseScene::BaseScene()
    {
        std::shared_ptr< Window::SDL2 > window = Core::Services::ServiceLocator::get< Window::SDL2 >();

        glm::i32vec2 size = window->getWindowSize();
        m_camera = std::make_unique< Cameras::Camera >( static_cast< float >( size.x ), static_cast< float >( size.y ) );
        m_camera->setPosition( glm::vec3( 0.0f, 0.0f, 3.0f ) );
        m_camera->setRotation( glm::vec3( 0.0f, 0.0f, 0.0f ) );
        
        m_cameraMovement = std::make_unique< Cameras::CameraMovement >( *m_camera.get() );
        m_cameraMovement->setMouseSensitivity( 5.0f );
        m_cameraMovement->setCameraMoveSpeed( 5.0f );

        Resources::Shaders::ShaderLocation location;
        std::filesystem::path path = Core::Engine::GetCurrentPath();
        location.VertexShaderPath = path / "shaders/base_vertex.glsl";
        location.FragmentShaderPath = path / "shaders/base_fragment.glsl";
        m_baseShader = std::make_unique< Resources::Shaders::Shader >( location );
        
        std::vector< float > vertexData;

        for ( const auto& vertex : vertices )
        {
            vertexData.push_back( vertex.Position[ 0 ] );
            vertexData.push_back( vertex.Position[ 1 ] );
            vertexData.push_back( vertex.Position[ 2 ] );
        }

        m_cubeVao = std::make_unique< Resources::Buffers::VertexArray >();
        m_cubeVbo = std::make_unique< Resources::Buffers::VertexBuffer< float > >( vertexData );

        uint64_t vertexSize = sizeof( Geometry::Vertex );
        m_cubeVao->bindAttribute( 0, *m_cubeVbo, Buffers::EType::eT_Float, 3, vertexSize, offsetof( Geometry::Vertex, Position ) );
        m_cubeVao->unbind();

        vertexData.clear();

        for ( const auto& vertex : dataVertices )
        {
            vertexData.push_back( vertex.Position[ 0 ] );
            vertexData.push_back( vertex.Position[ 1 ] );
            vertexData.push_back( vertex.Position[ 2 ] );
        }

        m_dataVao = std::make_unique< Resources::Buffers::VertexArray >();
        m_dataVbo = std::make_unique< Resources::Buffers::VertexBuffer< float > >( vertexData );

        m_dataVao->bindAttribute( 0, *m_dataVbo, Buffers::EType::eT_Float, 3, vertexSize, offsetof( Geometry::Vertex, Position ) );
        m_dataVao->unbind();

        std::shared_ptr< Peripherals::Scanner > scanner = Core::Services::ServiceLocator::get< Peripherals::Scanner >();
        
        m_newScannerDataListener = scanner->newDataEvent += [ this ]( Peripherals::Rotation rotation )
        {
            m_cubeRotation = glm::vec3( rotation.Roll, rotation.Yaw, -rotation.Pitch );
        };

        m_cubePosition = glm::vec3( 0.0f, 0.0f, -3.0f );

        glPointSize( m_pointSize );
    }

    BaseScene::~BaseScene()
    {
        std::shared_ptr< Peripherals::Scanner > scanner = Core::Services::ServiceLocator::get< Peripherals::Scanner >();
        scanner->newDataEvent -= m_newScannerDataListener;

        if ( m_cubeVao ) m_cubeVao = nullptr;
        if ( m_cubeVbo ) m_cubeVbo = nullptr;

        if ( m_baseShader )
            m_baseShader = nullptr;
    }

    void BaseScene::draw( float dt, const Core::OpenGL::ViewPanel* viewPanel )// const
    {
        if ( !viewPanel ) return;

        int windowFlags = ImGuiWindowFlags_HorizontalScrollbar;

        if ( ImGui::Begin( "Base Scene", nullptr, windowFlags ) )
        {
            ImGui::SeparatorText( "Cube" );

            std::array< float, 4 > temp = { m_cubePosition.x, m_cubePosition.y, m_cubePosition.z, 0.0f };

            ImGui::DragFloat3( "Position##Cube", temp.data() );
            m_cubePosition = glm::vec3( temp[ 0 ], temp[ 1 ], temp[ 2 ] );

            temp = { m_cubeRotation.x, m_cubeRotation.y, m_cubeRotation.z, 0.0f };

            ImGui::DragFloat3( "Rotation##Cube", temp.data() );
            m_cubeRotation = glm::vec3( temp[ 0 ],  temp[ 1 ], temp[ 2 ] );

            temp = { m_cubeScale.x, m_cubeScale.y, m_cubeScale.z, 0.0f };

            ImGui::DragFloat3( "Scale##Cube", temp.data() );
            m_cubeScale = glm::vec3( temp[ 0 ], temp[ 1 ], temp[ 2 ] );

            ImGui::SeparatorText( "Data" );

            int size = m_pointSize;
            if ( ImGui::InputInt( "PointSize##Data", &size ) )
            {
                if ( size > 0 )
                {
                    m_pointSize = size;
                    glPointSize( m_pointSize );
                }
            }

            ImGui::Text( "Data size: %zu", dataVertices.size() );

            ImGui::SeparatorText( "Camera" );

            m_camera->UI();
            
            ImGui::SeparatorText( "Camera Movement" );

            m_cameraMovement->UI();

            ImGui::End();
        }

        if ( ImGui::IsWindowFocused() )
            m_cameraMovement->handleInput( dt );
        
        if ( !m_baseShader ) return;
    
        m_baseShader->bind();

        m_camera->setSize( viewPanel->getSize() );

        m_baseShader->setMat4( "projection", m_camera->getProjectionMatrix() );
        m_baseShader->setMat4( "view", m_camera->getViewMatrix() );

        glm::mat4 model = glm::mat4( 1.0f );

        glm::vec3 rotation = glm::radians( m_cubeRotation );
        
        model = glm::translate( model, m_cubePosition );
        model *= glm::mat4_cast( glm::quat( rotation ) );
        model = glm::scale( model, m_cubeScale );

        m_baseShader->setMat4( "model", model );

        m_cubeVao->bind();
        glDrawArrays( GL_LINE_STRIP, 0, vertices.size() );
        m_cubeVao->unbind();

        model = glm::mat4( 1.0f );

        m_baseShader->setMat4( "model", model );

        m_dataVao->bind();
        glDrawArrays( GL_POINTS, 0, dataVertices.size() );
        m_dataVao->unbind();

        m_baseShader->unbind();
    }
}
