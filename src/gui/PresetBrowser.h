#pragma once

#include <cstdint>
#include <map>
#include <string>
#include <vector>

class ProjectMGUI;
class ProjectMWrapper;

/**
 * @brief A window listing all presets in the playlist, with a folder tree and a search box.
 *
 * Clicking a preset plays it immediately.
 */
class PresetBrowser
{
public:
    explicit PresetBrowser(ProjectMGUI& gui);

    /**
     * @brief Displays the preset browser window.
     */
    void Show();

    /**
     * @brief Draws the preset browser window.
     */
    void Draw();

private:
    struct Preset {
        uint32_t _playlistIndex{0}; //!< Position of the preset in the playlist.
        std::string _name; //!< File name without the extension.
        std::string _folder; //!< Folder relative to the common base of all presets, without leading or trailing slash.
        std::string _path; //!< Full path and file name.
        std::string _searchText; //!< Lower-case folder and name, used for searching.
    };

    struct Folder {
        std::string _path; //!< Folder path relative to the common base.
        size_t _presetCount{0}; //!< Number of presets in this folder and all folders below it.
        std::map<std::string, Folder> _children; //!< Subfolders by name.
    };

    /**
     * @brief Reads the playlist and rebuilds the preset list and folder tree.
     */
    void LoadPresets();

    /**
     * @brief Rebuilds the list of presets matching the selected folder and the search text.
     */
    void ApplyFilter();

    void DrawFolder(const std::string& label, const Folder& folder, bool isRoot);

    void DrawPresetList(uint32_t currentPlaylistIndex);

    ProjectMGUI& _gui; //!< Reference to the projectM GUI instance.
    ProjectMWrapper& _projectMWrapper; //!< Reference to the projectM wrapper subsystem.

    bool _visible{false}; //!< Window visibility flag.

    std::vector<Preset> _presets; //!< All presets, sorted by folder and name.
    std::vector<size_t> _filteredPresets; //!< Indices into _presets of those currently listed.
    Folder _rootFolder; //!< The folder tree.

    char _searchBuffer[256]{}; //!< Text in the search box.
    std::string _selectedFolder; //!< Relative path of the folder selected in the tree. Empty for all presets.

    uint32_t _loadedPlaylistSize{0}; //!< Playlist size when the preset list was last built.
    unsigned int _loadedPlaylistGeneration{0}; //!< Playlist generation when the preset list was last built.
    bool _presetsLoaded{false}; //!< false until the preset list was built for the first time.
    bool _filterChanged{true}; //!< true if the filtered list needs to be rebuilt.
    bool _scrollToCurrent{false}; //!< true if the list should scroll to the playing preset on the next frame.
    bool _focusSearch{false}; //!< true if the search box should receive keyboard focus on the next frame.
};
