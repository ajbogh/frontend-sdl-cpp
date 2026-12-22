#include "RenderLoop.h"

#include "EventLog.h"
#include "FPSLimiter.h"
#include "KeyBindings.h"

#include "gui/ProjectMGUI.h"

#include <Poco/NotificationCenter.h>

#include <Poco/Util/Application.h>

#include <SDL2/SDL.h>

#include "ProjectMSDLApplication.h"

namespace {

std::string DescribeKeyEvent(const SDL_KeyboardEvent& event)
{
    std::string text = "\"";
    text += SDL_GetKeyName(event.keysym.sym);
    text += "\"";

    if (event.keysym.mod & (KMOD_CTRL | KMOD_GUI))
    {
        text += " +Ctrl";
    }
    if (event.keysym.mod & KMOD_ALT)
    {
        text += " +Alt";
    }
    if (event.keysym.mod & KMOD_SHIFT)
    {
        text += " +Shift";
    }
    if (event.repeat)
    {
        text += " (repeat)";
    }

    return text;
}

const char* DescribeWindowEvent(Uint8 windowEvent)
{
    switch (windowEvent)
    {
        case SDL_WINDOWEVENT_SHOWN:
            return "shown";
        case SDL_WINDOWEVENT_HIDDEN:
            return "hidden";
        case SDL_WINDOWEVENT_SIZE_CHANGED:
            return "size changed";
        case SDL_WINDOWEVENT_MINIMIZED:
            return "minimized";
        case SDL_WINDOWEVENT_MAXIMIZED:
            return "maximized";
        case SDL_WINDOWEVENT_RESTORED:
            return "restored";
        case SDL_WINDOWEVENT_FOCUS_GAINED:
            return "keyboard focus gained";
        case SDL_WINDOWEVENT_FOCUS_LOST:
            return "keyboard focus lost";
        case SDL_WINDOWEVENT_CLOSE:
            return "close requested";
        case SDL_WINDOWEVENT_DISPLAY_CHANGED:
            return "moved to another display";
        default:
            return nullptr;
    }
}

} // namespace

RenderLoop::RenderLoop()
    : _audioCapture(Poco::Util::Application::instance().getSubsystem<AudioCapture>())
    , _projectMWrapper(Poco::Util::Application::instance().getSubsystem<ProjectMWrapper>())
    , _sdlRenderingWindow(Poco::Util::Application::instance().getSubsystem<SDLRenderingWindow>())
    , _projectMHandle(_projectMWrapper.ProjectM())
    , _playlistHandle(_projectMWrapper.Playlist())
    , _projectMGui(Poco::Util::Application::instance().getSubsystem<ProjectMGUI>())
    , _userConfig(ProjectMSDLApplication::instance().UserConfiguration())
{
}

void RenderLoop::Run()
{
    FPSLimiter limiter;

    auto& notificationCenter{Poco::NotificationCenter::defaultCenter()};

    notificationCenter.addObserver(_quitNotificationObserver);

    _projectMWrapper.DisplayInitialPreset();

    // Without this hint, there's no visible clue on how to control the application.
    {
        auto& keyBindings = KeyBindings::Instance();
        std::string hint = "Press " + keyBindings.Label(KeyAction::ToggleUI) + " for the menu";
        if (keyBindings.Get(KeyAction::ShowHelp).Assigned())
        {
            hint += ", " + keyBindings.Label(KeyAction::ShowHelp) + " for keyboard shortcuts";
        }
        notificationCenter.postNotification(new DisplayToastNotification(hint));
    }

    EVENT_LOG("APP", "render loop started");

    while (!_wantsToQuit)
    {
        auto frameStartTicks = SDL_GetTicks64();

        limiter.TargetFPS(_projectMWrapper.TargetFPS());
        limiter.StartFrame();

        PollEvents();
        CheckViewportSize();
        _audioCapture.FillBuffer();
        _projectMWrapper.RenderFrame();
        _projectMGui.Draw();

        _sdlRenderingWindow.Swap();

        limiter.EndFrame();

        // Pass projectM the actual FPS value of the last frame.
        _projectMWrapper.UpdateRealFPS(limiter.FPS());

        auto frameTicks = SDL_GetTicks64() - frameStartTicks;
        if (frameTicks >= SlowFrameThresholdMs)
        {
            EVENT_LOG("FRAME", "slow frame, took " + std::to_string(frameTicks) + " ms");
        }
    }

    EVENT_LOG("APP", "render loop ended");

    notificationCenter.removeObserver(_quitNotificationObserver);

    projectm_playlist_set_preset_switched_event_callback(_playlistHandle, nullptr, nullptr);
}

