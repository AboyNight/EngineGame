// AETHER ENGINE - logging + error handling
#pragma once

#include <string>
#include <vector>
#include <mutex>
#include <fstream>
#include <ctime>
#include <cstdio>
#include <functional>

namespace aether {

enum class LogLevel { Debug, Info, Warning, Error };

struct LogEvent {
    LogLevel level;
    std::string message;
    std::string time;
};

class Log {
public:
    static void setFile(const std::string& path) {
        std::lock_guard<std::mutex> lock(mutex());
        fileStream().open(path, std::ios::app);
        filePath() = path;
    }
    static std::string& filePath() { static std::string p; return p; }

    static void log(LogLevel level, const std::string& msg) {
        std::lock_guard<std::mutex> lock(mutex());
        char ts[32];
        std::time_t t = std::time(nullptr);
        std::strftime(ts, sizeof(ts), "%H:%M:%S", std::localtime(&t));
        static const char* names[] = {"DEBUG", "INFO", "WARN", "ERROR"};
        std::string line = std::string("[") + ts + "] [" + names[int(level)] + "] " + msg;
        lines().push_back({level, msg, ts});
        if (lines().size() > 4096) lines().erase(lines().begin());
        std::fprintf(stderr, "%s\n", line.c_str());
        if (fileStream().is_open()) {
            fileStream() << line << "\n";
            fileStream().flush();
        }
        if (sink()) sink()(level, msg);
    }
    static void debug(const std::string& m) { log(LogLevel::Debug, m); }
    static void info(const std::string& m) { log(LogLevel::Info, m); }
    static void warning(const std::string& m) { log(LogLevel::Warning, m); }
    static void error(const std::string& m) { log(LogLevel::Error, m); }

    static std::vector<LogEvent> recent(size_t maxCount = 200) {
        std::lock_guard<std::mutex> lock(mutex());
        std::vector<LogEvent> out;
        size_t n = std::min(maxCount, lines().size());
        out.assign(lines().end() - n, lines().end());
        return out;
    }
    static void setSink(std::function<void(LogLevel, const std::string&)> fn) {
        std::lock_guard<std::mutex> lock(mutex());
        sink() = std::move(fn);
    }

private:
    static std::mutex& mutex() { static std::mutex m; return m; }
    static std::vector<LogEvent>& lines() { static std::vector<LogEvent> l; return l; }
    static std::ofstream& fileStream() { static std::ofstream f; return f; }
    static std::function<void(LogLevel, const std::string&)>& sink() {
        static std::function<void(LogLevel, const std::string&)> s;
        return s;
    }
};

// Fatal error capture: used by crash handler to persist state before exit.
class CrashReporter {
public:
    static void writeReport(const std::string& projectDir, const std::string& what) {
        std::string path = projectDir.empty() ? "crash_report.txt" : projectDir + "/Logs/crash_report.txt";
        std::ofstream f(path, std::ios::app);
        if (!f.is_open()) return;
        std::time_t t = std::time(nullptr);
        char ts[64];
        std::strftime(ts, sizeof(ts), "%Y-%m-%d %H:%M:%S", std::localtime(&t));
        f << "=== CRASH " << ts << " ===\n" << what << "\n";
        for (auto& e : Log::recent(50)) f << "[" << e.time << "] " << e.message << "\n";
    }
};

} // namespace aether
