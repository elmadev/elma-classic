#include "update.h"
#include "api/deserialize.h"
#include "api/types.h"
#include "eol/console.h"
#include "eol/version.h"
#include "log.h"
#include "main.h"
#include <array>
#include <chrono>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

// Order-dependent headers:
#include <mz.h>
#include <mz_strm.h> // IWYU pragma: keep
#include <mz_zip.h>
#include <mz_zip_rw.h>

#define BACKUP_DIR "backup"

namespace update {

constexpr uint16_t ZIP_EOL_METADATA_ID = 0x7375;

struct zip_file_info_extrafield_header {
    uint16_t id;
    uint16_t size;
};

// https://fileformats.org/data/archive/zip/extra-fields/
std::optional<api_type::zip_file_info> get_file_metadata(const mz_zip_file* file) {
    const uint8_t* data = file->extrafield;
    if (data == nullptr) {
        LOG_ERROR("Zip file extra field not found in {}", file->filename);
        return std::nullopt;
    }
    const uint16_t size = file->extrafield_size;

    // Iterate through the extra fields
    std::size_t offset = 0;
    while (offset + 4 <= size) {
        // Find our unique extra field
        zip_file_info_extrafield_header header;
        std::memcpy(&header, data + offset, sizeof(header));
        offset += sizeof(zip_file_info_extrafield_header);
        if (offset + header.size > size) {
            LOG_ERROR("Invalid zip file extra field in {}", file->filename);
            return std::nullopt;
        }
        if (header.id == ZIP_EOL_METADATA_ID) {
            // Parse data from our unique field
            const std::vector<unsigned char> metadata_c(data + offset, data + offset + header.size);
            auto [metadata, err_json] = eol_api::deserialize<api_type::zip_file_info>(metadata_c);
            if (!err_json.empty()) {
                std::string_view metadata_view(reinterpret_cast<const char*>(metadata_c.data()),
                                               metadata_c.size());
                LOG_ERROR("Unable to parse zip file comment in {}:\n{}\n{}", file->filename,
                          err_json, metadata_view);
                return std::nullopt;
            }
            return metadata;
        }
        offset += header.size;
    }
    LOG_ERROR("Zip file extra metadata not found in {}", file->filename);
    return std::nullopt;
}

void delete_temp_file(const std::filesystem::path& temp_filename) {
    std::error_code remove_err;
    std::filesystem::remove(temp_filename, remove_err);
    if (remove_err) {
        LOG_ERROR("Unable to delete temporary file {}: {}", temp_filename.string(),
                  remove_err.message());
    }
}

bool update_file(void* reader, const std::filesystem::path& backup_dir, const mz_zip_file* file,
                 std::filesystem::path filename) {
    // Get metadata from zip Extra field
    std::optional<api_type::zip_file_info> metadata = get_file_metadata(file);
    if (!metadata) {
        LOG_ERROR("Error parsing zip file extra metadata in {}", filename.string());
        return false;
    }

    // Use actual exe path
    if (filename == "elma.exe") {
        filename = ExeName;
        filename = filename.filename(); // exe should always be in top directory
    }

    // Skip files that already exist
    std::error_code exists_err;
    bool exists = std::filesystem::exists(filename, exists_err);
    if (exists_err) {
        LOG_ERROR("Unable to check whether {} exists: {}", filename.string(), exists_err.message());
        return false;
    }
    if (!metadata->overwrite && exists) {
        LOG_INFO("Skipping {} (already exists)", filename.string());
        return true;
    }

    // Create target directory
    if (!filename.parent_path().empty()) {
        std::error_code create_dir_err;
        if (std::filesystem::create_directories(filename.parent_path(), create_dir_err)) {
            LOG_INFO("Creating directory {}", filename.parent_path().string());
        }
        if (create_dir_err) {
            LOG_ERROR("Failed to create directory {}: {}", filename.parent_path().string(),
                      create_dir_err.message());
            return false;
        }
    }

    // Find unique temporary file name
    std::filesystem::path temp_filename = filename;
    std::error_code temp_exists_err;
    for (std::size_t suffix = 0;; suffix++) {
        temp_filename = filename;
        temp_filename += std::format(".tmp.{}", suffix);
        bool temp_exists = std::filesystem::exists(temp_filename, temp_exists_err);
        if (temp_exists_err) {
            LOG_ERROR("Unable to check whether temporary file {} exists: {}",
                      temp_filename.string(), temp_exists_err.message());
            return false;
        }
        if (!temp_exists) {
            break;
        }
    }

    // Read zip file
    int32_t err_open = mz_zip_reader_entry_open(reader);
    if (err_open != MZ_OK) {
        LOG_ERROR("Unable to open file for reading {} (error code {})", filename.string(),
                  err_open);
        return false;
    }

    // Create temporary file
    std::ofstream h(temp_filename, std::ios::binary | std::ios::trunc);
    if (!h) {
        LOG_ERROR("Error creating temporary file {}", temp_filename.string());
        const int32_t err_close = mz_zip_reader_entry_close(reader);
        if (err_close != MZ_OK) {
            LOG_ERROR("Unable to close zip file after reading {} (error code {})",
                      filename.string(), err_close);
        }
        return false;
    }

    // Write to temporary file
    constexpr int32_t BUFFER_SIZE = 16384;
    std::array<char, BUFFER_SIZE> buffer{};
    bool read_error = false;
    while (true) {
        const int32_t bytes_read = mz_zip_reader_entry_read(reader, buffer.data(), BUFFER_SIZE);
        if (bytes_read < 0) {
            LOG_ERROR("Error while reading file {} (error code {})", filename.string(), bytes_read);
            read_error = true;
            break;
        }
        if (bytes_read == 0) {
            break;
        }

        h.write(buffer.data(), bytes_read);
        if (!h) {
            break;
        }
    }

    // Cleanup
    h.close();
    const int32_t err_close = mz_zip_reader_entry_close(reader);

    // Handle write errors
    if (!h.good()) {
        LOG_ERROR("Error writing temporary file {} (bad: {}, fail: {})", temp_filename.string(),
                  h.bad(), h.fail());
        read_error = true;
    }
    if (err_close != MZ_OK) {
        LOG_ERROR("Unable to close zip file after reading {} (error code {})", filename.string(),
                  err_close);
        read_error = true;
    }
    if (read_error) {
        delete_temp_file(temp_filename);
        return false;
    }

    // Backup existing file
    std::filesystem::path backup_file;
    if (exists) {
        // Create backup directory
        const std::filesystem::path backup_path = BACKUP_DIR / backup_dir / filename.parent_path();
        std::error_code create_backup_dir_err;
        if (std::filesystem::create_directories(backup_path, create_backup_dir_err)) {
            LOG_INFO("Creating directory {}", backup_path.string());
        }
        if (create_backup_dir_err) {
            LOG_ERROR("Failed to create directory {}: {}", backup_path.string(),
                      create_backup_dir_err.message());
            delete_temp_file(temp_filename);
            return false;
        }

        // Move file
        backup_file = BACKUP_DIR / backup_dir / filename;
        std::error_code move_backup_err;
        std::filesystem::rename(filename, backup_file, move_backup_err);
        if (move_backup_err) {
            LOG_ERROR("Failed to move {} to backup directory {}: {}", filename.string(),
                      backup_file.parent_path().string(), move_backup_err.message());
            delete_temp_file(temp_filename);
            return false;
        }
        LOG_INFO("Backing up file to {}", backup_file.string());
    }

    // Rename temporary file
    std::error_code move_err;
    std::filesystem::rename(temp_filename, filename, move_err);
    if (move_err) {
        LOG_ERROR("Failed to rename temporary file {} to {}: {}", temp_filename.string(),
                  filename.string(), move_err.message());

        // Restore backup file
        if (exists) {
            std::error_code restore_err;
            std::filesystem::rename(backup_file, filename, restore_err);
            if (restore_err) {
                LOG_ERROR("Failed to restore backup {} to {}: {}", backup_file.string(),
                          filename.string(), restore_err.message());
            }
        }

        delete_temp_file(temp_filename);
        return false;
    }

    // Success
    LOG_INFO("Successfully extracted file {}", filename.string());
    return true;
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

    LOG_INFO("Starting EOL update with {}...", zip_filename.string());

    reader = mz_zip_reader_create();
    if (!reader) {
        LOG_ERROR("Unable to create zip reader");
        return false;
    }

    int32_t err_open = mz_zip_reader_open_file(reader, zip_filename.string().c_str());
    if (err_open != MZ_OK) {
        LOG_ERROR("Unable to open file {} (error code {})", zip_filename.string(), err_open);
        return false;
    }

    // Read archive-wide metadata.
    const char* comment_c = nullptr;
    int32_t err_comment = mz_zip_reader_get_comment(reader, &comment_c);
    if (err_comment != MZ_OK) {
        LOG_ERROR("Unable to retrieve zip file comment from {} (error code {})",
                  zip_filename.string(), err_comment);
        return false;
    }
    if (!comment_c) {
        LOG_ERROR("No zip file comment found in {}", zip_filename.string());
        return false;
    }
    const std::vector<unsigned char> comment_v(comment_c, comment_c + std::strlen(comment_c));
    auto [comment, err_json_comment] = eol_api::deserialize<api_type::zip_comment>(comment_v);
    if (!err_json_comment.empty()) {
        LOG_ERROR("Unable to parse zip file comment in {}:\n{}\n{}", zip_filename.string(),
                  err_json_comment, comment_c);
        return false;
    }

    // Check if version is new
    if (comment.version <= CURRENT_VERSION) {
        LOG_ERROR("Update patch {} ({}) is not newer than the current version (" ELMA_VERSION ")!",
                  zip_filename.string(), static_cast<std::string>(comment.version));
        return false;
    }

    // Check if this update patch is supported by the current version of eol
    if (comment.minimum_version > CURRENT_VERSION) {
        LOG_ERROR("Update patch {} ({}) requires a minimum eol version {}, but the current version "
                  "is (" ELMA_VERSION ")!",
                  zip_filename.string(), static_cast<std::string>(comment.version),
                  static_cast<std::string>(comment.minimum_version));
        return false;
    }

    // Choose backup folder
    std::chrono::sys_seconds time =
        std::chrono::floor<std::chrono::seconds>(std::chrono::system_clock::now());
    const std::string timestamp = std::format("{:%Y%m%d_%H%M%S}", time);
    std::filesystem::path backup_dir = timestamp;
    std::error_code backup_exists_err;
    for (std::size_t suffix = 1;
         std::filesystem::exists(std::filesystem::path(BACKUP_DIR) / backup_dir, backup_exists_err);
         ++suffix) {
        if (backup_exists_err) {
            LOG_ERROR("Unable to check whether backup directory {} exists: {}",
                      (std::filesystem::path(BACKUP_DIR) / backup_dir).string(),
                      backup_exists_err.message());
            return false;
        }
        backup_dir = std::format("{}_{}", timestamp, suffix);
    }
    if (backup_exists_err) {
        LOG_ERROR("Unable to check whether backup directory {} exists: {}",
                  (std::filesystem::path(BACKUP_DIR) / backup_dir).string(),
                  backup_exists_err.message());
        return false;
    }

    // Iterate through each file in the zip file
    int32_t err_entry = mz_zip_reader_goto_first_entry(reader);
    if (err_entry != MZ_OK) {
        LOG_ERROR("Unable to find any files in {} (error code {})", zip_filename.string(),
                  err_entry);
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
            LOG_ERROR("Invalid filename {} in {}", filename.string(), zip_filename.string());
            return false;
        }

        int32_t err_dir = mz_zip_reader_entry_is_dir(reader);
        if (err_dir != MZ_OK && err_dir != MZ_EXIST_ERROR) {
            LOG_ERROR("Unable to determine if {} is dir in {} (error code {})", filename.string(),
                      zip_filename.string(), err_dir);
            return false;
        }
        if (err_dir == MZ_OK) {
            // Create missing directories
            std::error_code create_dir_err;
            std::filesystem::create_directories(filename, create_dir_err);
            if (create_dir_err) {
                LOG_ERROR("Failed to create directory {} for {}: {}", filename.string(),
                          zip_filename.string(), create_dir_err.message());
                return false;
            }
            LOG_INFO("Creating directory {}", filename.string());
        } else {
            // Extract file
            if (!update_file(reader, backup_dir, file, filename)) {
                LOG_ERROR("Failed to update file {} in {}", filename.string(),
                          zip_filename.string());
                return false;
            }
        }
        err_entry = mz_zip_reader_goto_next_entry(reader);
    }
    if (err_entry != MZ_END_OF_LIST) {
        LOG_ERROR("Error while going through file list in {} (error code {})",
                  zip_filename.string(), err_entry);
        return false;
    }

