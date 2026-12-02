#ifndef API_API_H
#define API_API_H

#include "api/types.h"
#include <functional>
#include <optional>
#include <string>

using fail_callback = std::function<void(const std::string& error)>;

namespace eol_api {

void init();
void update();
void cleanup();

// Download an LGR to your lgr/ folder.
// Returns an error string if not successful.
std::optional<std::string> lgr_get(const std::string& lgr_name);

// Get list of lgrs
void async_lgr_info(const std::function<void(api_type::lgr_info)>& success,
                    const fail_callback& fail);

// Check latest elma.exe version
void async_update_info(const std::function<void(api_type::update_info)>& success,
                       const fail_callback& fail);

// Get latest elma.exe
void async_eol_exe(std::string url, const std::function<void(const std::string&)>& success,
                   const fail_callback& fail);

} // namespace eol_api

#endif
