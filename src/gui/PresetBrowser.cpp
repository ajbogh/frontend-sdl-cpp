#include "PresetBrowser.h"

#include "EventLog.h"
#include "ProjectMGUI.h"
#include "ProjectMWrapper.h"

#include "imgui.h"

#include <Poco/Path.h>
#include <Poco/String.h>
#include <Poco/StringTokenizer.h>

#include <Poco/Util/Application.h>

#include <algorithm>

PresetBrowser::PresetBrowser(ProjectMGUI& gui)
    : _gui(gui)
    , _projectMWrapper(Poco::Util::Application::instance().getSubsystem<ProjectMWrapper>())
{
}

void PresetBrowser::Show()
{
    _visible = true;
    _scrollToCurrent = true;
    _focusSearch = true;
    ImGui::SetWindowFocus("###PresetBrowser");
}

void PresetBrowser::Draw()
{
    if (!_visible)
    {
        return;
    }

    auto playlist = _projectMWrapper.Playlist();
    if (playlist == nullptr)
    {
        return;
    }

    // The playlist changes if it is reloaded or if files are dropped on the window.
    uint32_t playlistSize = projectm_playlist_size(playlist);
    if (!_presetsLoaded || playlistSize != _loadedPlaylistSize || _projectMWrapper.PlaylistGeneration() != _loadedPlaylistGeneration)
    {
        LoadPresets();
    }

    if (_filterChanged)
    {
        ApplyFilter();
    }

    uint32_t currentPlaylistIndex = projectm_playlist_get_position(playlist);

    ImGui::SetNextWindowSize(ImVec2(1100, 650), ImGuiCond_FirstUseEver);
    if (ImGui::Begin("Preset Browser###PresetBrowser", &_visible, ImGuiWindowFlags_NoCollapse))
    {
        if (_focusSearch)
        {
            ImGui::SetKeyboardFocusHere();
            _focusSearch = false;
        }
        ImGui::SetNextItemWidth(ImGui::GetFontSize()*18.0f);
        if (ImGui::InputTextWithHint("##search", "Search name or folder", _searchBuffer, sizeof(_searchBuffer)))
        {
            _filterChanged = true;
        }

        ImGui::SameLine();
        if (ImGui::Button("Clear"))
        {
            _searchBuffer[0] = '\0';
            _selectedFolder.clear();
            _filterChanged = true;
        }

        ImGui::SameLine();
        bool aiDreamsOnly = _projectMWrapper.AiDreamsOnly();
        if (ImGui::Checkbox("AI Dreams", &aiDreamsOnly))
        {
            EVENT_LOG("BROWSER", std::string("AI Dreams switched ") + (aiDreamsOnly ? "on" : "off"));
            _projectMWrapper.AiDreamsOnly(aiDreamsOnly);
            // Start with the complete list, a search for something else would hide the dreams.
            _searchBuffer[0] = '\0';
            _selectedFolder.clear();
            _scrollToCurrent = true;
        }
        if (ImGui::IsItemHovered())
        {
            ImGui::SetTooltip("%s", "Only load the AI-made presets from the \"dreams\" folder.\n"
                                    "Shuffle and next/previous then stay within those presets as well.");
        }

        ImGui::SameLine();
        if (ImGui::Button("Show Playing"))
        {
            // The playing preset may be hidden by the current search or folder selection.
            _searchBuffer[0] = '\0';
            _selectedFolder.clear();
            _filterChanged = true;
            _scrollToCurrent = true;
        }

        ImGui::SameLine();
        ImGui::Text("%d of %d", static_cast<int>(_filteredPresets.size()), static_cast<int>(_presets.size()));

        ImGui::Separator();

        // Folder tree on the left, presets on the right.
        if (ImGui::BeginChild("Folders", ImVec2(ImGui::GetFontSize()*16.0f, 0.0f), true))
        {
            DrawFolder("All Presets", _rootFolder, true);
        }
        ImGui::EndChild();

        ImGui::SameLine();

        if (ImGui::BeginChild("Presets", ImVec2(0.0f, 0.0f), false))
        {
            if (_filterChanged)
            {
                // The folder tree changed the selection during this frame.
                ApplyFilter();
            }
            DrawPresetList(currentPlaylistIndex);
        }
        ImGui::EndChild();
    }
    ImGui::End();
}

