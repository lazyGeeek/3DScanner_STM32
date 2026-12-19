#include "visualizer/render/scene_geometry.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>

namespace Visualizer::Render
{
    namespace
    {
        // NOLINTNEXTLINE(bugprone-easily-swappable-parameters): from, to
        void line(std::vector<ColoredVertex>& out, glm::vec3 from, glm::vec3 to, glm::vec3 color)
        {
            out.push_back({ .Position = from, .Color = color });
            out.push_back({ .Position = to, .Color = color });
        }
    } // namespace

    std::vector<ColoredVertex> MakeGrid(float halfSize, float step)
    {
        std::vector<ColoredVertex> out;
        if (!(halfSize > 0.0f) || !(step > 0.0f))
            return out;

        const auto lines = static_cast<int>(std::floor(halfSize / step));
        const glm::vec3 minor { 0.30f, 0.30f, 0.33f };
        const glm::vec3 major { 0.45f, 0.45f, 0.50f };
        out.reserve(static_cast<std::size_t>(2 * lines + 1) * 4);

        for (int i = -lines; i <= lines; ++i) {
            const float offset = static_cast<float>(i) * step;
            const glm::vec3 color = i % 5 == 0 ? major : minor;
            line(out, { offset, -halfSize, 0.0f }, { offset, halfSize, 0.0f }, color);
            line(out, { -halfSize, offset, 0.0f }, { halfSize, offset, 0.0f }, color);
        }
        return out;
    }

    std::vector<ColoredVertex> MakeAxes(float length)
    {
        std::vector<ColoredVertex> out;
        line(out, glm::vec3 { 0.0f }, { length, 0.0f, 0.0f }, { 0.9f, 0.2f, 0.2f });
        line(out, glm::vec3 { 0.0f }, { 0.0f, length, 0.0f }, { 0.2f, 0.85f, 0.3f });
        line(out, glm::vec3 { 0.0f }, { 0.0f, 0.0f, length }, { 0.25f, 0.45f, 1.0f });
        return out;
    }

    std::vector<ColoredVertex> MakeDevice(glm::vec3 position, glm::quat orientation,
                                          float rangeHit)
    {
        // The board: 10 x 6 x 2 cm, rangefinder along +X.
        const glm::vec3 half { 0.05f, 0.03f, 0.01f };
        const auto corner = [&](int x, int y, int z) {
            const glm::vec3 local { x != 0 ? half.x : -half.x, y != 0 ? half.y : -half.y,
                                    z != 0 ? half.z : -half.z };
            return position + orientation * local;
        };

        std::vector<ColoredVertex> out;
        const glm::vec3 body { 1.0f, 0.8f, 0.2f };
        for (int a = 0; a < 2; ++a)
            for (int b = 0; b < 2; ++b) {
                line(out, corner(0, a, b), corner(1, a, b), body);
                line(out, corner(a, 0, b), corner(a, 1, b), body);
                line(out, corner(a, b, 0), corner(a, b, 1), body);
            }

        // Body axes.
        const float axis = 0.12f;
        line(out, position, position + orientation * glm::vec3 { axis, 0.0f, 0.0f },
             { 1.0f, 0.3f, 0.3f });
        line(out, position, position + orientation * glm::vec3 { 0.0f, axis, 0.0f },
             { 0.3f, 1.0f, 0.4f });
        line(out, position, position + orientation * glm::vec3 { 0.0f, 0.0f, axis },
             { 0.4f, 0.6f, 1.0f });

        // The rangefinder's beam to its echo.
        if (rangeHit > 0.0f)
            line(out, position, position + orientation * glm::vec3 { rangeHit, 0.0f, 0.0f },
                 { 0.0f, 0.9f, 0.9f });
        return out;
    }

    std::vector<ColoredVertex> MakePath(std::span<const glm::vec3> points)
    {
        std::vector<ColoredVertex> out;
        if (points.size() < 2)
            return out;

        out.reserve((points.size() - 1) * 2);
        const glm::vec3 old { 0.25f, 0.35f, 0.6f };
        const glm::vec3 recent { 1.0f, 0.55f, 0.1f };
        const auto last = static_cast<float>(points.size() - 1);
        for (std::size_t i = 1; i < points.size(); ++i) {
            const glm::vec3 color = glm::mix(old, recent, static_cast<float>(i) / last);
            line(out, points[i - 1], points[i], color);
        }
        return out;
    }

    glm::vec3 HeightColor(float t)
    {
        t = std::clamp(std::isfinite(t) ? t : 0.0f, 0.0f, 1.0f);
        const std::array stops {
            glm::vec3 { 0.2f, 0.3f, 1.0f }, glm::vec3 { 0.1f, 0.9f, 0.9f },
            glm::vec3 { 0.2f, 0.9f, 0.2f }, glm::vec3 { 1.0f, 0.9f, 0.1f },
            glm::vec3 { 1.0f, 0.25f, 0.15f },
        };
        const float scaled = t * static_cast<float>(stops.size() - 1);
        const auto index = std::min(static_cast<std::size_t>(scaled), stops.size() - 2);
        return glm::mix(stops.at(index), stops.at(index + 1),
                        scaled - static_cast<float>(index));
    }

    std::vector<ColoredVertex> MakeCloud(std::span<const glm::vec3> points, float zMin,
                                         float zMax)
    {
        std::vector<ColoredVertex> out;
        out.reserve(points.size());
        const float range = zMax - zMin;
        for (const glm::vec3& point : points) {
            const float t = range > 1e-6f ? (point.z - zMin) / range : 0.5f;
            out.push_back({ .Position = point, .Color = HeightColor(t) });
        }
        return out;
    }
} // namespace Visualizer::Render
