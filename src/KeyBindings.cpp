#include "KeyBindings.h"

#include "EventLog.h"

#include <Poco/Logger.h>
#include <Poco/String.h>

#include <Poco/Util/PropertyFileConfiguration.h>

namespace {

bool IsModifierKey(SDL_Keycode key)
{
    switch (key)
    {
        case SDLK_LCTRL:
        case SDLK_RCTRL:
        case SDLK_LSHIFT:
        case SDLK_RSHIFT:
        case SDLK_LALT:
        case SDLK_RALT:
        case SDLK_LGUI:
        case SDLK_RGUI:
        case SDLK_MODE:
        case SDLK_CAPSLOCK:
        case SDLK_NUMLOCKCLEAR:
        case SDLK_SCROLLLOCK:
            return true;

        default:
            return false;
    }
}

bool ConsumePrefix(std::string& text, const std::string& prefix)
{
    if (text.size() > prefix.size() && Poco::icompare(text, 0, prefix.size(), prefix) == 0)
    {
        text.erase(0, prefix.size());
        return true;
    }
    return false;
}

} // namespace

std::string KeyBinding::ToString() const
{
    if (!Assigned())
    {
        return "None";
    }

    std::string text;
    if (_ctrl)
    {
        text += "Ctrl+";
    }
    if (_alt)
    {
        text += "Alt+";
    }

    const char* keyName = SDL_GetKeyName(_key);
    if (keyName == nullptr || keyName[0] == '\0')
    {
        return "None";
    }

    return text + keyName;
}

bool KeyBinding::FromString(const std::string& text, KeyBinding& binding)
{
    std::string remaining = Poco::trim(text);

    if (remaining.empty() || Poco::icompare(remaining, "None") == 0)
    {
        binding = KeyBinding{};
        return true;
    }

    KeyBinding parsed;
    // Modifiers are only accepted as prefixes, so keys with a "+" in their name still work.
    bool foundModifier = true;
    while (foundModifier)
    {
        foundModifier = false;
        if (ConsumePrefix(remaining, "Ctrl+") || ConsumePrefix(remaining, "Cmd+"))
        {
            parsed._ctrl = true;
            foundModifier = true;
        }
        if (ConsumePrefix(remaining, "Alt+"))
        {
            parsed._alt = true;
            foundModifier = true;
        }
    }

    parsed._key = SDL_GetKeyFromName(remaining.c_str());
    if (parsed._key == SDLK_UNKNOWN || IsModifierKey(parsed._key))
    {
        return false;
    }

    binding = parsed;
    return true;
}

KeyBindings& KeyBindings::Instance()
{
    static KeyBindings instance;
    return instance;
}

KeyBindings::KeyBindings()
{
    // Order is the display order in the UI. Each KeyAction must appear exactly once.
    _actions = {
        {KeyAction::ToggleUI, "toggleUI", "Toggle Menu/UI", {SDLK_ESCAPE, false, false}, false},
        {KeyAction::ShowHelp, "showHelp", "Show Keyboard Shortcuts", {SDLK_F1, false, false}, false},
        {KeyAction::ShowSettings, "showSettings", "Show Settings", {SDLK_s, true, false}, false},
        {KeyAction::ShowPresetBrowser, "showPresetBrowser", "Show Preset Browser", {SDLK_b, false, false}, false},
        {KeyAction::Quit, "quit", "Quit projectM", {SDLK_q, true, false}, false},
        {KeyAction::NextPreset, "nextPreset", "Next Preset in Playlist", {SDLK_n, false, false}, true},
        {KeyAction::PreviousPreset, "previousPreset", "Previous Preset in Playlist", {SDLK_p, false, false}, true},
        {KeyAction::LastPreset, "lastPreset", "Last Played Preset (Back)", {SDLK_BACKSPACE, false, false}, true},
        {KeyAction::RandomPreset, "randomPreset", "Random Preset", {SDLK_r, false, false}, true},
        {KeyAction::TogglePresetLock, "togglePresetLock", "Lock Current Preset", {SDLK_SPACE, false, false}, false},
        {KeyAction::ToggleShuffle, "toggleShuffle", "Toggle Shuffle", {SDLK_y, false, false}, false},
        {KeyAction::ToggleFullscreen, "toggleFullscreen", "Toggle Fullscreen", {SDLK_f, true, false}, false},
        {KeyAction::ToggleAspectCorrection, "toggleAspectCorrection", "Toggle Aspect Correction", {SDLK_a, false, false}, false},
        {KeyAction::NextAudioDevice, "nextAudioDevice", "Next Audio Input Device", {SDLK_i, true, false}, false},
        {KeyAction::NextMonitor, "nextMonitor", "Move to Next Monitor", {SDLK_m, true, false}, false},
        {KeyAction::BeatSensitivityUp, "beatSensitivityUp", "Increase Beat Sensitivity by 1%", {SDLK_UP, false, false}, false},
        {KeyAction::BeatSensitivityDown, "beatSensitivityDown", "Decrease Beat Sensitivity by 1%", {SDLK_DOWN, false, false}, false},
        {KeyAction::CopyPresetPath, "copyPresetPath", "Copy Current Preset Path to Clipboard", {SDLK_c, true, false}, false},
    };

    _bindings.resize(static_cast<size_t>(KeyAction::None));
    for (const auto& info : _actions)
    {
        _bindings[static_cast<size_t>(info._action)] = info._defaultBinding;
    }
}