void PresetBrowser::LoadPresets()
{
    auto playlist = _projectMWrapper.Playlist();

    _presets.clear();
    _rootFolder = Folder{};

    uint32_t playlistSize = projectm_playlist_size(playlist);
    _loadedPlaylistSize = playlistSize;
    _loadedPlaylistGeneration = _projectMWrapper.PlaylistGeneration();
    _presetsLoaded = true;
    _filterChanged = true;

    char** items = projectm_playlist_items(playlist, 0, playlistSize);
    if (items == nullptr)
    {
        return;
    }

    std::vector<std::string> directories;
    _presets.reserve(playlistSize);
    directories.reserve(playlistSize);
    for (uint32_t index = 0; index < playlistSize && items[index] != nullptr; index++)
    {
        Preset preset;
        preset._playlistIndex = index;
        preset._path = items[index];

        // Accept both kinds of separators, as playlists can contain either on Windows.
        auto separator = preset._path.find_last_of("/\\");
        std::string fileName = separator == std::string::npos ? preset._path : preset._path.substr(separator + 1);
        directories.push_back(separator == std::string::npos ? std::string() : preset._path.substr(0, separator));
        std::replace(directories.back().begin(), directories.back().end(), '\\', '/');

        auto extension = fileName.find_last_of('.');
        preset._name = extension == std::string::npos ? fileName : fileName.substr(0, extension);

        _presets.push_back(std::move(preset));
    }
    projectm_playlist_free_string_array(items);

    // Folders are displayed relative to the deepest directory which contains all presets.
    std::string base = directories.empty() ? std::string() : directories.front();
    for (const auto& directory : directories)
    {
        while (!base.empty() && !(directory.compare(0, base.size(), base) == 0 && (directory.size() == base.size() || directory[base.size()] == '/')))
        {
            auto separator = base.find_last_of('/');
            base = separator == std::string::npos ? std::string() : base.substr(0, separator);
        }
    }

    for (size_t index = 0; index < _presets.size(); index++)
    {
        auto& preset = _presets[index];
        std::string folder = directories[index].substr(base.size());
        if (!folder.empty() && folder.front() == '/')
        {
            folder.erase(0, 1);
        }
        preset._folder = folder;
        preset._searchText = Poco::toLower(folder + "/" + preset._name);

        // Count the preset in its folder and all parent folders.
        Folder* node = &_rootFolder;
        node->_presetCount++;
        Poco::StringTokenizer parts(folder, "/", Poco::StringTokenizer::TOK_IGNORE_EMPTY);
        std::string path;
        for (const auto& part : parts)
        {
            path += (path.empty() ? "" : "/") + part;
            node = &node->_children[part];
            node->_path = path;
            node->_presetCount++;
        }
    }

    std::sort(_presets.begin(), _presets.end(), [](const Preset& left, const Preset& right) {
        int folderOrder = Poco::icompare(left._folder, right._folder);
        if (folderOrder != 0)
        {
            return folderOrder < 0;
        }
        int nameOrder = Poco::icompare(left._name, right._name);
        if (nameOrder != 0)
        {
            return nameOrder < 0;
        }
        return left._playlistIndex < right._playlistIndex;
    });
}

void PresetBrowser::ApplyFilter()
{
    _filterChanged = false;
    _filteredPresets.clear();

    // Every word of the search text has to appear somewhere in the folder or name.
    std::string searchText = Poco::toLower(std::string(_searchBuffer));
    Poco::StringTokenizer terms(searchText, " ", Poco::StringTokenizer::TOK_IGNORE_EMPTY | Poco::StringTokenizer::TOK_TRIM);

    for (size_t index = 0; index < _presets.size(); index++)
    {
        const auto& preset = _presets[index];

        if (!_selectedFolder.empty())
        {
            bool inFolder = preset._folder.compare(0, _selectedFolder.size(), _selectedFolder) == 0 &&
                            (preset._folder.size() == _selectedFolder.size() || preset._folder[_selectedFolder.size()] == '/');
            if (!inFolder)
            {
                continue;
            }
        }

        bool matches = true;
        for (const auto& term : terms)
        {
            if (preset._searchText.find(term) == std::string::npos)
            {
                matches = false;
                break;
            }
        }

        if (matches)
        {
            _filteredPresets.push_back(index);
        }
    }
}

