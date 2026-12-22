#include "HelpWindow.h"

#include "EventLog.h"
#include "KeyBindings.h"
#include "ProjectMSDLApplication.h"

#include "imgui.h"

#include <Poco/Util/Application.h>

void HelpWindow::Show()
{
    if (_commandLineArguments.empty())
    {
        FillCommandLineArgumentTable();
    }

    _visible = true;
    ImGui::SetWindowFocus("Help");
}

void HelpWindow::Draw()
{
    if (!_visible)
    {
        // A pending key change makes no sense if the window which started it is gone.
        KeyBindings::Instance().CancelCapture();
        return;
    }

    constexpr ImGuiWindowFlags windowFlags = ImGuiWindowFlags_NoCollapse;
    constexpr ImGuiTabBarFlags tabBarFlags = ImGuiTabBarFlags_None;
    constexpr ImGuiTableFlags tableFlags = ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg;

    ImGui::SetNextWindowSize(ImVec2(1000, 600), ImGuiCond_FirstUseEver);
    if (ImGui::Begin("Quick Help###Help", &_visible, windowFlags))
    {
        if (ImGui::BeginTabBar("Help Topics", tabBarFlags))
        {
            if (ImGui::BeginTabItem("Keyboard Shortcuts"))
            {
                DrawKeyboardShortcutsTab();
                ImGui::EndTabItem();
            }
            else
            {
                KeyBindings::Instance().CancelCapture();
            }

            if (ImGui::BeginTabItem("Command Line Arguments"))
            {
                if (ImGui::BeginTable("Command Line Arguments", 3, tableFlags))
                {
                    ImGui::TableSetupColumn("Short", ImGuiTableColumnFlags_WidthFixed, .0f);
                    ImGui::TableSetupColumn("Argument", ImGuiTableColumnFlags_WidthFixed, .0f);
                    ImGui::TableSetupColumn("Description", ImGuiTableColumnFlags_WidthStretch, .0f);
                    ImGui::TableHeadersRow();

                    for (const auto& argument : _commandLineArguments)
                    {
                        int columnIndex = 0;
                        ImGui::TableNextRow();
#ifdef POCO_OS_FAMILY_UNIX
                        ImGui::TableSetColumnIndex(columnIndex++);
                        ImGui::TextUnformatted(std::get<0>(argument).c_str());
#endif
                        ImGui::TableSetColumnIndex(columnIndex++);
                        ImGui::TextUnformatted(std::get<1>(argument).c_str());
                        ImGui::TableSetColumnIndex(columnIndex++);
                        ImGui::TextWrapped("%s", std::get<2>(argument).c_str());
                    }

                    ImGui::EndTable();
                }
                ImGui::EndTabItem();
            }

            if (ImGui::BeginTabItem("Debugging"))
            {
                DrawDebuggingTab();
                ImGui::EndTabItem();
            }
            ImGui::EndTabBar();
        }
    }
    ImGui::End();

    if (!_visible)
    {
        KeyBindings::Instance().CancelCapture();
    }
}

