#include "api/api.h"
#include "api/curl_wrapper.h"
#include "api/deserialize.h"
#include "api/types.h"
#include "eol/settings.h"
#include <format>

#ifdef DEBUG
#define USERAGENT ".debug"
#else
#define USERAGENT ""
#endif

namespace eol_api {

// Share connection data between all sequential curl-easy handles
share_interface* share;

easy_handle* sequential_handle;
easy_handle* async_handle;

multi_handle* multi;

void init() {
    bool static initialized = false;
    ELMA_ASSERT(!initialized);
    initialized = true;

    CURLcode code = curl_global_init(CURL_GLOBAL_ALL);
    if (code != CURLE_OK) {
        internal_error(curl_easy_strerror(code));
    }

    share = new share_interface();
    ELMA_ASSERT(share);
    share->setopt(CURLSHOPT_SHARE, CURL_LOCK_DATA_DNS);
    share->setopt(CURLSHOPT_SHARE, CURL_LOCK_DATA_SSL_SESSION);
    share->setopt(CURLSHOPT_SHARE, CURL_LOCK_DATA_CONNECT);

    sequential_handle = new easy_handle(nullptr, nullptr);
    ELMA_ASSERT(sequential_handle);
    sequential_handle->setopt(CURLOPT_CONNECTTIMEOUT_MS, 5000L);
    sequential_handle->setopt(CURLOPT_TIMEOUT_MS, 60000L);
    sequential_handle->setopt(CURLOPT_MAXFILESIZE, 40L * 1024L * 1024L);
    sequential_handle->setopt(CURLOPT_USERAGENT, "Eol Client/" ELMA_VERSION USERAGENT);
#ifdef CURL_VERBOSE
    sequential_handle->setopt(CURLOPT_VERBOSE, 1L);
#endif

    async_handle = new easy_handle(nullptr, nullptr);
    ELMA_ASSERT(async_handle);
    async_handle->setopt(CURLOPT_CONNECTTIMEOUT_MS, 5000L);
    async_handle->setopt(CURLOPT_TIMEOUT_MS, 60000L);
    async_handle->setopt(CURLOPT_MAXFILESIZE, 40L * 1024L * 1024L);
    async_handle->setopt(CURLOPT_USERAGENT, "Eol Client/" ELMA_VERSION USERAGENT);
#ifdef CURL_VERBOSE
    async_handle->setopt(CURLOPT_VERBOSE, 1L);
#endif

    multi = new multi_handle();
    ELMA_ASSERT(multi);
    multi->setopt(CURLMOPT_MAX_TOTAL_CONNECTIONS, 10L);
    multi->setopt(CURLMOPT_PIPELINING, CURLPIPE_MULTIPLEX);
}

void update() { multi->perform(); }

void cleanup() {
    delete sequential_handle;
    sequential_handle = nullptr;

    delete async_handle;
    async_handle = nullptr;

    delete share;
    share = nullptr;

    delete multi;
    multi = nullptr;

    curl_global_cleanup();
}

#ifdef DEBUG
// Avoid incrementing the download counter at https://elma.online/lgrs
#define LGR_GET_DL ""
#else
#define LGR_GET_DL "?dl"
#endif

// https://api.elma.online/api/lgr/get/LGRNAME.lgr?dl
std::optional<std::string> lgr_get(const std::string& lgr_name) {
    easy_handle curl = easy_handle(sequential_handle, share);
    std::string url = std::format("https://{}/api/lgr/get/{}" LGR_GET_DL, EolSettings->api_name(),
                                  url_encode(lgr_name));
    curl.setopt(CURLOPT_URL, url.c_str());
    curl.setopt_write_to_filesystem(std::format("lgr/{}.lgr", lgr_name));
    return curl.perform_to_filesystem();
}

// https://api.elma.online/api/lgr/info
void async_lgr_info(const std::function<void(api_type::lgr_info)>& success,
                    const fail_callback& fail) {
    std::unique_ptr<easy_handle> curl = std::make_unique<easy_handle>(async_handle, nullptr);
    std::string url = std::format("https://{}/api/lgr/info", EolSettings->api_name());
    curl->setopt(CURLOPT_URL, url.c_str());
    curl->setopt_write_to_buffer();

    success_callback callback = [success](const std::string& /*path*/,
                                          const std::vector<unsigned char>& buffer) -> std::string {
        auto [data, error] = deserialize<api_type::lgr_info>(buffer);
        if (!error.empty()) {
            return error;
        }
        success(std::move(data));
        return "";
    };

    multi->add_handle(std::move(curl), callback, fail);
}

void async_update_info(const std::function<void(api_type::update_info)>& success,
                       const fail_callback& fail) {
    std::unique_ptr<easy_handle> curl = std::make_unique<easy_handle>(async_handle, nullptr);
    std::string url = std::format("https://{}/u/3wv6bkgb8a/version.json", EolSettings->api_name());
    curl->setopt(CURLOPT_URL, url.c_str());
    curl->setopt_write_to_buffer();

    success_callback callback = [success](const std::string& /*path*/,
                                          const std::vector<unsigned char>& buffer) -> std::string {
        auto [data, error] = deserialize<api_type::update_info>(buffer);
        if (!error.empty()) {
            return error;
        }
        success(std::move(data));
        return "";
    };

    multi->add_handle(std::move(curl), callback, fail);
}

void async_eol_exe(std::string url, const std::function<void(const std::string&)>& success,
                   const fail_callback& fail) {
    std::unique_ptr<easy_handle> curl = std::make_unique<easy_handle>(async_handle, nullptr);
    curl->setopt(CURLOPT_URL, url.c_str());
    std::filesystem::create_directory("tmp");
    curl->setopt_write_to_filesystem("tmp/elma.exe");

    success_callback callback =
        [success](const std::string& path,
                  const std::vector<unsigned char>& /*buffer*/) -> std::string {
        success(path);
        return "";
    };

    multi->add_handle(std::move(curl), callback, fail);
}

} // namespace eol_api
