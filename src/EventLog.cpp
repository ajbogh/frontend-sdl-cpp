#include "EventLog.h"

#include <Poco/DateTimeFormatter.h>
#include <Poco/Exception.h>
#include <Poco/File.h>
#include <Poco/LocalDateTime.h>
#include <Poco/Path.h>
#include <Poco/Process.h>

#include <iomanip>
#include <sstream>

EventLog& EventLog::Instance()
{
    static EventLog instance;
    return instance;
}

EventLog::EventLog()
    : _mainThreadId(std::this_thread::get_id())
{
    Poco::Path logFile = Poco::Path::configHome();
    logFile.makeDirectory().append("projectM/");
    logFile.setFileName("projectMSDL-events.log");
    _filePath = logFile.toString();
}

std::string EventLog::FilePath() const
{
    return _filePath;
}

void EventLog::Enable(bool enabled)
{
    {
        std::lock_guard<std::mutex> lock(_mutex);

        if (enabled == _stream.is_open())
        {
            return;
        }

        if (!enabled)
        {
            _enabled = false;
            _stream << "---- event log disabled ----" << std::endl;
            _stream.close();
            return;
        }

        try
        {
            Poco::Path logFile(_filePath);
            Poco::File(logFile.parent()).createDirectories();

            // Keep one previous file around once the current one has grown large.
            Poco::File currentFile(_filePath);
            if (currentFile.exists() && static_cast<std::streamoff>(currentFile.getSize()) > MaxFileSize)
            {
                Poco::File oldFile(_filePath + ".1");
                if (oldFile.exists())
                {
                    oldFile.remove();
                }
                currentFile.renameTo(_filePath + ".1");
            }
        }
        catch (Poco::Exception&)
        {
            // Rotation is best-effort. Opening the file below decides whether logging works.
        }

        _stream.open(_filePath, std::ios::out | std::ios::app);
        if (!_stream.is_open())
        {
            return;
        }

        _enabled = true;
    }

    Write("LOG", "---- event log enabled, process ID " + std::to_string(Poco::Process::id()) + " ----");
}

void EventLog::Write(const char* category, const std::string& message)
{
    std::ostringstream line;
    line << Poco::DateTimeFormatter::format(Poco::LocalDateTime(), "%Y-%m-%d %H:%M:%S.%i") << " ";

    if (std::this_thread::get_id() == _mainThreadId)
    {
        line << "[main]";
    }
    else
    {
        line << "[thread " << std::this_thread::get_id() << "]";
    }

    line << " " << std::left << std::setw(7) << category << " " << message << "\n";

    std::lock_guard<std::mutex> lock(_mutex);
    if (_stream.is_open())
    {
        _stream << line.str();
        _stream.flush();
    }
}
