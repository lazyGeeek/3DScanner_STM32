#pragma once

#include "visualizer/core/settings.hpp"
#include "visualizer/device/session.hpp"
#include "visualizer/links/connection_manager.hpp"

#include <scanner/sensors.h>

#include <filesystem>
#include <optional>

namespace Visualizer::Ui
{
    // What the panels share. Owned by the Application; panels keep a
    // reference and use it on the UI thread only.
    class AppContext
    {
    public:
        AppContext(Device::Session& session, Links::ConnectionManager& connections,
                   Core::Settings& settings, std::filesystem::path settingsFile);

        [[nodiscard]] Device::Session& GetSession() const;
        [[nodiscard]] Links::ConnectionManager& GetConnections() const;
        [[nodiscard]] Links::LinkSettings& GetLinkSettings();
        [[nodiscard]] Core::Settings& GetSettings() const;

        // Stores the link settings and writes the settings file.
        void SaveSettings();

        // The stored magnetometer calibration, sent to the device on connect.
        void SetMagCalibration(const std::optional<scanner_mag_correction>& correction);

        static std::optional<scanner_mag_correction> LoadMagCalibration(
            const Core::Settings& settings);
        static void StoreMagCalibration(Core::Settings& settings,
                                        const std::optional<scanner_mag_correction>& correction);

    private:
        Device::Session& m_session;
        Links::ConnectionManager& m_connections;
        Core::Settings& m_settings;
        std::filesystem::path m_settingsFile;
        Links::LinkSettings m_linkSettings;
    };
} // namespace Visualizer::Ui
