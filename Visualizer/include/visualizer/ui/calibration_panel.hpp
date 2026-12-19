#pragma once

#include "visualizer/calibration/mag_calibrator.hpp"
#include "visualizer/ui/app_context.hpp"

#include <ui/panels/panel.hpp>

#include <cstdint>
#include <optional>

namespace Visualizer::Ui
{
    // Magnetometer calibration: collect raw readings while the device is
    // turned around, then send the correction to the device and store it.
    class CalibrationPanel final : public UI::Panels::IPanel
    {
    public:
        explicit CalibrationPanel(AppContext& context);

        void Draw() override;

    private:
        AppContext& m_context;
        Calibration::MagCalibrator m_calibrator;
        bool m_collecting = false;
        std::optional<std::uint32_t> m_lastTime;
    };
} // namespace Visualizer::Ui
