#include "update.h"
#include "api/api.h"
#include "eol/status_messages.h"
#include "main.h"
#include <chrono>
#include <filesystem>

namespace update {

void install_exe(const std::string& path) {
#ifndef _WIN32
    StatusMessages->add("self-update not supported - please go to https://elma.online/ to update");
#else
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

    StatusMessages->add(std::format("{} updated - please exit and restart the program!", ExeName));
#endif
}

void update() {
    // File version is not checked currently

    eol_api::async_eol_exe("https://apitest.elma.online/u/pwx8i4239r/BodyBounds.png", install_exe,
                           nullptr);
}

} // namespace update
