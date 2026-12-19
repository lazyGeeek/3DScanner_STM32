#include "visualizer/core/settings.hpp"
#include "visualizer/links/connection_manager.hpp"
#include "visualizer/ui/app_context.hpp"

#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <unistd.h>

using Visualizer::Core::Settings;

namespace
{
    class TempFolder
    {
    public:
        TempFolder()
            : m_path(std::filesystem::temp_directory_path() /
                     ("visualizer_tests_" + std::to_string(::getpid())))
        {
            std::filesystem::create_directories(m_path);
        }
        ~TempFolder() { std::filesystem::remove_all(m_path); }
        TempFolder(const TempFolder&) = delete;
        TempFolder& operator=(const TempFolder&) = delete;
        TempFolder(TempFolder&&) = delete;
        TempFolder& operator=(TempFolder&&) = delete;

        [[nodiscard]] const std::filesystem::path& Path() const { return m_path; }

    private:
        std::filesystem::path m_path;
    };
} // namespace

TEST(Settings, SavesAndLoadsTypedValues)
{
    const TempFolder folder;
    const auto file = folder.Path() / "nested" / "settings.cfg";

    Settings settings;
    settings.SetString("link.usb.port", "/dev/ttyACM0");
    settings.SetInt("link.udp.port", 4210);
    settings.SetFloat("mag.scale.x", 1.125);
    settings.SetBool("view.follow", true);
    settings.SetString("text", "  spaces = kept  ");
    ASSERT_TRUE(settings.Save(file));

    Settings loaded;
    ASSERT_TRUE(loaded.Load(file));
    EXPECT_EQ(loaded.GetString("link.usb.port"), "/dev/ttyACM0");
    EXPECT_EQ(loaded.GetInt("link.udp.port", 0), 4210);
    EXPECT_DOUBLE_EQ(loaded.GetFloat("mag.scale.x", 0.0), 1.125);
    EXPECT_TRUE(loaded.GetBool("view.follow", false));
    EXPECT_EQ(loaded.GetValues(), settings.GetValues());
}

TEST(Settings, FallsBackOnMissingOrBadValues)
{
    const TempFolder folder;
    const auto file = folder.Path() / "hand-written.cfg";
    {
        std::ofstream out(file);
        out << "# a comment\n"
               "number = twelve\n"
               "\n"
               "no equals sign here\n"
               "flag = maybe\n"
               "  rate  =  25  \n";
    }

    Settings settings;
    ASSERT_TRUE(settings.Load(file));
    EXPECT_EQ(settings.GetInt("number", -1), -1);
    EXPECT_EQ(settings.GetInt("missing", 7), 7);
    EXPECT_TRUE(settings.GetBool("flag", true));
    EXPECT_EQ(settings.GetInt("rate", 0), 25);

    settings.Remove("rate");
    EXPECT_FALSE(settings.Has("rate"));

    // A missing file is a first run: empty settings, not an error.
    Settings none;
    EXPECT_TRUE(none.Load(folder.Path() / "absent.cfg"));
    EXPECT_TRUE(none.GetValues().empty());
}

TEST(LinkSettings, StoresEveryLink)
{
    using Visualizer::Device::ELink;
    using Visualizer::Links::LinkSettings;

    LinkSettings link;
    link.Link = ELink::Radio;
    link.UsbPort = "COM5";
    link.RadioPort = "/dev/ttyUSB1";
    link.RadioBaudRate = 19200;
    link.UdpPort = 5000;
    link.UdpDeviceHost = "192.168.4.1";
    link.SimulatorSpeed = 2.0;
    link.SetRate(ELink::Radio, 7);
    link.SetRate(ELink::WiFi, 999); // clamped

    Settings settings;
    link.Store(settings);
    LinkSettings loaded;
    loaded.Load(settings);

    EXPECT_EQ(loaded.Link, ELink::Radio);
    EXPECT_EQ(loaded.UsbPort, "COM5");
    EXPECT_EQ(loaded.RadioPort, "/dev/ttyUSB1");
    EXPECT_EQ(loaded.RadioBaudRate, 19200U);
    EXPECT_EQ(loaded.UdpPort, 5000);
    EXPECT_EQ(loaded.UdpDeviceHost, "192.168.4.1");
    EXPECT_DOUBLE_EQ(loaded.SimulatorSpeed, 2.0);
    EXPECT_EQ(loaded.GetRate(ELink::Radio), 7);
    EXPECT_EQ(loaded.GetRate(ELink::WiFi), LinkSettings::MaxRate(ELink::WiFi));

    EXPECT_TRUE(LinkSettings::UsesCompactStream(ELink::Radio));
    EXPECT_FALSE(LinkSettings::UsesCompactStream(ELink::Usb));
}

TEST(AppContext, StoresTheMagCalibration)
{
    using Visualizer::Ui::AppContext;

    Settings settings;
    EXPECT_FALSE(AppContext::LoadMagCalibration(settings).has_value());

    const scanner_mag_correction correction { .offset = { 10.0f, -20.0f, 30.0f },
                                              .scale = { 1.0f, 0.9f, 1.1f } };
    AppContext::StoreMagCalibration(settings, correction);
    const auto loaded = AppContext::LoadMagCalibration(settings);
    ASSERT_TRUE(loaded.has_value());
    EXPECT_FLOAT_EQ(loaded->offset[1], -20.0f);
    EXPECT_FLOAT_EQ(loaded->scale[2], 1.1f);

    settings.SetFloat("mag.scale.y", -1.0); // invalid
    EXPECT_FALSE(AppContext::LoadMagCalibration(settings).has_value());

    AppContext::StoreMagCalibration(settings, std::nullopt);
    EXPECT_FALSE(settings.Has("mag.offset.x"));
}
