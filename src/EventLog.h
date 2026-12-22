#pragma once

#include <atomic>
#include <fstream>
#include <mutex>
#include <string>
#include <thread>

/**
 * @brief Optional debug event log ("debug mode").
 *
 * If enabled, records every key press and all notable application events to a separate log file.
 * Each line is written synchronously and flushed immediately, so the file is still complete if the
 * application freezes or is killed. This is in contrast to the regular application log, which is
 * written asynchronously and can lose its last lines in such a case.
 */
class EventLog
{
public:
    /**
     * @brief Returns the application-wide event log instance.
     * @return The event log instance.
     */
    static EventLog& Instance();

    /**
     * @brief Enables or disables the event log.
     * @param enabled true to open the log file and start recording, false to stop and close it.
     */
    void Enable(bool enabled);

    /**
     * @brief Returns whether the event log is currently recording.
     * @return true if events are being written.
     */
    bool Enabled() const
    {
        return _enabled.load(std::memory_order_relaxed);
    }

    /**
     * @brief Returns the full path of the event log file.
     * @return The log file path, whether or not the log is currently enabled.
     */
    std::string FilePath() const;

    /**
     * @brief Writes a single line to the event log and flushes it. Does nothing if disabled.
     * @param category A short category tag, e.g. "KEY" or "PRESET".
     * @param message The event description.
     */
    void Write(const char* category, const std::string& message);

private:
    EventLog();

    static constexpr std::streamoff MaxFileSize = 2 * 1024 * 1024; //!< Size at which the file is rotated on open.

    std::atomic<bool> _enabled{false}; //!< Recording flag, checked without locking.
    mutable std::mutex _mutex; //!< Protects the stream.
    std::ofstream _stream; //!< The log file stream.
    std::string _filePath; //!< Full path of the log file.
    std::thread::id _mainThreadId; //!< ID of the thread which created the instance.
};

/**
 * Writes an event log line. The message expression is only evaluated if the log is enabled.
 */
#define EVENT_LOG(category, message)             \
    do                                           \
    {                                            \
        if (EventLog::Instance().Enabled())      \
        {                                        \
            EventLog::Instance().Write((category), (message)); \
        }                                        \
    } while (false)
