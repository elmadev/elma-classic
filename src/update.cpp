#include "update.h"
#include "api/api.h"
#include "api/deserialize.h"
#include "eol/status_messages.h"
#include "log.h"
#include "main.h"
#include <array>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <mz.h>
#include <mz_zip.h>
#include <mz_zip_rw.h>
#include <stdexcept>
#include <string>
#include <vector>

#define JSON_DIAGNOSTICS 1
#include <nlohmann/json.hpp>
using json = nlohmann::ordered_json;

namespace update {
constexpr uint16_t ZIP_EOL_METADATA_ID = 0x5200;

constexpr api_type::eol_version CURRENT_VERSION{ELMA_VERSION_MAJOR, ELMA_VERSION_MINOR,
                                                ELMA_VERSION_PATCH, ELMA_VERSION_BETA};

void install_exe(const std::string& path) {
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
}

struct zip_file_info_extrafield_header {
    uint16_t id;
    uint16_t size;
};

// https://fileformats.org/data/archive/zip/extra-fields/
std::optional<api_type::zip_file_info> get_file_metadata(const mz_zip_file* file) {
    const uint8_t* data = file->extrafield;
    const uint16_t size = file->extrafield_size;
    std::size_t offset = 0;
    while (offset + 4 <= size) {
        zip_file_info_extrafield_header* header = (zip_file_info_extrafield_header*)(data + offset);
        offset += sizeof(zip_file_info_extrafield_header);
        if (offset + header->size > size) {
            LOG_ERROR("Invalid zip file extra field in {}", file->filename);
            return std::nullopt;
        }
        if (header->id == ZIP_EOL_METADATA_ID) {
            const std::vector<unsigned char> metadata_c(data + offset,
                                                        data + offset + header->size);
            auto [metadata, err_json] = deserialize<api_type::zip_file_info>(metadata_c);
            if (!err_json.empty()) {
                LOG_ERROR("Unable to parse zip file comment in {}:\n{}\n{}", file->filename,
                          err_json, metadata_c);
                return std::nullopt;
            }
            return std::move(metadata);
        }
        offset += header->size;
    }
    LOG_ERROR("Zip file extra metadata not found in {}", file->filename);
    return std::nullopt;
}

bool update_file() {

    // Get metadata from zip Extra field
    std::optional<api_type::zip_file_info> metadata = get_file_metadata(file);
    if (!metadata) {
        LOG_ERROR("Error parsing zip file extra metadata in {}", zip_filename);
        return false;
    }

    if (filename == "elma.exe") {
        install_exe(); // TODO
    }
    const bool overwrite = metadata["overwrite"].get<bool>();

    if (!overwrite && fs::exists(filename)) {
        std::cout << "Skipping: " << filename << '\n';
    } else {
        std::error_code ec;
        fs::create_directories(filename.parent_path(), ec);

        if (ec) {
            cleanup();
            return false;
        }

        // Extract elma.exe to a temporary file for installation.
        const bool is_exe = filename == "elma.exe";

        const fs::path destination =
            is_exe ? fs::temp_directory_path() / "eol_update_elma.exe" : filename;

        if (mz_zip_reader_entry_open(reader) != MZ_OK) {
            cleanup();
            return false;
        }

        std::ofstream output(destination, std::ios::binary | std::ios::trunc);

        if (!output) {
            mz_zip_reader_entry_close(reader);
            cleanup();
            return false;
        }

        std::array<char, 16384> buffer{};
        int32_t bytes_read = 0;

        while ((bytes_read = mz_zip_reader_entry_read(reader, buffer.data(),
                                                      static_cast<int32_t>(buffer.size()))) > 0) {
            output.write(buffer.data(), bytes_read);

            if (!output) {
                break;
            }
        }

        output.close();

        const bool read_ok = bytes_read == 0 && output.good();

        const int32_t close_result = mz_zip_reader_entry_close(reader);

        if (!read_ok || close_result != MZ_OK) {
            cleanup();
            return false;
        }

        if (is_exe) {
            if (!install_exe(destination)) {
                cleanup();
                return false;
            }

            fs::remove(destination, ec);
        }

        std::cout << "Extracted: " << filename << '\n';
    }
}

bool is_safe_archive_path(const std::filesystem::path& path) {
    if (path.empty() || path.is_absolute() || path.has_root_name()) {
        return false;
    }
    for (const auto& component : path) {
        if (component == ".." || component == ".") {
            return false;
        }
    }
    return true;
}

bool extract_update(const std::filesystem::path& zip_filename) {
    struct zip_guard {
        void* reader = nullptr;
        ~zip_guard() {
            if (reader) {
                mz_zip_reader_close(reader);
                mz_zip_reader_delete(&reader);
            }
        }
    };
    zip_guard guard;
    void*& reader = guard.reader;

    LOG_INFO("Starting EOL update...");

    reader = mz_zip_reader_create();
    if (!reader) {
        LOG_ERROR("Unable to create zip reader");
        return false;
    }

    int32_t err_open = mz_zip_reader_open_file(reader, zip_filename.string().c_str());
    if (err_open != MZ_OK) {
        LOG_ERROR("Unable to open file {} (error code {})", zip_filename, err_open);
        return false;
    }

    // Read archive-wide metadata.
    const char* comment_c = nullptr;
    int32_t err_comment = mz_zip_reader_get_comment(reader, &comment_c);
    if (err_comment != MZ_OK) {
        LOG_ERROR("Unable to retrieve zip file comment from {} (error code {})", zip_filename,
                  err_comment);
        return false;
    }
    if (!comment_c) {
        LOG_ERROR("No zip file comment found in {}", zip_filename);
        return false;
    }
    const std::vector<unsigned char> comment_v(comment_c, comment_c + std::strlen(comment_c));
    auto [comment, err_json_comment] = deserialize<api_type::zip_comment>(comment_v);
    if (!err_json_comment.empty()) {
        LOG_ERROR("Unable to parse zip file comment in {}:\n{}\n{}", zip_filename, err_json_comment,
                  comment_c);
        return false;
    }

    // Check if version is new
    if (comment.version <= CURRENT_VERSION) {
        LOG_ERROR("Update patch {} ({}) is not newer than the current version ({})!", zip_filename,
                  "TODO", "TODO"); // TODO
        // TODO
        return false;
    }

    // Iterate through each file in the zip file
    int32_t err_entry = mz_zip_reader_goto_first_entry(reader);
    if (err_entry != MZ_OK) {
        LOG_ERROR("Unable to find any files in {} (error code {})", zip_filename, err_entry);
        return false;
    }
    while (err_entry == MZ_OK) {
        mz_zip_file* file = nullptr;
        int32_t err_get = mz_zip_reader_entry_get_info(reader, &file);
        if (err_get != MZ_OK || !file) {
            return false;
        }

        // Sanitize file path
        const std::filesystem::path filename(file->filename);
        if (!is_safe_archive_path(filename)) {
            LOG_ERROR("Invalid filename {} in {}", filename, zip_filename);
            return false;
        }

        int32_t err_dir = mz_zip_reader_entry_is_dir(reader);
        if (err_dir != MZ_OK && err_dir != MZ_EXIST_ERROR) {
            LOG_ERROR("Unable to determine if {} is dir in {} (error code {})", filename,
                      zip_filename, err_dir);
            return false;
        }
        if (mz_zip_reader_entry_is_dir(reader) == MZ_OK) {
            // Create missing directories
            std::error_code create_dir_err;
            std::filesystem::create_directories(filename, create_dir_err);
            if (create_dir_err) {
                LOG_ERROR("Failed to create directory {} for {} (error code {})", filename,
                          zip_filename, create_dir_err);
                return false;
            }
        } else {
            if (!update_file(file, filename)) {
                LOG_ERROR("Failed to update file {} in {}", filename, zip_filename);
                return false;
            }
        }
        err_entry = mz_zip_reader_goto_next_entry(reader);
    }
    if (err_entry != MZ_END_OF_LIST) {
        LOG_ERROR("Error while going through file list in {} (error code {})", zip_filename,
                  err_entry);
        return false;
    }

    LOG_INFO("EOL update completed, successful!");
    return true;
}

} // namespace update
