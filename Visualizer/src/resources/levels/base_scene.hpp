#pragma once
#ifndef VISUALIZER_RESOURCES_LEVELS_BASE_SCENE_HPP_
#define VISUALIZER_RESOURCES_LEVELS_BASE_SCENE_HPP_

#include <memory>

#include <glm/glm.hpp>

#include "core/eventing/event.hpp"

namespace Visualizer::Resources::Cameras
{
    class Camera;
    class CameraMovement;
}

namespace Visualizer::Resources::Buffers
{
    class VertexArray;
    
    template< typename T >
    class VertexBuffer;
}

namespace Visualizer::Core::OpenGL { class ViewPanel; }
namespace Visualizer::Resources::Shaders { class Shader; }

namespace Visualizer::Resources::Levels
{
    class BaseScene
    {
    public:
        BaseScene();
        ~BaseScene();

        BaseScene( const BaseScene& other )             = delete;
        BaseScene( BaseScene&& other )                  = delete;
        BaseScene& operator=( const BaseScene& other )  = delete;
        BaseScene& operator=( const BaseScene&& other ) = delete;

        void draw( float dt, const Core::OpenGL::ViewPanel* viewPanel );

    private:
        std::unique_ptr< Resources::Shaders::Shader > m_baseShader = nullptr;
        std::unique_ptr< Resources::Buffers::VertexArray > m_cubeVao = nullptr;
        std::unique_ptr< Resources::Buffers::VertexBuffer< float > > m_cubeVbo = nullptr;
        std::unique_ptr< Resources::Buffers::VertexArray > m_dataVao = nullptr;
        std::unique_ptr< Resources::Buffers::VertexBuffer< float > > m_dataVbo = nullptr;

        std::unique_ptr< Resources::Cameras::Camera > m_camera = nullptr;
        std::unique_ptr< Resources::Cameras::CameraMovement > m_cameraMovement = nullptr;

        Core::Eventing::ListenerID m_newScannerDataListener = 0;

        glm::vec3 m_cubePosition = glm::vec3( 0.0f );
        glm::vec3 m_cubeRotation = glm::vec3( 0.0f ); // In Degrees
        glm::vec3 m_cubeScale = glm::vec3( 1.0f );

        size_t m_pointSize = 5;

        // int counter = 0;
    };
}

#endif // VISUALIZER_RESOURCES_LEVELS_BASE_SCENE_HPP_
