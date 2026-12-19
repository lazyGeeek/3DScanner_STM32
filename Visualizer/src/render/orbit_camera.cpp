#include "visualizer/render/orbit_camera.hpp"

#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <cmath>

namespace Visualizer::Render
{
    namespace
    {
        constexpr glm::vec3 Up { 0.0f, 0.0f, 1.0f };
        constexpr float MaxPitch = 1.5533430f; // 89 degrees
    } // namespace

    void OrbitCamera::Orbit(glm::vec2 delta)
    {
        Yaw += delta.x;
        Pitch = std::clamp(Pitch + delta.y, -MaxPitch, MaxPitch);
    }

    void OrbitCamera::Pan(glm::vec2 delta)
    {
        const glm::vec3 forward = glm::normalize(Target - GetEye());
        const glm::vec3 rightAxis = glm::normalize(glm::cross(forward, Up));
        const glm::vec3 upAxis = glm::cross(rightAxis, forward);
        Target += (rightAxis * delta.x + upAxis * delta.y) * Distance;
    }

    void OrbitCamera::Zoom(float steps)
    {
        Distance = std::clamp(Distance * std::pow(0.9f, steps), MinDistance, MaxDistance);
    }

    void OrbitCamera::Reset()
    {
        *this = OrbitCamera {};
    }

    glm::vec3 OrbitCamera::GetEye() const
    {
        const glm::vec3 offset { std::cos(Pitch) * std::cos(Yaw),
                                 std::cos(Pitch) * std::sin(Yaw), std::sin(Pitch) };
        return Target + offset * Distance;
    }

    glm::mat4 OrbitCamera::GetView() const
    {
        return glm::lookAt(GetEye(), Target, Up);
    }

    glm::mat4 OrbitCamera::GetProjection(float aspect) const
    {
        return glm::perspective(FieldOfView, aspect > 0.0f ? aspect : 1.0f, Near, Far);
    }
} // namespace Visualizer::Render
