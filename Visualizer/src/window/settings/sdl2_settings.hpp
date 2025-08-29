#pragma once
#ifndef VISUALIZER_WINDOW_SETTINGS_SDL2_SETTINGS_HPP_
#define VISUALIZER_WINDOW_SETTINGS_SDL2_SETTINGS_HPP_

#include <string>

#include <glm/glm.hpp>

#include "window/settings/sdl2_window_flags.hpp"

namespace Visualizer::Window::Settings
{
    struct SDL2Settings
    {
        std::string Name = "";
        glm::i16vec2 Size = { -1, -1 };

        ESDL2WindowFlags Flags = ESDL2WindowFlags::eSDL2WF_None;

        uint8_t MajorVersionOpenGL = 3;
        uint8_t MinorVersionOpenGL = 3; 
        uint8_t Samples            = 4;
        uint8_t DoubleBuffer       = 1;
        uint8_t DepthSize          = 24;
    };
}

#endif // VISUALIZER_WINDOW_SETTINGS_SDL2_SETTINGS_HPP_