void PresetBrowser::DrawFolder(const std::string& label, const Folder& folder, bool isRoot)
{
    ImGuiTreeNodeFlags flags = ImGuiTreeNodeFlags_OpenOnArrow | ImGuiTreeNodeFlags_SpanAvailWidth;
    if (folder._children.empty())
    {
        flags |= ImGuiTreeNodeFlags_Leaf;
    }
    if (isRoot)
    {
        flags |= ImGuiTreeNodeFlags_DefaultOpen;
    }
    if (folder._path == _selectedFolder)
    {
        flags |= ImGuiTreeNodeFlags_Selected;
    }

    // The ID only depends on the folder, so the node stays open when the count in the label changes.
    bool open = ImGui::TreeNodeEx(isRoot ? "/" : folder._path.c_str(), flags, "%s (%d)", label.c_str(), static_cast<int>(folder._presetCount));

    if (ImGui::IsItemClicked() && !ImGui::IsItemToggledOpen() && _selectedFolder != folder._path)
    {
        _selectedFolder = folder._path;
        _filterChanged = true;
    }

    if (open)
    {
        for (const auto& child : folder._children)
        {
            DrawFolder(child.first, child.second, false);
        }
        ImGui::TreePop();
    }
}

void PresetBrowser::DrawPresetList(uint32_t currentPlaylistIndex)
{
    constexpr ImGuiTableFlags tableFlags = ImGuiTableFlags_RowBg | ImGuiTableFlags_ScrollY | ImGuiTableFlags_Resizable | ImGuiTableFlags_BordersInnerV;

    if (_filteredPresets.empty())
    {
        ImGui::TextDisabled("%s", _presets.empty() ? "The playlist is empty." : "No presets match.");
        return;
    }

    if (!ImGui::BeginTable("Preset List", 2, tableFlags))
    {
        return;
    }

    ImGui::TableSetupScrollFreeze(0, 1);
    ImGui::TableSetupColumn("Preset", ImGuiTableColumnFlags_WidthStretch, 0.65f);
    ImGui::TableSetupColumn("Folder", ImGuiTableColumnFlags_WidthStretch, 0.35f);
    ImGui::TableHeadersRow();

    if (_scrollToCurrent)
    {
        _scrollToCurrent = false;
        for (size_t row = 0; row < _filteredPresets.size(); row++)
        {
            if (_presets[_filteredPresets[row]]._playlistIndex == currentPlaylistIndex)
            {
                float rowHeight = ImGui::GetTextLineHeightWithSpacing();
                ImGui::SetScrollY(std::max(0.0f, static_cast<float>(row)*rowHeight - ImGui::GetWindowHeight()*0.4f));
                break;
            }
        }
    }

    // Only the visible rows are submitted, which keeps a list of many thousand presets fast.
    ImGuiListClipper clipper;
    clipper.Begin(static_cast<int>(_filteredPresets.size()));
    while (clipper.Step())
    {
        for (int row = clipper.DisplayStart; row < clipper.DisplayEnd; row++)
        {
            const auto& preset = _presets[_filteredPresets[static_cast<size_t>(row)]];
            bool playing = preset._playlistIndex == currentPlaylistIndex;

            ImGui::PushID(static_cast<int>(preset._playlistIndex));
            ImGui::TableNextRow();

            ImGui::TableSetColumnIndex(0);
            if (ImGui::Selectable(preset._name.c_str(), playing, ImGuiSelectableFlags_SpanAllColumns))
            {
                EVENT_LOG("BROWSER", "selected playlist index " + std::to_string(preset._playlistIndex) + ": " + preset._path);
                projectm_playlist_set_position(_projectMWrapper.Playlist(), preset._playlistIndex, true);
            }
            if (ImGui::IsItemHovered())
            {
                ImGui::SetTooltip("%s", preset._path.c_str());
            }

            ImGui::TableSetColumnIndex(1);
            ImGui::TextDisabled("%s", preset._folder.c_str());

            ImGui::PopID();
        }
    }

    ImGui::EndTable();
}
