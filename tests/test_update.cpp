#include "eol/console.h"
#include "main.h"
#include <filesystem>
#include <format>
#include <fstream>
#include <vector>

namespace update {
void update(const std::filesystem::path& zip_filename);
}

bool file_matches(const std::string& filename, const std::vector<char>& data) {
    std::ifstream file(filename, std::ios::binary);
    if (!file) {
        internal_error(std::format("Unable to find file {}", filename));
    }

    const std::vector<char> contents{std::istreambuf_iterator<char>(file),
                                     std::istreambuf_iterator<char>()};
    return contents == data;
}

void test_update_update_invalid_new() {
    Console = new console();

    const std::string filename = "test_update_update_invalid_new.txt";
    const std::vector<char> original{'n', 'e', 'w'};
    {
        std::ofstream file(filename, std::ios::binary);
        file.write(original.data(), static_cast<std::streamsize>(original.size()));
    }

    // Patch is too new (minimum_version 100.0.0 exceeds current version)
    update::update("test_update_update_invalid_new_100.0.0.zip");
    ELMA_ASSERT(file_matches(filename, original));
}

void test_update_update_invalid_old() {
    Console = new console();

    const std::string filename = "test_update_update_invalid_old.txt";
    const std::vector<char> original{'o', 'l', 'd'};
    {
        std::ofstream file(filename, std::ios::binary);
        file.write(original.data(), static_cast<std::streamsize>(original.size()));
    }

    // Patch is too old (1.0.0)
    update::update("test_update_update_invalid_old_1.0.0.zip");
    ELMA_ASSERT(file_matches(filename, original));

    // Disallow second patch attempt without rebooting
    update::update("test_update_update_invalid_old_duplicate_100.0.0.zip");
    ELMA_ASSERT(file_matches(filename, original));
}

void test_update_update_valid() {
    Console = new console();

    const std::string filename1 = "test_update_update_valid.txt";
    const std::string filename2 = "update/test_update_update_valid_overwrite.txt";
    const std::string filename3 = "update/test_update_update_valid_skip.txt";
    const std::vector<char> original{'v', 'a', 'l', 'i', 'd'};
    const std::vector<char> updated{'u', 'p', 'd', 'a', 't', 'e'};

    std::filesystem::create_directories("update");
    {
        std::ofstream file(filename1, std::ios::binary);
        file.write(original.data(), static_cast<std::streamsize>(original.size()));
    }
    {
        std::ofstream file(filename2, std::ios::binary);
        file.write(original.data(), static_cast<std::streamsize>(original.size()));
    }
    {
        std::ofstream file(filename3, std::ios::binary);
        file.write(original.data(), static_cast<std::streamsize>(original.size()));
    }

    // Patch is good (100.0.0)
    update::update("test_update_update_valid_100.0.0.zip");

    ELMA_ASSERT(file_matches(filename1, updated));
    ELMA_ASSERT(file_matches(filename2, updated));
    ELMA_ASSERT(file_matches(filename3, original));
}
