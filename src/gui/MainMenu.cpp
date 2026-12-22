#include "gui/MainMenu.h"

#include "AudioCapture.h"
#include "EventLog.h"
#include "KeyBindings.h"
#include "ProjectMSDLApplication.h"
#include "ProjectMWrapper.h"

#include "gui/ProjectMGUI.h"
#include "gui/SystemBrowser.h"

#include "notifications/PlaybackControlNotification.h"
#include "notifications/QuitNotification.h"
#include "notifications/UpdateWindowTitleNotification.h"

#include "imgui.h"

#include <Poco/NotificationCenter.h>


MainMenu::MainMenu(ProjectMGUI& gui)
    : _notificationCenter(Poco::NotificationCenter::defaultCenter())
    , _gui(gui)
    , _projectMWrapper(Poco::Util::Application::instance().getSubsystem<ProjectMWrapper>())
    , _audioCapture(Poco::Util::Application::instance().getSubsystem<AudioCapture>())
{
}

void MainMenu::Draw()
{
    // Shortcut texts displayed next to the menu items, following the user's key bindings.
    auto& keyBindings = KeyBindings::Instance();
    auto shortcut = [&keyBindings](KeyAction action) {
        return keyBindings.Label(action);
    };

    if (ImGui::BeginMainMenuBar())
    {
        if (ImGui::BeginMenu("File"))
        {
            if (ImGui::MenuItem("Settings...", shortcut(KeyAction::ShowSettings).c_str()))
            {
                EVENT_LOG("MENU", "File > Settings");
                _gui.ShowSettingsWindow();
            }

            ImGui::Separator();

            if (ImGui::MenuItem("Quit projectM", shortcut(KeyAction::Quit).c_str()))
            {
                EVENT_LOG("MENU", "File > Quit projectM");
                _notificationCenter.postNotification(new QuitNotification);
            }

            ImGui::EndMenu();
        }

        if (ImGui::BeginMenu("Playback"))
        {
            auto& app = ProjectMSDLApplication::instance();

            if (ImGui::MenuItem("Preset Browser...", shortcut(KeyAction::ShowPresetBrowser).c_str()))
            {
                EVENT_LOG("MENU", "Playback > Preset Browser");
                _gui.ShowPresetBrowser();
            }
            if (ImGui::MenuItem("AI Dreams Only", "", _projectMWrapper.AiDreamsOnly()))
            {
                EVENT_LOG("MENU", "Playback > AI Dreams Only");
                _projectMWrapper.AiDreamsOnly(!_projectMWrapper.AiDreamsOnly());
            }

            ImGui::Separator();

            if (ImGui::MenuItem("Play Next Preset", shortcut(KeyAction::NextPreset).c_str()))
            {
                EVENT_LOG("MENU", "Playback > Play Next Preset");
                _notificationCenter.postNotification(new PlaybackControlNotification(PlaybackControlNotification::Action::NextPreset));
            }
            if (ImGui::MenuItem("Play Previous Preset", shortcut(KeyAction::PreviousPreset).c_str()))
            {
                EVENT_LOG("MENU", "Playback > Play Previous Preset");
                _notificationCenter.postNotification(new PlaybackControlNotification(PlaybackControlNotification::Action::PreviousPreset));
            }
            if (ImGui::MenuItem("Go Back One Preset", shortcut(KeyAction::LastPreset).c_str()))
            {
                EVENT_LOG("MENU", "Playback > Go Back One Preset");
                _notificationCenter.postNotification(new PlaybackControlNotification(PlaybackControlNotification::Action::LastPreset));
            }
            if (ImGui::MenuItem("Random Preset", shortcut(KeyAction::RandomPreset).c_str()))
            {
                EVENT_LOG("MENU", "Playback > Random Preset");
                _notificationCenter.postNotification(new PlaybackControlNotification(PlaybackControlNotification::Action::RandomPreset));
            }

            ImGui::Separator();

            if (ImGui::MenuItem("Lock Preset", shortcut(KeyAction::TogglePresetLock).c_str(), app.config().getBool("projectM.presetLocked", false)))
            {
                EVENT_LOG("MENU", "Playback > Lock Preset");
                _notificationCenter.postNotification(new PlaybackControlNotification(PlaybackControlNotification::Action::TogglePresetLocked));
            }
            if (ImGui::MenuItem("Enable Shuffle", shortcut(KeyAction::ToggleShuffle).c_str(), app.config().getBool("projectM.shuffleEnabled", true)))
            {
                EVENT_LOG("MENU", "Playback > Enable Shuffle");
                _notificationCenter.postNotification(new PlaybackControlNotification(PlaybackControlNotification::Action::ToggleShuffle));
            }

            ImGui::Separator();

            if (ImGui::MenuItem("Copy Current Preset Filename", shortcut(KeyAction::CopyPresetPath).c_str()))
            {
                EVENT_LOG("MENU", "Playback > Copy Current Preset Filename");
                _projectMWrapper.PresetFileNameToClipboard();
            }

            ImGui::EndMenu();
        }

        if (ImGui::BeginMenu("Options"))
        {
            auto& app = ProjectMSDLApplication::instance();

            if (ImGui::BeginMenu("Audio Capture Device"))
            {
                auto devices = _audioCapture.AudioDeviceList();
                auto currentIndex = _audioCapture.AudioDeviceIndex();

                for (const auto& device : devices)
                {
                    if (ImGui::MenuItem(device.second.c_str(), "", device.first == currentIndex))
                    {
                        EVENT_LOG("MENU", "Options > Audio Capture Device > " + device.second);
                        _audioCapture.AudioDeviceIndex(device.first);
                    }
                }
                ImGui::EndMenu();
            }

            ImGui::Separator();

            if (ImGui::MenuItem("Display Toast Messages", "", app.config().getBool("projectM.displayToasts", true)))
            {
                app.UserConfiguration()->setBool("projectM.displayToasts", !app.config().getBool("projectM.displayToasts", true));
            }
            if (ImGui::MenuItem("Display Preset Name in Window Title", "", app.config().getBool("window.displayPresetNameInTitle", true)))
            {
                app.UserConfiguration()->setBool("window.displayPresetNameInTitle", !app.config().getBool("window.displayPresetNameInTitle", true));
                _notificationCenter.postNotification(new UpdateWindowTitleNotification);
            }

            ImGui::Separator();

            if (ImGui::MenuItem("Debug Mode (Write Event Log)", "", app.config().getBool("debug.eventLog", false)))
            {
                app.UserConfiguration()->setBool("debug.eventLog", !app.config().getBool("debug.eventLog", false));
                app.SaveUserConfiguration();
                EVENT_LOG("MENU", "Options > Debug Mode");
            }
            if (ImGui::IsItemHovered())
            {
                ImGui::SetTooltip("Records every key press and all notable events to\n%s", EventLog::Instance().FilePath().c_str());
            }

            ImGui::Separator();

            float beatSensitivity = projectm_get_beat_sensitivity(_projectMWrapper.ProjectM());
            if (ImGui::SliderFloat("Beat Sensitivity", &beatSensitivity, 0.0f, 2.0f))
            {
                projectm_set_beat_sensitivity(_projectMWrapper.ProjectM(), beatSensitivity);
                app.UserConfiguration()->setDouble("projectM.beatSensitivity", beatSensitivity);
            }

            ImGui::EndMenu();
        }

        if (ImGui::BeginMenu("Help"))
        {
            if (ImGui::MenuItem("Keyboard Shortcuts...", shortcut(KeyAction::ShowHelp).c_str()))
            {
                EVENT_LOG("MENU", "Help > Keyboard Shortcuts");
                _gui.ShowHelpWindow();
            }

            ImGui::Separator();

            if (ImGui::MenuItem("About projectM..."))
            {
                _gui.ShowAboutWindow();
            }

            ImGui::Separator();

            if (ImGui::MenuItem("Visit the projectM Wiki on GitHub"))
            {
                SystemBrowser::OpenURL("https://github.com/projectM-visualizer/projectm/wiki");
            }
            if (ImGui::MenuItem("Report a Bug or Request a Feature"))
            {
                SystemBrowser::OpenURL("https://github.com/projectM-visualizer/projectm/issues/new/choose");
            }
            if (ImGui::MenuItem("Sponsor projectM on OpenCollective"))
            {
                SystemBrowser::OpenURL("https://opencollective.com/projectm");
            }
            ImGui::EndMenu();
        }

        ImGui::EndMainMenuBar();
    }
}