void RenderLoop::PollEvents()
{
    SDL_Event event;

    while (SDL_PollEvent(&event))
    {
        _projectMGui.ProcessInput(event);

        switch (event.type)
        {
            case SDL_MOUSEWHEEL:
                EVENT_LOG("MOUSE", std::string("wheel ") + (event.wheel.y > 0 ? "up" : "down") +
                                       (_projectMGui.WantsMouseInput() ? " (handled by UI)" : ""));

                if (!_projectMGui.WantsMouseInput())
                {
                    ScrollEvent(event.wheel);
                }

                break;

            case SDL_KEYDOWN:
                if (KeyBindings::Instance().CapturingAction() != KeyAction::None)
                {
                    // The shortcuts window is waiting for a key to assign.
                    EVENT_LOG("KEY", "down " + DescribeKeyEvent(event.key) + " (assigning to a shortcut)");

                    std::string message;
                    if (KeyBindings::Instance().CompleteCapture(event.key.keysym.sym, event.key.keysym.mod, message) && !message.empty())
                    {
                        Poco::NotificationCenter::defaultCenter().postNotification(new DisplayToastNotification(message));
                    }
                    break;
                }

                if (!_projectMGui.WantsKeyboardInput())
                {
                    KeyEvent(event.key, true);
                }
                else
                {
                    EVENT_LOG("KEY", "down " + DescribeKeyEvent(event.key) + " (handled by UI)");
                }
                break;

            case SDL_KEYUP:
                if (!_projectMGui.WantsKeyboardInput())
                {
                    KeyEvent(event.key, false);
                }
                break;

            case SDL_MOUSEBUTTONDOWN:
                EVENT_LOG("MOUSE", "button " + std::to_string(event.button.button) + " down at " +
                                       std::to_string(event.button.x) + "," + std::to_string(event.button.y) +
                                       (_projectMGui.WantsMouseInput() ? " (handled by UI)" : ""));

                if (!_projectMGui.WantsMouseInput())
                {
                    MouseDownEvent(event.button);
                }

                break;

            case SDL_MOUSEBUTTONUP:
                if (!_projectMGui.WantsMouseInput())
                {
                    MouseUpEvent(event.button);
                }

                break;

            case SDL_WINDOWEVENT:
                if (const char* description = DescribeWindowEvent(event.window.event))
                {
                    std::string text = description;
                    if (event.window.event == SDL_WINDOWEVENT_SIZE_CHANGED)
                    {
                        text += " to " + std::to_string(event.window.data1) + "x" + std::to_string(event.window.data2);
                    }
                    EVENT_LOG("WINDOW", text);
                }
                break;

            case SDL_DROPFILE: {
                char* droppedFilePath = event.drop.file;
                EVENT_LOG("DROP", std::string("file or folder dropped: ") + droppedFilePath);

                // first we want to get the config settings that are relevant ehre
                // namely skipToDropped and droppedFolderOverride
                // we can get them from the projectMWrapper, in the _projectMConfigView available on it
                bool skipToDropped = _userConfig->getBool("projectM.skipToDropped", true);
                bool droppedFolderOverride = _userConfig->getBool("projectM.droppedFolderOverride", false);


                bool shuffle = projectm_playlist_get_shuffle(_playlistHandle);
                if (shuffle && skipToDropped)
                {
                    // if shuffle is enabled, we disable it temporarily, so the dropped preset is played next
                    // if skipToDropped is false, we also keep shuffle enabled, as it doesn't matter since the current preset is unaffected
                    projectm_playlist_set_shuffle(_playlistHandle, false);
                }

                int index = projectm_playlist_get_position(_playlistHandle) + 1;

                do
                {
                    Poco::File droppedFile(droppedFilePath);
                    if (!droppedFile.isDirectory())
                    {
                        // handle dropped preset file
                        Poco::Path droppedFileP(droppedFilePath);
                        if (!droppedFile.exists() || (droppedFileP.getExtension() != "milk" && droppedFileP.getExtension() != "prjm"))
                        {
                            std::string toastMessage = std::string("Invalid preset file: ") + droppedFilePath;
                            Poco::NotificationCenter::defaultCenter().postNotification(new DisplayToastNotification(toastMessage));
                            poco_information_f1(_logger, "%s", toastMessage);
                            break; // exit the block and go to the shuffle check
                        }

                        if (projectm_playlist_insert_preset(_playlistHandle, droppedFilePath, index, true))
                        {
                            if (skipToDropped)
                            {
                                projectm_playlist_play_next(_playlistHandle, true);
                            }
                            poco_information_f1(_logger, "Added preset: %s", std::string(droppedFilePath));
                            // no need to toast single presets, as its obvious if a preset was loaded.
                        }
                    }
                    else
                    {
                        // handle dropped directory

                        // if droppedFolderOverride is enabled, we clear the playlist first
                        // current edge case: if the dropped directory is invalid or contains no presets, then it still clears the playlist
                        if (droppedFolderOverride)
                        {
                            projectm_playlist_clear(_playlistHandle);
                            index = 0;
                        }

                        uint32_t addedFilesCount = projectm_playlist_insert_path(_playlistHandle, droppedFilePath, index, true, true);
                        if (addedFilesCount > 0)
                        {
                            std::string toastMessage = "Added " + std::to_string(addedFilesCount) + " presets from " + droppedFilePath;
                            poco_information_f1(_logger, "%s", toastMessage);
                            if (skipToDropped || droppedFolderOverride)
                            {
                                // if skip to dropped is true, or if a folder was dropped and it overrode the playlist, we skip to the next preset
                                projectm_playlist_play_next(_playlistHandle, true);
                            }
                            Poco::NotificationCenter::defaultCenter().postNotification(new DisplayToastNotification(toastMessage));
                        }
                        else
                        {
                            std::string toastMessage = std::string("No presets found in: ") + droppedFilePath;
                            Poco::NotificationCenter::defaultCenter().postNotification(new DisplayToastNotification(toastMessage));
                            poco_information_f1(_logger, "%s", toastMessage);
                        }
                    }
                } while (false);

                if (shuffle && skipToDropped)
                {
                    projectm_playlist_set_shuffle(_playlistHandle, true);
                }

                SDL_free(droppedFilePath);
                break;
            }


            case SDL_QUIT:
                EVENT_LOG("APP", "quit requested by the system or window manager");
                _wantsToQuit = true;
                break;
        }
    }
}

