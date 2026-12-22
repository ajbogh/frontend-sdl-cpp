#pragma once

#include <SDL2/SDL.h>

#include <Poco/Util/AbstractConfiguration.h>

#include <string>
#include <vector>

/**
 * @brief All actions which can be triggered by a keyboard shortcut.
 */
enum class KeyAction
{
    ToggleUI,
    ShowHelp,
    ShowSettings,
    ShowPresetBrowser,
    Quit,
    NextPreset,
    PreviousPreset,
    LastPreset,
    RandomPreset,
    TogglePresetLock,
    ToggleShuffle,
    ToggleFullscreen,
    ToggleAspectCorrection,
    NextAudioDevice,
    NextMonitor,
    BeatSensitivityUp,
    BeatSensitivityDown,
    CopyPresetPath,
    None //!< Not an action. Used as "no result" marker and must stay the last entry.
};

/**
 * @brief A single key with optional modifiers.
 *
 * The shift key is never part of a binding. It modifies the preset switching actions instead,
 * turning an immediate switch into a smooth transition.
 */
struct KeyBinding {
    SDL_Keycode _key{SDLK_UNKNOWN}; //!< The key, or SDLK_UNKNOWN if no key is assigned.
    bool _ctrl{false}; //!< Control (or command/meta) key needs to be held.
    bool _alt{false}; //!< Alt key needs to be held.

    bool Assigned() const
    {
        return _key != SDLK_UNKNOWN;
    }

    bool operator==(const KeyBinding& other) const
    {
        return _key == other._key && _ctrl == other._ctrl && _alt == other._alt;
    }

    /**
     * @brief Returns the binding in its display and configuration file form, e.g. "Ctrl+F".
     * @return The binding as a string, or "None" if no key is assigned.
     */
    std::string ToString() const;

    /**
     * @brief Parses a binding from its string form.
     * @param text The string to parse, e.g. "Ctrl+Alt+F1" or "None".
     * @param binding Receives the parsed binding.
     * @return true if the string was valid, false if not. The binding is unchanged in that case.
     */
    static bool FromString(const std::string& text, KeyBinding& binding);
};

/**
 * @brief Manages the mapping of keyboard shortcuts to actions.
 *
 * Shortcuts are read from the "keys.<action>" configuration properties and fall back to built-in
 * defaults. Changes are written to the user configuration file immediately.
 */
class KeyBindings
{
public:
    struct ActionInfo {
        KeyAction _action; //!< The action.
        const char* _configKey; //!< Name of the action in the configuration file, without the "keys." prefix.
        const char* _description; //!< Description displayed in the UI.
        KeyBinding _defaultBinding; //!< Built-in default shortcut.
        bool _shiftForSmooth; //!< true if holding shift changes the action to a smooth preset transition.
    };

    /**
     * @brief Returns the application-wide key bindings instance.
     * @return The key bindings instance.
     */
    static KeyBindings& Instance();

    /**
     * @brief Loads all bindings from the given configuration.
     * @param config The effective application configuration.
     * @param userConfig The user configuration layer which receives changes.
     * @param userConfigFile The file the user configuration is saved to. Can be empty.
     */
    void Load(const Poco::Util::AbstractConfiguration& config,
              Poco::AutoPtr<Poco::Util::AbstractConfiguration> userConfig,
              std::string userConfigFile);

    /**
     * @brief Returns the list of all actions in display order.
     * @return The action list.
     */
    const std::vector<ActionInfo>& Actions() const;

    /**
     * @brief Returns the static information of an action.
     * @param action The action. Must not be KeyAction::None.
     * @return The action information.
     */
    const ActionInfo& Info(KeyAction action) const;

    /**
     * @brief Returns the current binding of an action.
     * @param action The action to look up.
     * @return The current binding. Can be unassigned.
     */
    KeyBinding Get(KeyAction action) const;

    /**
     * @brief Returns the current shortcut of an action as a display string.
     * @param action The action to look up.
     * @return The shortcut text, or an empty string if no key is assigned.
     */
    std::string Label(KeyAction action) const;

    /**
     * @brief Finds the action bound to a key press.
     * @param key The pressed key.
     * @param modifiers The SDL modifier state of the key event.
     * @return The bound action, or KeyAction::None.
     */
    KeyAction Lookup(SDL_Keycode key, Uint16 modifiers) const;

    /**
     * @brief Assigns a new binding to an action and saves it.
     *
     * If another action already uses this binding, that action loses its shortcut. The only
     * exception is the UI toggle, which can't be taken away as the UI would become unreachable.
     *
     * @param action The action to change.
     * @param binding The new binding.
     * @param message Receives a short text describing the result, suitable for display.
     * @return true if the binding was changed, false if it was rejected.
     */
    bool Set(KeyAction action, const KeyBinding& binding, std::string& message);

    /**
     * @brief Resets a single action to its default binding.
     * @param action The action to reset.
     * @param message Receives a short text describing the result, suitable for display.
     * @return true if the binding was reset, false if the default is in use elsewhere and can't be taken.
     */
    bool Reset(KeyAction action, std::string& message);

    /**
     * @brief Resets all actions to their default bindings.
     */
    void ResetAll();

    /**
     * @brief Returns whether a binding differs from its default.
     * @param action The action to check.
     * @return true if the current binding is not the default one.
     */
    bool IsCustomized(KeyAction action) const;

    /**
     * @brief Starts waiting for a key press which is then assigned to the given action.
     * @param action The action to assign the next key press to.
     */
    void BeginCapture(KeyAction action);

    /**
     * @brief Stops waiting for a key press without changing anything.
     */
    void CancelCapture();

    /**
     * @brief Returns the action waiting for a key press.
     * @return The action being rebound, or KeyAction::None.
     */
    KeyAction CapturingAction() const;

    /**
     * @brief Feeds a key press into a running capture.
     * @param key The pressed key.
     * @param modifiers The SDL modifier state of the key event.
     * @param message Receives a short text describing the result, or stays empty if the key was a modifier.
     * @return true if the capture has ended, false if it is still waiting (e.g. only a modifier was pressed).
     */
    bool CompleteCapture(SDL_Keycode key, Uint16 modifiers, std::string& message);

    /**
     * @brief Converts SDL modifier flags into the modifier part of a binding.
     * @param key The pressed key.
     * @param modifiers The SDL modifier state of the key event.
     * @return The resulting binding.
     */
    static KeyBinding BindingFromEvent(SDL_Keycode key, Uint16 modifiers);

private:
    KeyBindings();

    void Store(KeyAction action);

    void Save();

    std::vector<ActionInfo> _actions; //!< Static action list.
    std::vector<KeyBinding> _bindings; //!< Current bindings, indexed by action.

    Poco::AutoPtr<Poco::Util::AbstractConfiguration> _userConfig; //!< User configuration layer receiving changes.
    std::string _userConfigFile; //!< File the user configuration is saved to.

    KeyAction _capturingAction{KeyAction::None}; //!< Action currently waiting for a key press.
};
