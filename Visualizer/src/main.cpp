#include "visualizer/core/application.hpp"

#include <SDL3/SDL_filesystem.h>

#include <charconv>
#include <exception>
#include <filesystem>
#include <iostream>
#include <span>
#include <string_view>

namespace
{
    void printUsage()
    {
        std::cout << "Usage: Visualizer [--simulate] [--frames N [--screenshot FILE]]\n"
                     "  --simulate         connect to the built-in simulator at start-up\n"
                     "  --frames N         quit after N frames (for smoke tests)\n"
                     "  --screenshot FILE  with --frames: save the last frame (PPM)\n";
    }

    std::filesystem::path executableFolder()
    {
        if (const char* base = SDL_GetBasePath())
            return { base };
        return std::filesystem::current_path();
    }
} // namespace

int main(int argc, char** argv)
{
    Visualizer::Core::ApplicationOptions options;
    const std::filesystem::path folder = executableFolder();
    options.ResourceFolder = folder / "resources";
    options.ConfigFolder = folder / "Config";

    const std::span arguments(argv, static_cast<std::size_t>(argc));
    for (std::size_t i = 1; i < arguments.size(); ++i) {
        const std::string_view argument = arguments[i];
        if (argument == "--simulate") {
            options.ConnectAtStart = Visualizer::Device::ELink::Simulator;
        } else if (argument == "--screenshot" && i + 1 < arguments.size()) {
            options.ScreenshotFile = arguments[++i];
        } else if (argument == "--frames" && i + 1 < arguments.size()) {
            const std::string_view value = arguments[++i];
            std::from_chars(value.data(), value.data() + value.size(), options.MaxFrames);
        } else {
            printUsage();
            return argument == "--help" || argument == "-h" ? 0 : 2;
        }
    }

    try {
        Visualizer::Core::Application application(options);
        return application.Run();
    } catch (const std::exception& error) {
        std::cerr << "Visualizer: " << error.what() << '\n';
        return 1;
    }
}
