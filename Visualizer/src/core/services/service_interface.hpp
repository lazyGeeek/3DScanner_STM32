#pragma once
#ifndef VISUALIZER_CORE_SERVICES_SERVICE_INTERFACE_HPP_
#define VISUALIZER_CORE_SERVICES_SERVICE_INTERFACE_HPP_

#include <typeindex>

namespace Visualizer::Core::Services
{
    class IService
    {
    public:
        virtual ~IService() = default;
    };
}

#endif // VISUALIZER_CORE_SERVICES_SERVICE_INTERFACE_HPP_
