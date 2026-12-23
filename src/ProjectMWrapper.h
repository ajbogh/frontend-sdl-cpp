#pragma once

#include "notifications/AudioDataAvailableNotification.h"
#include "notifications/PlaybackControlNotification.h"

#include <projectM-4/projectM.h>
#include <projectM-4/playlist.h>

#include <Poco/Logger.h>
#include <Poco/NObserver.h>

#include <Poco/Util/AbstractConfiguration.h>
#include <Poco/Util/Subsystem.h>

#include <atomic>
#include <memory>

class ProjectMWrapper : public Poco::Util::Subsystem
{
public:
    const char* name() const override;

    void initialize(Poco::Util::Application& app) override;

    void uninitialize() override;

    /**
     * Returns the projectM instance handle.
     * @return The projectM instance handle used to call API functions.
     */
    projectm_handle ProjectM() const;

    /**
     * Returns the playlist handle.
     * @return The plaslist handle.
     */
    projectm_playlist_handle Playlist() const;

    /**
     * Renders a single projectM frame.
     */
    void RenderFrame();

    /**
     * @brief Returns the targeted FPS value.
     * @return The user-configured target FPS. Can be 0, which means unlimited.
     */
    int TargetFPS();

    /**
     * @brief Updates projectM with the current, actual FPS value.
     * @param fps The current FPS value.
     */
    void UpdateRealFPS(float fps);

    /**
     * @brief If splash is disabled, shows the initial preset.
     * If shuffle is on, a random preset will be picked. Otherwise, the first playlist item is displayed.
     */
    void DisplayInitialPreset();

    /**
     * @brief Returns whether the playlist is currently limited to the AI Dreams presets.
     * @return true if only presets from the AI Dreams folder are loaded.
     */
    bool AiDreamsOnly() const;

    /**
     * @brief Limits the playlist to the AI Dreams presets or loads all presets again.
     *
     * AI Dreams presets are those located in a folder named by the "projectM.aiDreamsFolder" setting
     * ("dreams" by default), anywhere below the configured preset paths. The choice is saved.
     *
     * @param enabled true to only load AI Dreams presets, false to load all presets.
     * @return true if the playlist is in the requested state, false if no AI Dreams presets were found.
     */
    bool AiDreamsOnly(bool enabled);

    /**
     * @brief Returns a counter which changes whenever the playlist was reloaded.
     * @return The playlist generation.
     */
    unsigned int PlaylistGeneration() const;

    /**
     * @brief Changes beat sensitivity by the given value.
     * @param value A positive or negative delta value.
     */
    void ChangeBeatSensitivity(float value);

    /**
     * @brief Returns the libprojectM version this application was built against.
     * @return A string with the libprojectM build version.
     */
    std::string ProjectMBuildVersion();

    /**
     * @brief Returns the libprojectM version this applications currently runs with.
     * @return A string with the libprojectM runtime library version.
     */
    std::string ProjectMRuntimeVersion();

    /**
     * Copies the full path of the current preset into the OS clipboard.
     */
    void PresetFileNameToClipboard() const;

private:
    /**
     * @brief projectM callback. Called whenever a preset is switched.
     * @param isHardCut True if the switch was a hard cut.
     * @param index New preset playlist index.
     * @param context Callback context, e.g. "this" pointer.
     */
    static void PresetSwitchedEvent(bool isHardCut, unsigned int index, void* context);

    /**
     * @brief projectM playlist callback. Called if a preset could not be loaded.
     * @param presetFilename The file name of the failed preset.
     * @param message The error message.
     * @param context Callback context, e.g. "this" pointer.
     */
    static void PresetSwitchFailedEvent(const char* presetFilename, const char* message, void* context);

    /**
     * @brief Fills the playlist from the configured preset paths, replacing its current contents.
     */
    void LoadPlaylist();

    void PlaybackControlNotificationHandler(const Poco::AutoPtr<PlaybackControlNotification>& notification);

    void AudioDataAvailableNotificationHandler(const Poco::AutoPtr<AudioDataAvailableNotification>& notification);

    /**
     * @brief Reads the audio.delay setting, limited to the supported range.
     */
    void UpdateAudioDelay();

    std::vector<std::string> GetPathListWithDefault(const std::string& baseKey, const std::string& defaultPath);

    /**
     * @brief Event callback if a configuration value has changed.
     * @param property The key and value that has been changed.
     */
    void OnConfigurationPropertyChanged(const Poco::Util::AbstractConfiguration::KeyValue& property);

    /**
     * @brief Event callback if a configuration value has been removed.
     * @param key The key of the removed property.
     */
    void OnConfigurationPropertyRemoved(const std::string& key);

    Poco::AutoPtr<Poco::Util::AbstractConfiguration> _userConfig; //!< View of the "projectM" configuration subkey in the "user" configuration.
    Poco::AutoPtr<Poco::Util::AbstractConfiguration> _projectMConfigView; //!< View of the "projectM" configuration subkey in the "effective" configuration.

    projectm_handle _projectM{nullptr}; //!< Pointer to the projectM instance used by the application.
    projectm_playlist_handle _playlist{nullptr}; //!< Pointer to the projectM playlist manager instance.

    bool _aiDreamsOnly{false}; //!< true if the playlist is currently limited to the AI Dreams presets.
    unsigned int _playlistGeneration{0}; //!< Incremented each time the playlist is reloaded.

    std::atomic<bool> _windowTitleDirty{false}; //!< Set when the window title needs refreshing; consumed in RenderFrame().

    static constexpr int MaxAudioDelayMs{1000}; //!< Longest supported audio delay.
    static constexpr size_t AudioSampleRate{44100}; //!< Sample rate the capture implementations deliver, as projectM expects it.

    uint32_t _audioChannels{0}; //!< Number of audio channels of the current capture device.
    std::vector<float> _audioStagingBuffer; //!< Buffer which receives audio data from the capture implementation.
    mutable Poco::Mutex _audioBufferMutex; //!< Mutex protecting access to the audio staging buffer.
    std::vector<float> _audioDelayBuffer; //!< Audio that was captured, but is not yet due to be shown. Only used on the render thread.
    std::atomic<int> _audioDelayMs{0}; //!< Time in milliseconds by which the visuals are held back behind the captured audio.

    Poco::NObserver<ProjectMWrapper, PlaybackControlNotification> _playbackControlNotificationObserver{*this, &ProjectMWrapper::PlaybackControlNotificationHandler};
    Poco::NObserver<ProjectMWrapper, AudioDataAvailableNotification> _audioDataAvailableNotificationObserver{*this, &ProjectMWrapper::AudioDataAvailableNotificationHandler};

    Poco::Logger& _logger{Poco::Logger::get("SDLRenderingWindow")}; //!< The class logger.
};
