#pragma once

#include "visualizer/ui/app_context.hpp"

#include <ui/panels/panel.hpp>

#include <string>
#include <vector>

namespace Visualizer::Ui
{
    // Choose a link (USB, Wi-Fi, radio, simulator), connect, and send the
    // device commands.
    class ConnectionPanel final : public UI::Panels::IPanel
    {
    public:
        explicit ConnectionPanel(AppContext& context);

        void Draw() override;

    private:
        void drawSetup();
        void drawConnected();
        void drawPortChooser(const char* label, std::string& port);
        void refreshPorts();

        AppContext& m_context;
        std::vector<std::string> m_ports;
        std::string m_error;
    };
} // namespace Visualizer::Ui
