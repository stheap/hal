/**
 * @file log.cpp
 * @brief XLoader's play log: the Test page reports what the engine prints, asks for and consumes,
 *        so problems can be diagnosed without anyone copying text off a phone screen.
 */
#include "common.hpp"
#include "core/files.hpp"
#include "xl/xl.hpp"

namespace hal::xl {

static fs::path logFile() { return root() / "play.log"; }
static std::mutex logMu;
constexpr size_t LOG_MAX = 256 * 1024;

void appendLog(const std::string& text, bool reset) {
    std::lock_guard<std::mutex> g(logMu);
    std::error_code ec;
    fs::create_directories(root(), ec);
    std::ofstream f(logFile(), reset ? std::ios::trunc : std::ios::app);
    if (f && (reset || fs::file_size(logFile(), ec) < LOG_MAX)) f << text << "\n";
}

std::string readLog() {
    std::lock_guard<std::mutex> g(logMu);
    std::string s;
    readFileText(logFile(), s);
    return s;
}

}  // namespace hal::xl
