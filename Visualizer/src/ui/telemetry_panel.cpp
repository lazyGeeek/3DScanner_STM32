#include "visualizer/ui/telemetry_panel.hpp"

#include <scanner/sensors.h>

#include <imgui.h>

#include <cfloat>
#include <cmath>
#include <format>
#include <limits>
#include <string>

namespace Visualizer::Ui
{
    // ---- History ---------------------------------------------------------------------------

    void History::Push(float value)
    {
        m_values.at(m_next) = value;
        m_next = (m_next + 1) % Size;
        if (m_count < Size)
            ++m_count;
    }

    void History::Clear()
    {
        m_next = 0;
        m_count = 0;
    }

    const float* History::GetData() const
    {
        return m_values.data();
    }

    int History::GetOffset() const
    {
        return m_count < Size ? 0 : static_cast<int>(m_next);
    }

    int History::GetCount() const
    {
        return static_cast<int>(m_count);
    }

    float History::GetLatest() const
    {
        if (m_count == 0)
            return std::numeric_limits<float>::quiet_NaN();
        return m_values.at((m_next + Size - 1) % Size);
    }

    // ---- TelemetryPanel ---------------------------------------------------------------------

    namespace
    {
        void flag(const char* label, bool on, ImVec4 color)
        {
            ImGui::SameLine();
            if (on)
                ImGui::TextColored(color, "[%s]", label);
            else
                ImGui::TextDisabled("[%s]", label);
        }

        void plot(const char* label, const History& history, const char* unit)
        {
            const float latest = history.GetLatest();
            const std::string overlay =
                std::isfinite(latest) ? std::format("{:.2f} {}", latest, unit) : "-";
            ImGui::PlotLines(label, history.GetData(), history.GetCount(), history.GetOffset(),
                             overlay.c_str(), FLT_MAX, FLT_MAX, { 0.0f, 50.0f });
        }
    } // namespace

    TelemetryPanel::TelemetryPanel(AppContext& context)
        : m_context(context)
    {
    }

    void TelemetryPanel::Draw()
    {
        ImGui::SetNextWindowPos({ 10.0f, 460.0f }, ImGuiCond_FirstUseEver);
        ImGui::SetNextWindowSize({ 360.0f, 430.0f }, ImGuiCond_FirstUseEver);
        if (!ImGui::Begin("Telemetry")) {
            ImGui::End();
            return;
        }

        const Device::SessionSnapshot snapshot = m_context.GetSession().GetSnapshot();
        if (!snapshot.State) {
            m_lastTime.reset();
            m_distance.Clear();
            m_height.Clear();
            m_speed.Clear();
            ImGui::TextDisabled("No data. Connect to the device or start the simulator.");
            ImGui::End();
            return;
        }

        const Device::DeviceState& state = *snapshot.State;
        if (m_lastTime != state.TimeUs) {
            m_lastTime = state.TimeUs;
            m_distance.Push(state.Distance.value_or(std::numeric_limits<float>::quiet_NaN()));
            m_height.Push(state.Position.z);
            m_speed.Push(glm::length(state.Velocity));
        }

        const ImVec4 green { 0.3f, 0.9f, 0.4f, 1.0f };
        const ImVec4 yellow { 1.0f, 0.8f, 0.3f, 1.0f };
        ImGui::Text("Status");
        flag("IMU", state.Has(SCANNER_FLAG_IMU_OK), green);
        flag("MAG", state.Has(SCANNER_FLAG_MAG_OK), green);
        flag("BARO", state.Has(SCANNER_FLAG_BARO_OK), green);
        flag("ECHO", state.Has(SCANNER_FLAG_DISTANCE_VALID), green);
        ImGui::Text("      ");
        flag("STILL", state.Has(SCANNER_FLAG_STATIONARY), green);
        flag("GYRO CAL", state.Has(SCANNER_FLAG_GYRO_CALIBRATING), yellow);
        flag("MAG CAL", state.Has(SCANNER_FLAG_MAG_CALIBRATED), green);
        flag("SIM", state.Has(SCANNER_FLAG_SIMULATED), yellow);

        ImGui::Separator();
        const glm::vec3 euler = state.EulerDegrees();
        ImGui::Text("Roll %7.1f  Pitch %7.1f  Yaw %7.1f deg", euler.x, euler.y, euler.z);
        ImGui::Text("Position  %7.3f %7.3f %7.3f m", state.Position.x, state.Position.y,
                    state.Position.z);
        ImGui::Text("Velocity  %7.3f %7.3f %7.3f m/s", state.Velocity.x, state.Velocity.y,
                    state.Velocity.z);
        if (state.Distance)
            ImGui::Text("Distance  %7.3f m", *state.Distance);
        else
            ImGui::TextDisabled("Distance  no echo");
        ImGui::Text("Device time %.3f s", static_cast<double>(state.TimeUs) / 1e6);

        if (!state.Compact && ImGui::CollapsingHeader("Raw sensors", ImGuiTreeNodeFlags_DefaultOpen)) {
            const auto& a = state.AccelRaw;
            const auto& g = state.GyroRaw;
            const auto& m = state.MagRaw;
            const auto scaled = [](std::int16_t raw, float lsb) {
                return static_cast<double>(static_cast<float>(raw) / lsb);
            };
            ImGui::Text("Accel %6d %6d %6d  (%.2f %.2f %.2f g)", a[0], a[1], a[2],
                        scaled(a[0], SCANNER_ACCEL_LSB_PER_G),
                        scaled(a[1], SCANNER_ACCEL_LSB_PER_G),
                        scaled(a[2], SCANNER_ACCEL_LSB_PER_G));
            ImGui::Text("Gyro  %6d %6d %6d  (%.1f %.1f %.1f dps)", g[0], g[1], g[2],
                        scaled(g[0], SCANNER_GYRO_LSB_PER_DPS),
                        scaled(g[1], SCANNER_GYRO_LSB_PER_DPS),
                        scaled(g[2], SCANNER_GYRO_LSB_PER_DPS));
            ImGui::Text("Mag   %6d %6d %6d  counts", m[0], m[1], m[2]);
            ImGui::Text("Temperature %.1f C", static_cast<double>(state.Temperature));
            ImGui::Text("Pressure %.2f hPa, baro height %.2f m",
                        static_cast<double>(state.Pressure) / 100.0,
                        static_cast<double>(state.BaroAltitude));
        }

        if (ImGui::CollapsingHeader("History", ImGuiTreeNodeFlags_DefaultOpen)) {
            plot("Distance", m_distance, "m");
            plot("Height", m_height, "m");
            plot("Speed", m_speed, "m/s");
        }

        ImGui::End();
    }
} // namespace Visualizer::Ui