void RenderLoop::CheckViewportSize()
{
    int renderWidth;
    int renderHeight;
    _sdlRenderingWindow.GetDrawableSize(renderWidth, renderHeight);

    if (renderWidth != _renderWidth || renderHeight != _renderHeight)
    {
        projectm_set_window_size(_projectMHandle, renderWidth, renderHeight);
        _renderWidth = renderWidth;
        _renderHeight = renderHeight;

        _projectMGui.UpdateFontSize();

        poco_debug_f2(_logger, "Resized rendering canvas to %?dx%?d.", renderWidth, renderHeight);
    }
}

void RenderLoop::KeyEvent(const SDL_KeyboardEvent& event, bool down)
{
    auto keyCode{event.keysym.sym};

    // Handle modifier keys and save state for use in other methods, e.g. mouse events
    switch (keyCode)
    {
        case SDLK_LCTRL:
        case SDLK_RCTRL:
            _keyStates._ctrlPressed = down;
            break;

        case SDLK_LSHIFT:
        case SDLK_RSHIFT:
            _keyStates._shiftPressed = down;
            break;

        case SDLK_LALT:
        case SDLK_RALT:
            _keyStates._altPressed = down;
            break;

        case SDLK_LGUI:
        case SDLK_RGUI:
            _keyStates._metaPressed = down;
            break;

        default:
            break;
    }

    if (!down)
    {
        return;
    }

    auto& keyBindings = KeyBindings::Instance();
    auto action = keyBindings.Lookup(keyCode, event.keysym.mod);

    if (action == KeyAction::None)
    {
        EVENT_LOG("KEY", "down " + DescribeKeyEvent(event));

#ifdef _DEBUG
        if (keyCode == SDLK_d)
        {
            // Write next rendered frame to file
            projectm_write_debug_image_on_next_frame(_projectMHandle, nullptr);
        }
#endif

        return;
    }

    // The "end" line is missing in the log if an action never returns, e.g. in a deadlock.
    const char* actionName = keyBindings.Info(action)._configKey;
    EVENT_LOG("KEY", "down " + DescribeKeyEvent(event) + " -> " + actionName);

    ExecuteAction(action);

    EVENT_LOG("ACTION", std::string(actionName) + " done");
}