void HelpWindow::DrawKeyboardShortcutsTab()
{
    constexpr ImGuiTableFlags tableFlags = ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg;

    auto& keyBindings = KeyBindings::Instance();
    auto capturingAction = keyBindings.CapturingAction();

    ImGui::TextWrapped("%s", "Click \"Change\" and press the new key, optionally with Ctrl and/or Alt held down. "
                             "Escape cancels. Changes are saved immediately.");
    ImGui::TextWrapped("%s", "Shift can't be part of a shortcut: hold it with any of the preset switching keys "
                             "for a smooth transition instead of an immediate one.");

    if (!_statusMessage.empty())
    {
        ImGui::TextColored(ImVec4(1.0f, 0.85f, 0.4f, 1.0f), "%s", _statusMessage.c_str());
    }

    ImGui::Spacing();

    if (ImGui::BeginTable("Keyboard Shortcuts", 4, tableFlags))
    {
        ImGui::TableSetupColumn("Function", ImGuiTableColumnFlags_WidthStretch, .0f);
        ImGui::TableSetupColumn("Shortcut", ImGuiTableColumnFlags_WidthFixed, .0f);
        ImGui::TableSetupColumn("##change", ImGuiTableColumnFlags_WidthFixed, .0f);
        ImGui::TableSetupColumn("##reset", ImGuiTableColumnFlags_WidthFixed, .0f);
        ImGui::TableHeadersRow();

        for (const auto& info : keyBindings.Actions())
        {
            bool capturing = capturingAction == info._action;

            ImGui::PushID(info._configKey);
            ImGui::TableNextRow();

            ImGui::TableSetColumnIndex(0);
            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted(info._description);
            if (info._shiftForSmooth)
            {
                ImGui::SameLine();
                ImGui::TextDisabled("(+Shift: smooth)");
            }

            ImGui::TableSetColumnIndex(1);
            ImGui::AlignTextToFramePadding();
            if (capturing)
            {
                ImGui::TextColored(ImVec4(1.0f, 0.85f, 0.4f, 1.0f), "%s", "Press a key...");
            }
            else if (keyBindings.Get(info._action).Assigned())
            {
                ImGui::TextUnformatted(keyBindings.Label(info._action).c_str());
            }
            else
            {
                ImGui::TextDisabled("%s", "(none)");
            }

            ImGui::TableSetColumnIndex(2);
            if (capturing)
            {
                if (ImGui::Button("Cancel"))
                {
                    keyBindings.CancelCapture();
                }
            }
            else if (ImGui::Button("Change"))
            {
                _statusMessage.clear();
                keyBindings.BeginCapture(info._action);
            }

            ImGui::TableSetColumnIndex(3);
            if (keyBindings.IsCustomized(info._action) && !capturing)
            {
                if (ImGui::Button("Reset"))
                {
                    keyBindings.CancelCapture();
                    keyBindings.Reset(info._action, _statusMessage);
                }
                if (ImGui::IsItemHovered())
                {
                    ImGui::SetTooltip("Default: %s", info._defaultBinding.ToString().c_str());
                }
            }

            ImGui::PopID();
        }

        ImGui::EndTable();
    }

    if (ImGui::Button("Reset All Shortcuts to Defaults"))
    {
        keyBindings.CancelCapture();
        keyBindings.ResetAll();
        _statusMessage = "All shortcuts reset to their defaults.";
    }

    ImGui::Spacing();
    ImGui::Separator();
    ImGui::Spacing();

    ImGui::TextUnformatted("Mouse controls (not changeable):");

    if (ImGui::BeginTable("Mouse Controls", 2, tableFlags))
    {
        ImGui::TableSetupColumn("Function", ImGuiTableColumnFlags_WidthStretch, .0f);
        ImGui::TableSetupColumn("Mouse", ImGuiTableColumnFlags_WidthFixed, .0f);
        ImGui::TableHeadersRow();

        static const std::vector<std::pair<const char*, const char*>> mouseControls = {
            {"Toggle Fullscreen", "Right Mouse"},
            {"Next Preset in Playlist", "Wheel Up"},
            {"Previous Preset in Playlist", "Wheel Down"},
            {"Add Random Waveform at Mouse Pointer", "Shift+Left Mouse"},
            {"Clear Random Waveforms", "Middle Mouse"}};

        for (const auto& control : mouseControls)
        {
            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0);
            ImGui::TextUnformatted(control.first);
            ImGui::TableSetColumnIndex(1);
            ImGui::TextUnformatted(control.second);
        }

        ImGui::EndTable();
    }
}

void HelpWindow::DrawDebuggingTab()
{
    auto& app = ProjectMSDLApplication::instance();
    auto& eventLog = EventLog::Instance();

    bool debugMode = app.config().getBool("debug.eventLog", false);
    if (ImGui::Checkbox("Debug mode: write an event log", &debugMode))
    {
        app.UserConfiguration()->setBool("debug.eventLog", debugMode);
        app.SaveUserConfiguration();
    }

    ImGui::Spacing();
    ImGui::TextWrapped("%s", "While debug mode is on, every key press and all notable events are recorded: "
                             "mouse clicks, preset switches and load failures, window and audio device changes, "
                             "settings changes and frames which took unusually long.");
    ImGui::TextWrapped("%s", "Each line is written to disk immediately. If projectM freezes or crashes, the end of "
                             "the file shows what happened last. A session which exited normally ends with a "
                             "\"clean shutdown\" line.");
    ImGui::Spacing();

    ImGui::TextUnformatted("Event log file:");
    ImGui::Indent();
    ImGui::TextWrapped("%s", eventLog.FilePath().c_str());
    ImGui::Unindent();

    if (ImGui::Button("Copy Path to Clipboard"))
    {
        ImGui::SetClipboardText(eventLog.FilePath().c_str());
    }

    ImGui::Spacing();
    if (eventLog.Enabled())
    {
        ImGui::TextColored(ImVec4(0.5f, 1.0f, 0.5f, 1.0f), "%s", "Recording.");
    }
    else if (debugMode)
    {
        ImGui::TextColored(ImVec4(1.0f, 0.5f, 0.5f, 1.0f), "%s", "The event log file could not be opened for writing.");
    }
    else
    {
        ImGui::TextDisabled("%s", "Not recording.");
    }
}

void HelpWindow::FillCommandLineArgumentTable()
{
    auto& app = Poco::Util::Application::instance();
    const auto& options = app.options();

    for (const auto& option : options)
    {
        std::string shortArgument = option.shortName();
        std::string longArgument = option.fullName();
        std::string description = option.description();

        if (option.takesArgument())
        {
            if (!shortArgument.empty())
            {
#ifdef POCO_OS_FAMILY_UNIX
                shortArgument = "-" + shortArgument;
#else
                shortArgument = "/" + shortArgument;
#endif
                if (!option.argumentRequired())
                {
                    shortArgument += "[";
                }
                shortArgument += option.argumentName();
                if (!option.argumentRequired())
                {
                    shortArgument += "]";
                }
            }

            if (!longArgument.empty())
            {
#ifdef POCO_OS_FAMILY_UNIX
                longArgument = "--" + longArgument;
#else
                longArgument = "/" + longArgument;
#endif
                if (!option.argumentRequired())
                {
                    longArgument += "[";
                }
                longArgument += "=" + option.argumentName();
                if (!option.argumentRequired())
                {
                    longArgument += "]";
                }
            }
        }

        _commandLineArguments.emplace_back(shortArgument, longArgument, description);
    }
}
