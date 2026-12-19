#pragma once

#include <glm/glm.hpp>

namespace Visualizer::Render
{
    // A camera circling a target point, z up.
    class OrbitCamera
    {
    public:
        glm::vec3 Target { 0.0f };
        float Yaw = glm::radians(-135.0f);  // around z, from +x
        float Pitch = glm::radians(30.0f);  // above the xy plane
        float Distance = 6.0f;
        float FieldOfView = glm::radians(50.0f);
        float Near = 0.02f;
        float Far = 200.0f;

        static constexpr float MinDistance = 0.2f;
        static constexpr float MaxDistance = 100.0f;

        // Turns by (yaw, pitch) radians.
        void Orbit(glm::vec2 delta);

        // Moves the target in the view plane by (right, up) shares of the
        // distance.
        void Pan(glm::vec2 delta);

        // Positive steps zoom in (each step: 10 %).
        void Zoom(float steps);

        void Reset();

        [[nodiscard]] glm::vec3 GetEye() const;
        [[nodiscard]] glm::mat4 GetView() const;
        [[nodiscard]] glm::mat4 GetProjection(float aspect) const;
    };
} // namespace Visualizer::Render