void RenderLoop::ExecuteAction(KeyAction action)
{
    auto& notificationCenter{Poco::NotificationCenter::defaultCenter()};

    // Holding shift turns an immediate preset switch into a smooth transition.
    bool smoothTransition = _keyStates._shiftPressed;

    switch (action)
    {
        case KeyAction::ToggleUI:
            _projectMGui.Toggle();
            _sdlRenderingWindow.ShowCursor(_projectMGui.Visible());
            break;

        case KeyAction::ShowHelp:
            _projectMGui.Visible(true);
            _sdlRenderingWindow.ShowCursor(true);
            _projectMGui.ShowHelpWindow();
            break;

        case KeyAction::ShowSettings:
            _projectMGui.Visible(true);
            _sdlRenderingWindow.ShowCursor(true);
            _projectMGui.ShowSettingsWindow();
            break;

        case KeyAction::ShowPresetBrowser:
            _projectMGui.Visible(true);
            _sdlRenderingWindow.ShowCursor(true);
            _projectMGui.ShowPresetBrowser();
            break;

        case KeyAction::Quit:
            _wantsToQuit = true;
            break;

        case KeyAction::NextPreset:
            notificationCenter.postNotification(new PlaybackControlNotification(PlaybackControlNotification::Action::NextPreset, smoothTransition));
            break;

        case KeyAction::PreviousPreset:
            notificationCenter.postNotification(new PlaybackControlNotification(PlaybackControlNotification::Action::PreviousPreset, smoothTransition));
            break;

        case KeyAction::LastPreset:
            notificationCenter.postNotification(new PlaybackControlNotification(PlaybackControlNotification::Action::LastPreset, smoothTransition));
            break;

        case KeyAction::RandomPreset:
            notificationCenter.postNotification(new PlaybackControlNotification(PlaybackControlNotification::Action::RandomPreset, smoothTransition));
            break;

        case KeyAction::TogglePresetLock:
            notificationCenter.postNotification(new PlaybackControlNotification(PlaybackControlNotification::Action::TogglePresetLocked));
            break;

        case KeyAction::ToggleShuffle:
            notificationCenter.postNotification(new PlaybackControlNotification(PlaybackControlNotification::Action::ToggleShuffle));
            break;

        case KeyAction::ToggleFullscreen:
            _sdlRenderingWindow.ToggleFullscreen();
            break;

        case KeyAction::ToggleAspectCorrection: {
            bool aspectCorrectionEnabled = !projectm_get_aspect_correction(_projectMHandle);
            projectm_set_aspect_correction(_projectMHandle, aspectCorrectionEnabled);
            break;
        }

        case KeyAction::NextAudioDevice:
            _audioCapture.NextAudioDevice();
            break;

        case KeyAction::NextMonitor:
            _sdlRenderingWindow.NextDisplay();
            break;

        case KeyAction::BeatSensitivityUp:
            _projectMWrapper.ChangeBeatSensitivity(0.01f);
            break;

        case KeyAction::BeatSensitivityDown:
            _projectMWrapper.ChangeBeatSensitivity(-0.01f);
            break;

        case KeyAction::CopyPresetPath:
            _projectMWrapper.PresetFileNameToClipboard();
            break;

        case KeyAction::None:
            break;
    }
}

void RenderLoop::ScrollEvent(const SDL_MouseWheelEvent& event)
{
    // Wheel up is positive
    if (event.y > 0)
    {
        projectm_playlist_play_next(_playlistHandle, true);
    }
    // Wheel down is negative
    else if (event.y < 0)
    {
        projectm_playlist_play_previous(_playlistHandle, true);
    }
}

void RenderLoop::MouseDownEvent(const SDL_MouseButtonEvent& event)
{
    if (_projectMGui.WantsMouseInput())
    {
        return;
    }

    switch (event.button)
    {
        case SDL_BUTTON_LEFT:
            if (!_mouseDown && _keyStates._shiftPressed)
            {
                // ToDo: Improve this to differentiate between single click (add waveform) and drag (move waveform).
                int x;
                int y;
                int width;
                int height;

                _sdlRenderingWindow.GetDrawableSize(width, height);

                SDL_GetMouseState(&x, &y);

                // Scale those coordinates. libProjectM uses a scale of 0..1 instead of absolute pixel coordinates.
                float scaledX = (static_cast<float>(x) / static_cast<float>(width));
                float scaledY = (static_cast<float>(height - y) / static_cast<float>(height));

                // Add a new waveform.
                projectm_touch(_projectMHandle, scaledX, scaledY, 0, PROJECTM_TOUCH_TYPE_RANDOM);
                poco_debug_f2(_logger, "Added new random waveform at %?d,%?d", x, y);

                _mouseDown = true;
            }
            break;

        case SDL_BUTTON_RIGHT:
            if (!_keyStates.AnyPressed())
            {
                _sdlRenderingWindow.ToggleFullscreen();
            }
            break;

        case SDL_BUTTON_MIDDLE:
            projectm_touch_destroy_all(_projectMHandle);
            poco_debug(_logger, "Cleared all custom waveforms.");
            break;
    }
}

void RenderLoop::MouseUpEvent(const SDL_MouseButtonEvent& event)
{
    if (event.button == SDL_BUTTON_LEFT)
    {
        _mouseDown = false;
    }
}

void RenderLoop::QuitNotificationHandler(const Poco::AutoPtr<QuitNotification>& notification)
{
    _wantsToQuit = true;
}
