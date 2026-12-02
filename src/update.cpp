#include "update.h"
#include "api/api.h"
#include "eol/console.h"
#include "eol/status_messages.h"
#include "main.h"
#include <chrono>
#include <filesystem>

namespace update {

namespace {

double version = 0.0;
std::string exe_url;

} // namespace

void install_exe(const std::string& path) {
#ifndef _WIN32
    internal_error("install_exe() not supported on this platform");
#endif
    const std::chrono::system_clock::time_point now = std::chrono::system_clock::now();
    const time_t time = std::chrono::system_clock::to_time_t(now);
    tm tm{};
    localtime_s(&tm, &time);

    std::ostringstream filename;
    filename << "tmp/elma_backup_" << std::put_time(&tm, "%Y%m%d") << ".exe.bak";
    const std::filesystem::path backup_path = filename.str();
    const std::filesystem::path exe_path = ExeName;

    std::filesystem::create_directory("tmp");
    if (std::filesystem::exists(exe_path)) {
        if (std::filesystem::exists(backup_path)) {
            std::filesystem::remove(backup_path);
        }
        std::filesystem::rename(exe_path, backup_path);
    }

    std::filesystem::rename(path, exe_path);

    Console->add_line(std::format("{} updated - please exit and restart the program!", ExeName),
                      console::LineType::Info);
}

bool newer_version() {
    double current_version = std::stod(ELMA_VERSION);
    return current_version < version;
}

void handle_update(bool should_update) {
#ifndef _WIN32
    internal_error("handle_update() not supported on this platform");
#endif

    bool newer = newer_version();

    // Background check should just inform about update
    if (!should_update && newer) {
        Console->add_line("An update to elma.exe is available. To apply this update, type !update",
                          console::LineType::Info);
        return;
    }
    // Manual attempt should inform about failure
    if (!newer) {
        Console->add_line("There is no newer version of elma.exe available for download.",
                          console::LineType::Info);
        return;
    }
    // Actually update
    eol_api::async_eol_exe(exe_url, install_exe, nullptr);
}

void check_update(bool should_update) {
#ifndef _WIN32
    StatusMessages->add("self-update not supported - please go to https://elma.online/ to update");
    return;
#endif

    if (version < 0.0) {
        // Prevent duplicate queries
        return;
    }
    if (version > 0.0) {
        // version data already obtained
        handle_update(should_update);
        return;
    }
    version = -1.0;

    eol_api::async_update_info(
        [should_update](const api_type::update_info& data) {
            version = data.version;
#ifdef _WIN32
            exe_url = data.windows;
#endif
#ifdef __APPLE__
            exe_url = data.mac;
#endif
#ifdef __linux__
            exe_url = data.linux;
#endif

            handle_update(should_update);
        },
        // Print error message only if we are trying to update - silently fail otherwise
        should_update ? nullptr : [](const std::string&) {});
}

} // namespace update
