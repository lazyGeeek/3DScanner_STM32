#include "visualizer/ui/calibration_panel.hpp"

#include "visualizer/links/commands.hpp"

#include <imgui.h>

namespace Visualizer::Ui
{
    namespace
    {
        void showCorrection(const scanner_mag_correction& correction)
        {
            ImGui::Text("Offset %8.1f %8.1f %8.1f counts", static_cast<double>(correction.offset[0]),
                        static_cast<double>(correction.offset[1]),
                        static_cast<double>(correction.offset[2]));
            ImGui::Text("Scale  %8.3f %8.3f %8.3f", static_cast<double>(correction.scale[0]),
                        static_cast<double>(correction.scale[1]),
                        static_cast<double>(correction.scale[2]));
        }
    } // namespace

    CalibrationPanel::CalibrationPanel(AppContext& context)
        : m_context(context)
    {
    }

    void CalibrationPanel::Draw()
    {
        ImGui::SetNextWindowPos({ 1000.0f, 30.0f }, ImGuiCond_FirstUseEver);
        ImGui::SetNextWindowSize({ 360.0f, 360.0f }, ImGuiCond_FirstUseEver);
        if (!ImGui::Begin("Calibration")) {
            ImGui::End();
            return;
        }

        const Device::SessionSnapshot snapshot = m_context.GetSession().GetSnapshot();
        const bool hasRaw = snapshot.State && !snapshot.State->Compact;

        if (m_collecting && hasRaw && m_lastTime != snapshot.State->TimeUs) {
            m_lastTime = snapshot.State->TimeUs;
            m_calibrator.AddSample(snapshot.State->MagRaw);
        }

        ImGui::SeparatorText("Magnetometer");
        ImGui::TextWrapped("Start, then slowly turn the device through every direction "
                           "(all faces up, a full turn on each) until coverage nears 100 %%. "
                           "Keep away from metal and magnets.");
        if (!hasRaw)
            ImGui::TextColored({ 1.0f, 0.8f, 0.3f, 1.0f },
                               "Needs full frames: USB, Wi-Fi or the simulator.");

        if (!m_collecting) {
            ImGui::BeginDisabled(!hasRaw);
            if (ImGui::Button("Start collecting")) {
                m_calibrator.Reset();
                m_collecting = true;
                m_lastTime.reset();
            }
            ImGui::EndDisabled();
        } else if (ImGui::Button("Stop")) {
            m_collecting = false;
        }

        if (m_calibrator.GetSampleCount() > 0) {
            ImGui::Text("%zu readings", m_calibrator.GetSampleCount());
            ImGui::ProgressBar(m_calibrator.GetCoverage(), { -1.0f, 0.0f }, "coverage");
            const auto minimum = m_calibrator.GetMinimum();
            const auto maximum = m_calibrator.GetMaximum();
            ImGui::Text("Min %7.0f %7.0f %7.0f", static_cast<double>(minimum[0]),
                        static_cast<double>(minimum[1]), static_cast<double>(minimum[2]));
            ImGui::Text("Max %7.0f %7.0f %7.0f", static_cast<double>(maximum[0]),
                        static_cast<double>(maximum[1]), static_cast<double>(maximum[2]));

            if (const auto correction = m_calibrator.Compute()) {
                showCorrection(*correction);
                if (ImGui::Button("Apply and save")) {
                    m_context.SetMagCalibration(correction);
                    m_collecting = false;
                }
            }
        }

        ImGui::Spacing();
        const auto& stored = m_context.GetConnections().GetMagCalibration();
        if (stored) {
            ImGui::Text("Stored calibration (sent on connect):");
            showCorrection(*stored);
            if (ImGui::Button("Clear stored calibration"))
                m_context.SetMagCalibration(std::nullopt);
        } else {
            ImGui::TextDisabled("No stored calibration.");
        }

        ImGui::SeparatorText("Gyroscope");
        ImGui::TextWrapped("Put the device down and don't touch it: the bias is averaged "
                           "over 2 s. Redo it after the device warms up.");
        ImGui::BeginDisabled(!m_context.GetConnections().IsConnected());
        if (ImGui::Button("Calibrate gyro bias"))
            m_context.GetConnections().Send(Links::Commands::CalibrateGyro());
        ImGui::EndDisabled();

        ImGui::End();
    }
} // namespace Visualizer::Ui
