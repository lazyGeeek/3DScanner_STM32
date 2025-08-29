#include "resources/cameras/camera.hpp"

#include <array>
#include <iostream>

#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>

#include <imgui/imgui.h>

namespace Visualizer::Resources::Cameras
{
    Camera::Camera( float width, float height, float fov, float near, float far ) :
        m_width { width },
        m_height { height },
        m_fov { fov },
        m_near { near },
        m_far { far }
    {

    }

    glm::mat4 Camera::getProjectionMatrix() const
    {
        if ( m_projectionMode == EProjectionMode::ePM_Orthographic )
            return glm::ortho( 0.0f, m_width, m_height, 0.0f, m_near, m_far );

        return glm::perspective( m_fov, m_width / m_height, m_near, m_far );
    }

    glm::mat4 Camera::getViewMatrix() const
    {
        glm::vec3 up = glm::quat( m_rotation ) * glm::vec3( 0.0f, 1.0f, 0.0f );
        glm::vec3 forward = glm::quat( m_rotation ) * glm::vec3( 0.0f, 0.0f, -1.0f );

        return glm::lookAt( m_position, m_position + forward, up );
    }

    void Camera::move( const glm::vec3& direction )
    {
        m_position += direction;
    }

    void Camera::rotate( const glm::vec3& angle )
    {
        m_rotation += angle;
    }

    void Camera::UI()
    {
        std::array< float, 4 > temp = { m_position.x, m_position.y, m_position.z, 0.0f };

        ImGui::DragFloat3( "Position##Camera", temp.data() );
        m_position = glm::vec3( temp[ 0 ], temp[ 1 ], temp[ 2 ] );

        temp = { m_rotation.x, m_rotation.y, m_rotation.z, 0.0f };

        ImGui::DragFloat3( "Rotation##Camera", temp.data(), 0.01f );
        m_rotation = glm::vec3( temp[ 0 ], temp[ 1 ], temp[ 2 ] );

        std::array< float, 2 > size = { m_width, m_height };
        ImGui::DragFloat2( "Size##Camera", size.data(), 1.0f, 0.0f, 0.0f, "%.1f" );
        m_width = size[ 0 ];
        m_height = size[ 1 ];

        ImGui::InputFloat( "FOV##Camera", &m_fov, 1.0f, 10.0f, "%.1f" );
        ImGui::InputFloat( "Near##Camera", &m_near, 1.0f, 10.0f, "%.1f" );
        ImGui::InputFloat( "Far##Camera", &m_far, 1.0f, 10.0f, "%.1f" );
    }
}