void KeyBindings::Load(const Poco::Util::AbstractConfiguration& config,
                       Poco::AutoPtr<Poco::Util::AbstractConfiguration> userConfig,
                       std::string userConfigFile)
{
    auto& logger = Poco::Logger::get("KeyBindings");

    _userConfig = std::move(userConfig);
    _userConfigFile = std::move(userConfigFile);

    for (const auto& info : _actions)
    {
        KeyBinding binding = info._defaultBinding;
        std::string configKey = std::string("keys.") + info._configKey;

        if (config.has(configKey))
        {
            std::string value = config.getString(configKey);
            if (!KeyBinding::FromString(value, binding))
            {
                poco_warning_f2(logger, R"(Invalid key "%s" for %s, using the default.)", value, configKey);
                binding = info._defaultBinding;
            }
        }

        _bindings[static_cast<size_t>(info._action)] = binding;
    }

    // Resolve duplicates from hand-edited files: the first action in the list keeps the key.
    for (size_t first = 0; first < _actions.size(); first++)
    {
        auto& firstBinding = _bindings[static_cast<size_t>(_actions[first]._action)];
        if (!firstBinding.Assigned())
        {
            continue;
        }

        for (size_t second = first + 1; second < _actions.size(); second++)
        {
            auto& secondBinding = _bindings[static_cast<size_t>(_actions[second]._action)];
            if (secondBinding == firstBinding)
            {
                poco_warning_f3(logger, R"(Key "%s" is assigned to both keys.%s and keys.%s, removing it from the latter.)",
                                firstBinding.ToString(), std::string(_actions[first]._configKey), std::string(_actions[second]._configKey));
                secondBinding = KeyBinding{};
            }
        }
    }

    // The UI must stay reachable, as it is the only place to fix the bindings.
    auto& toggleBinding = _bindings[static_cast<size_t>(KeyAction::ToggleUI)];
    if (!toggleBinding.Assigned())
    {
        poco_warning(logger, "No key assigned to keys.toggleUI, using the default.");
        toggleBinding = Info(KeyAction::ToggleUI)._defaultBinding;
        for (const auto& info : _actions)
        {
            auto& binding = _bindings[static_cast<size_t>(info._action)];
            if (info._action != KeyAction::ToggleUI && binding == toggleBinding)
            {
                binding = KeyBinding{};
            }
        }
    }

    for (const auto& info : _actions)
    {
        EVENT_LOG("KEYMAP", std::string(info._configKey) + " = " + Get(info._action).ToString());
    }
}

const std::vector<KeyBindings::ActionInfo>& KeyBindings::Actions() const
{
    return _actions;
}

const KeyBindings::ActionInfo& KeyBindings::Info(KeyAction action) const
{
    for (const auto& info : _actions)
    {
        if (info._action == action)
        {
            return info;
        }
    }

    poco_bugcheck_msg("Unknown key action");
    return _actions.front();
}

KeyBinding KeyBindings::Get(KeyAction action) const
{
    return _bindings.at(static_cast<size_t>(action));
}

std::string KeyBindings::Label(KeyAction action) const
{
    auto binding = Get(action);
    return binding.Assigned() ? binding.ToString() : std::string();
}

KeyBinding KeyBindings::BindingFromEvent(SDL_Keycode key, Uint16 modifiers)
{
    KeyBinding binding;
    binding._key = key;
    binding._ctrl = (modifiers & (KMOD_CTRL | KMOD_GUI)) != 0;
    binding._alt = (modifiers & KMOD_ALT) != 0;
    return binding;
}

