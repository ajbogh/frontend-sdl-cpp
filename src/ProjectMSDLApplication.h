#pragma once

#include <Poco/Util/Application.h>
#include <Poco/Util/MapConfiguration.h>
#include <Poco/Util/PropertyFileConfiguration.h>

class ProjectMSDLApplication : public Poco::Util::Application
{
public:
    ProjectMSDLApplication();

    const char* name() const override;

    /**
     * @brief Returns the instance of the projectMSDL application.
     * @return The instance of the projectMSDL application.
     */
    static ProjectMSDLApplication& instance();

    /**
     * @brief Returns the user configuration layer.
     * @return The configuration instance which stores the settings for the current user.
     */
    Poco::AutoPtr<Poco::Util::PropertyFileConfiguration> UserConfiguration();

    /**
     * @brief Returns the command line override map.
     * @return The properties file instance which stores the UI settings.
     */
    Poco::AutoPtr<Poco::Util::MapConfiguration> CommandLineConfiguration();

    /**
     * @brief Writes the user configuration layer to the user's configuration file.
     * @return true if the file was saved, false if the path is unknown or writing failed.
     */
    bool SaveUserConfiguration();

protected:
    void initialize(Application& self) override;

    void uninitialize() override;

    void defineOptions(Poco::Util::OptionSet& options) override;

    int main(const std::vector<std::string>& args) override;

    /**
     * @brief Display help and exit.
     * @param name Unused.
     * @param value Unused.
     */
    void DisplayHelp(const std::string& name, const std::string& value);

    void ListAudioDevices(const std::string& name, const std::string& value);

    /**
     * @brief Writes version and platform information to the event log, if it is enabled.
     */
    void LogSessionStart();

    /**
     * @brief Event callback if a user configuration value has changed.
     * @param property The key and value that has been changed.
     */
    void OnConfigurationPropertyChanged(const Poco::Util::AbstractConfiguration::KeyValue& property);

    /**
     * @brief Event callback if a user configuration value has been removed.
     * @param key The key of the removed property.
     */
    void OnConfigurationPropertyRemoved(const std::string& key);

    Poco::AutoPtr<Poco::Util::PropertyFileConfiguration> _userConfiguration{
        new Poco::Util::PropertyFileConfiguration()}; //!< The current user's configuration, used to store/reset changes made in the UI's settings dialog.
    Poco::AutoPtr<Poco::Util::MapConfiguration> _commandLineOverrides{
        new Poco::Util::MapConfiguration()}; //!< Map configuration with overrides set by command line arguments.
};