    int32_t err_close = mz_zip_reader_close(reader);
    if (err_close) {
        LOG_ERROR("Failed to close zip file {} (error code {})", zip_filename.string(), err_close);
        // Don't return here as update is nonetheless successful
    }
    mz_zip_reader_delete(&reader);

    // Delete zip file
    std::error_code delete_zip_err;
    if (!std::filesystem::remove(zip_filename, delete_zip_err) || delete_zip_err) {
        LOG_ERROR("Failed to delete zip file {}: {}", zip_filename.string(),
                  delete_zip_err.message());
        // Don't return here as update is nonetheless successful
    }

    LOG_INFO("EOL update completed successfully with {}!", zip_filename.string());
    return true;
}

void update(const std::filesystem::path& zip_filename) {
    static bool updated = false;
    if (updated) {
        Console->add_line("Please restart the program before attempting to update again.",
                          console::LineType::Info);
        return;
    }
    updated = true;

    if (!extract_update(zip_filename)) {
        Console->add_line(
            std::format("ERROR: Failed to apply update. See {} for details.", LOG_FILENAME),
            console::LineType::Info);
        Console->add_line(std::format("Please manually update using {} in your elma directory.",
                                      zip_filename.string()),
                          console::LineType::Info);
    }
    Console->add_line("EOL successfully updated! Please restart the program now.",
                      console::LineType::Info);
}

} // namespace update
