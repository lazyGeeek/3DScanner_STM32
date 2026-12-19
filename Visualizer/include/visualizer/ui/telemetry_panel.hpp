#pragma once

#include "visualizer/ui/app_context.hpp"

#include <ui/panels/panel.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>

namespace Visualizer::Ui
{
    // A fixed-size history for plots: the newest value last.
    class History
    {
    public:
        static constexpr std::size_t Size = 300;

        void Push(float value);
        void Clear();

        // Values in order, oldest first, for ImGui::PlotLines.
        [[nodiscard]] const float* GetData() const;
        [[nodiscard]] int GetOffset() const;
        [[nodiscard]] int GetCount() const;
        [[nodiscard]] float GetLatest() const;

    private:
        std::array<float, Size> m_values {};
        std::size_t m_next = 0;
        std::size_t m_count = 0;
    };

    // The device's pose, sensors and status, with short histories.
    class TelemetryPanel final : public UI::Panels::IPanel
    {
    public:
        explicit TelemetryPanel(AppContext& context);

        void Draw() override;

    private:
        AppContext& m_context;
        std::optional<std::uint32_t> m_lastTime;
        History m_distance;
        History m_height;
        History m_speed;
    };
} // namespace Visualizer::Ui
