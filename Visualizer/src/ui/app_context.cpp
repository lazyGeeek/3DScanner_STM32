#include "visualizer/ui/app_context.hpp"

#include <array>
#include <cmath>
#include <iostream>
#include <string>
#include <utility>

namespace Visualizer::Ui
{
    namespace
    {
        constexpr std::array<const char*, 3> Axes { "x", "y", "z" };
    } // namespace

    AppContext::AppContext(Device::Session& session, Links::ConnectionManager& connections,
                           Core::Settings& settings, std::filesystem::path settingsFile)
        : m_session(session)
        , m_connections(connections)
        , m_settings(settings)
        , m_settingsFile(std::move(settingsFile))
    {
        m_linkSettings.Load(m_settings);
        m_connections.SetMagCalibration(LoadMagCalibration(m_settings));
    }

    Device::Session& AppContext::GetSession() const
    {
        return m_session;
    }

    Links::ConnectionManager& AppContext::GetConnections() const
    {
        return m_connections;
    }

    Links::LinkSettings& AppContext::GetLinkSettings()
    {
        return m_linkSettings;
    }

    Core::Settings& AppContext::GetSettings() const
    {
        return m_settings;
    }

    void AppContext::SaveSettings()
    {
        m_linkSettings.Store(m_settings);
        if (!m_settings.Save(m_settingsFile))
            std::cerr << "Can't write " << m_settingsFile << '\n';
    }

    void AppContext::SetMagCalibration(const std::optional<scanner_mag_correction>& correction)
    {
        m_connections.SetMagCalibration(correction);
        StoreMagCalibration(m_settings, correction);
        SaveSettings();
    }

    std::optional<scanner_mag_correction>
    AppContext::LoadMagCalibration(const Core::Settings& settings)
    {
        scanner_mag_correction correction {};
        for (std::size_t i = 0; i < 3; ++i) {
            const std::string axis = Axes.at(i);
            if (!settings.Has("mag.offset." + axis) || !settings.Has("mag.scale." + axis))
                return std::nullopt;
            const double offset = settings.GetFloat("mag.offset." + axis, NAN);
            const double scale = settings.GetFloat("mag.scale." + axis, NAN);
            if (!std::isfinite(offset) || !std::isfinite(scale) || !(scale > 0.0))
                return std::nullopt;
            correction.offset[i] = static_cast<float>(offset);
            correction.scale[i] = static_cast<float>(scale);
        }
        return correction;
    }

    void AppContext::StoreMagCalibration(Core::Settings& settings,
                                         const std::optional<scanner_mag_correction>& correction)
    {
        for (std::size_t i = 0; i < 3; ++i) {
            const std::string axis = Axes.at(i);
            if (correction) {
                settings.SetFloat("mag.offset." + axis, static_cast<double>(correction->offset[i]));
                settings.SetFloat("mag.scale." + axis, static_cast<double>(correction->scale[i]));
            } else {
                settings.Remove("mag.offset." + axis);
                settings.Remove("mag.scale." + axis);
            }
        }
    }
} // namespace Visualizer::Ui
