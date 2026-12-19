#pragma once

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

#include <span>
#include <vector>

// Vertex lists for the 3D view. Lines are pairs of vertices (GL_LINES).
namespace Visualizer::Render
{
    struct ColoredVertex
    {
        glm::vec3 Position;
        glm::vec3 Color;
    };

    // Floor grid on z = 0 from -halfSize to +halfSize, a line every `step`.
    [[nodiscard]] std::vector<ColoredVertex> MakeGrid(float halfSize, float step);

    // World axes: x red (north), y green (west), z blue (up).
    [[nodiscard]] std::vector<ColoredVertex> MakeAxes(float length);

    // The device as a box with its own axes and a ray to the rangefinder hit.
    [[nodiscard]] std::vector<ColoredVertex> MakeDevice(glm::vec3 position,
                                                        glm::quat orientation,
                                                        float rangeHit);

    // Consecutive points joined into segments, fading from old to new.
    [[nodiscard]] std::vector<ColoredVertex> MakePath(std::span<const glm::vec3> points);

    // Points coloured by height between `zMin` and `zMax`.
    [[nodiscard]] std::vector<ColoredVertex> MakeCloud(std::span<const glm::vec3> points,
                                                       float zMin, float zMax);

    // Blue (low) through green to red (high), for t in 0..1.
    [[nodiscard]] glm::vec3 HeightColor(float t);
} // namespace Visualizer::Render
