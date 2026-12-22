#pragma once

#include <string>
#include <tuple>
#include <vector>

class HelpWindow
{
public:
    /**
     * @brief Displays the help window.
     */
    void Show();

    /**
     * @brief Draws the help window.
     */
    void Draw();

private:
    void FillCommandLineArgumentTable();

    /**
     * @brief Draws the tab with the editable keyboard shortcuts and the fixed mouse controls.
     */
    void DrawKeyboardShortcutsTab();

    /**
     * @brief Draws the tab with the debug mode switch.
     */
    void DrawDebuggingTab();

    bool _visible{false}; //!< window visibility flag.

    using CommandLineArgument = std::tuple<std::string, std::string, std::string>;

    std::vector<CommandLineArgument> _commandLineArguments; //!< Command line argument help. Similar to running the application with --help.
    std::string _statusMessage; //!< Result of the last shortcut change.
};