KeyAction KeyBindings::Lookup(SDL_Keycode key, Uint16 modifiers) const
{
    if (key == SDLK_UNKNOWN)
    {
        return KeyAction::None;
    }

    auto pressed = BindingFromEvent(key, modifiers);
    for (const auto& info : _actions)
    {
        if (_bindings[static_cast<size_t>(info._action)] == pressed)
        {
            return info._action;
        }
    }

    return KeyAction::None;
}

bool KeyBindings::Set(KeyAction action, const KeyBinding& binding, std::string& message)
{
    const auto& info = Info(action);

    if (action == KeyAction::ToggleUI && !binding.Assigned())
    {
        message = std::string("\"") + info._description + "\" always needs a key.";
        return false;
    }

    KeyAction conflictingAction = KeyAction::None;
    if (binding.Assigned())
    {
        for (const auto& other : _actions)
        {
            if (other._action != action && _bindings[static_cast<size_t>(other._action)] == binding)
            {
                conflictingAction = other._action;
                break;
            }
        }
    }

    if (conflictingAction == KeyAction::ToggleUI)
    {
        message = binding.ToString() + " is used by \"" + Info(KeyAction::ToggleUI)._description + "\". Change that one first.";
        return false;
    }

    message = std::string(info._description) + ": " + binding.ToString();

    if (conflictingAction != KeyAction::None)
    {
        _bindings[static_cast<size_t>(conflictingAction)] = KeyBinding{};
        Store(conflictingAction);
        message += std::string(" (removed from \"") + Info(conflictingAction)._description + "\")";
    }

    _bindings[static_cast<size_t>(action)] = binding;
    Store(action);
    Save();

    EVENT_LOG("KEYMAP", "changed: " + message);

    return true;
}

bool KeyBindings::Reset(KeyAction action, std::string& message)
{
    return Set(action, Info(action)._defaultBinding, message);
}

void KeyBindings::ResetAll()
{
    for (const auto& info : _actions)
    {
        _bindings[static_cast<size_t>(info._action)] = info._defaultBinding;
        Store(info._action);
    }
    Save();

    EVENT_LOG("KEYMAP", "all keys reset to defaults");
}

bool KeyBindings::IsCustomized(KeyAction action) const
{
    return !(Get(action) == Info(action)._defaultBinding);
}

void KeyBindings::BeginCapture(KeyAction action)
{
    _capturingAction = action;
    EVENT_LOG("KEYMAP", std::string("waiting for a new key for ") + Info(action)._configKey);
}

void KeyBindings::CancelCapture()
{
    if (_capturingAction != KeyAction::None)
    {
        EVENT_LOG("KEYMAP", "key change cancelled");
    }
    _capturingAction = KeyAction::None;
}

KeyAction KeyBindings::CapturingAction() const
{
    return _capturingAction;
}

bool KeyBindings::CompleteCapture(SDL_Keycode key, Uint16 modifiers, std::string& message)
{
    message.clear();

    if (_capturingAction == KeyAction::None)
    {
        return true;
    }

    if (key == SDLK_UNKNOWN || IsModifierKey(key))
    {
        return false;
    }

    auto action = _capturingAction;
    _capturingAction = KeyAction::None;

    // Escape without modifiers always cancels, so a mistaken click on "Change" is harmless.
    if (key == SDLK_ESCAPE && (modifiers & (KMOD_CTRL | KMOD_GUI | KMOD_ALT)) == 0 &&
        !(Get(action) == BindingFromEvent(key, modifiers)))
    {
        EVENT_LOG("KEYMAP", "key change cancelled");
        message = "Key change cancelled.";
        return true;
    }

    Set(action, BindingFromEvent(key, modifiers), message);
    return true;
}

void KeyBindings::Store(KeyAction action)
{
    if (!_userConfig)
    {
        return;
    }

    std::string configKey = std::string("keys.") + Info(action)._configKey;
    if (IsCustomized(action))
    {
        _userConfig->setString(configKey, Get(action).ToString());
    }
    else if (_userConfig->has(configKey))
    {
        _userConfig->remove(configKey);
    }
}

void KeyBindings::Save()
{
    if (!_userConfig || _userConfigFile.empty())
    {
        return;
    }

    auto propertyFile = _userConfig.cast<Poco::Util::PropertyFileConfiguration>();
    if (propertyFile.isNull())
    {
        return;
    }

    try
    {
        propertyFile->save(_userConfigFile);
    }
    catch (Poco::Exception& ex)
    {
        poco_error_f1(Poco::Logger::get("KeyBindings"), "Failed to save key bindings: %s", ex.displayText());
    }
}
