#ifndef API_CURL_WRAPPER_H
#define API_CURL_WRAPPER_H

#include "main.h"
#include <functional>
#include <list>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

#define NOMINMAX
#include <curl/curl.h>

// libcurl strictly follows RFC 3986 or else the url will be rejected
// Percent-encode all characters that are not in the following set: A-Za-z0-9-._~
// For example, ' ' needs to be encoded as "%20"
std::string url_encode(const std::string& text);

// Thin wrapper around libcurl-share with error-checking and memory management
class share_interface {
    friend class easy_handle;

    CURLSH* share = nullptr;

    struct {
        std::mutex share;
        std::mutex cookie;
        std::mutex dns;
        std::mutex ssl;
        std::mutex connect;
    } locks;

    static void lock_callback_function(CURL* handle, curl_lock_data data, curl_lock_access access,
                                       void* clientp);
    static void unlock_callback_function(CURL* handle, curl_lock_data data, void* clientp);

    static std::string error_message(CURLSHcode code);

  public:
    template <typename T> void setopt(CURLSHoption option, T value) {
        CURLSHcode code = curl_share_setopt(share, option, value);
        if (code != CURLSHE_OK) {
            internal_error("curl_share_setopt() failed: " + error_message(code));
        }
    }

    share_interface();
    ~share_interface();
};

// Thin wrapper around libcurl-easy with error-checking and memory management
class easy_handle {
    friend class multi_handle;

    CURL* handle = nullptr;

    std::string wrapper_error;
    std::unique_ptr<char[]> curl_error;

    // Download to file
    std::string file_name;
    FILE* file_h = nullptr;

    // Download to buffer
    bool data_first_callback = false;
    std::vector<unsigned char> data_buffer;

    void cleanup_perform(bool failed);
    static std::size_t write_callback_filesystem(char* ptr, size_t size, size_t nmemb,
                                                 void* userdata);
    static std::size_t write_callback_buffer(char* ptr, size_t size, size_t nmemb, void* userdata);

    std::string error_message(CURLcode code);

  public:
    template <typename T> void setopt(CURLoption option, T value) {
        CURLcode code = curl_easy_setopt(handle, option, value);
        if (code != CURLE_OK) {
            internal_error("curl_easy_setopt() failed: " + error_message(code));
        }
    }

    template <typename T> void getinfo(CURLINFO info, T ptr) {
        CURLcode code = curl_easy_getinfo(handle, info, ptr);
        if (code != CURLE_OK) {
            internal_error("curl_easy_getinfo() failed: " + error_message(code));
        }
    }

    // Save target to file. Return an error message if fails
    std::optional<std::string> perform_to_filesystem();

    // Return a vector of bytes or an error message if download fails
    std::pair<std::vector<unsigned char>, std::string> perform_to_buffer();

    // Copy the settings of `base`, or create a new default handle if nullptr
    // Optionally provide a share interface for faster connections
    easy_handle(easy_handle* base, share_interface* share);
    ~easy_handle();

    void setopt_write_to_filesystem(std::string destination);
    void setopt_write_to_buffer();
};

using success_callback =
    std::function<std::string(const std::string& path, const std::vector<unsigned char>& buffer)>;
using fail_callback = std::function<void(const std::string& error)>;

// Implementation of libcurl-multi with error-checking and self-clean-up
class multi_handle {
    CURLM* handle = nullptr;

    struct multi_transfer {
        std::unique_ptr<easy_handle> easy;
        success_callback success;
        fail_callback fail;
    };
    std::list<multi_transfer> transfers;

    static std::string error_message(CURLMcode code);

  public:
    template <typename T> void setopt(CURLMoption option, T value) {
        CURLMcode code = curl_multi_setopt(handle, option, value);
        if (code != CURLM_OK) {
            internal_error("curl_multi_setopt() failed: " + error_message(code));
        }
    }

    void add_handle(std::unique_ptr<easy_handle> easy, success_callback success,
                    fail_callback fail);

    void perform();

    multi_handle();
    ~multi_handle();
};

#endif
