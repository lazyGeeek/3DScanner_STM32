#include "visualizer/render/orbit_camera.hpp"
#include "visualizer/render/scene_geometry.hpp"

#include <gtest/gtest.h>

#include <glm/glm.hpp>

#include <array>
#include <cmath>

using Visualizer::Render::OrbitCamera;

TEST(OrbitCamera, KeepsItsDistanceAndLimits)
{
    OrbitCamera camera;
    camera.Target = { 1.0f, 2.0f, 0.5f };
    EXPECT_NEAR(glm::length(camera.GetEye() - camera.Target), camera.Distance, 1e-4f);

    camera.Orbit({ 0.0f, 10.0f }); // far past straight up
    EXPECT_LT(camera.Pitch, glm::radians(90.0f));
    camera.Orbit({ 0.0f, -20.0f });
    EXPECT_GT(camera.Pitch, glm::radians(-90.0f));

    for (int i = 0; i < 100; ++i)
        camera.Zoom(5.0f);
    EXPECT_GE(camera.Distance, OrbitCamera::MinDistance);
    for (int i = 0; i < 100; ++i)
        camera.Zoom(-5.0f);
    EXPECT_LE(camera.Distance, OrbitCamera::MaxDistance);

    camera.Reset();
    EXPECT_EQ(camera.Target, glm::vec3(0.0f));
}

TEST(OrbitCamera, ProjectsTheTargetToTheCentre)
{
    OrbitCamera camera;
    camera.Target = { 0.5f, -0.5f, 0.25f };
    camera.Orbit({ 0.3f, 0.2f });
    camera.Pan({ 0.1f, -0.1f });

    const glm::vec4 clip =
        camera.GetProjection(16.0f / 9.0f) * camera.GetView() * glm::vec4(camera.Target, 1.0f);
    ASSERT_GT(clip.w, 0.0f);
    EXPECT_NEAR(clip.x / clip.w, 0.0f, 1e-4f);
    EXPECT_NEAR(clip.y / clip.w, 0.0f, 1e-4f);
}

TEST(SceneGeometry, BuildsLinePairs)
{
    using namespace Visualizer::Render;

    const auto grid = MakeGrid(2.0f, 0.5f);
    EXPECT_FALSE(grid.empty());
    EXPECT_EQ(grid.size() % 2, 0U);

    EXPECT_EQ(MakeAxes(1.0f).size(), 6U);

    const std::array points { glm::vec3 { 0, 0, 0 }, glm::vec3 { 1, 0, 0 },
                              glm::vec3 { 1, 1, 0 } };
    EXPECT_EQ(MakePath(points).size(), 4U);
    EXPECT_TRUE(MakePath(std::span(points).first(1)).empty());
    EXPECT_EQ(MakeCloud(points, 0.0f, 1.0f).size(), 3U);

    const auto device = MakeDevice({ 0, 0, 0 }, glm::quat { 1, 0, 0, 0 }, 1.5f);
    EXPECT_FALSE(device.empty());
    EXPECT_EQ(device.size() % 2, 0U);
    // The beam reaches the hit point on +x.
    bool reaches = false;
    for (const auto& vertex : device)
        reaches = reaches || glm::length(vertex.Position - glm::vec3 { 1.5f, 0, 0 }) < 1e-4f;
    EXPECT_TRUE(reaches);

    for (const float t : { -1.0f, 0.0f, 0.5f, 1.0f, 2.0f }) {
        const glm::vec3 color = HeightColor(t);
        for (int i = 0; i < 3; ++i) {
            EXPECT_GE(color[i], 0.0f);
            EXPECT_LE(color[i], 1.0f);
        }
    }
}
