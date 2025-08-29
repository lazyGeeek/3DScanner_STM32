#pragma once
#ifndef VISUALIZER_CORE_OPEN_GL_DRIVER_HPP_
#define VISUALIZER_CORE_OPEN_GL_DRIVER_HPP_

#include <stdint.h>

#include "core/services/service_interface.hpp"

namespace Visualizer::Core::OpenGL
{
    class Driver : public Core::Services::IService
    {
    public:
        Driver( bool debug = false );
        virtual ~Driver() = default;

        Driver( const Driver& other )             = delete;
        Driver( Driver&& other )                  = delete;
        Driver& operator=( const Driver& other )  = delete;
        Driver& operator=( const Driver&& other ) = delete;

        bool IsActive() const { return m_isActive; }

    private:
        static void __stdcall GLDebugMessageCallback( uint32_t source, uint32_t type, uint32_t id, uint32_t severity, int32_t length, const char* message, const void* userParam );

        bool m_isActive = false;
    };
}

#endif // VISUALIZER_CORE_OPEN_GL_DRIVER_HPP_
