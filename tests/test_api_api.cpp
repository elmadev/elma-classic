#include "api/api.h"
#include "eol/settings.h"
#include "log.h"
#include "main.h"

// Test an api endpoint and async loop
void test_api_api_async_lgr_info() {
    EolSettings = new eol_settings();
    EolSettings->set_api_name("apitest.elma.online");
    eol_api::init();

    static bool done = false;

    eol_api::async_lgr_info(
        [](const api_type::lgr_info& data) {
            LOG_INFO("Found lgr/info/");
            LOG_INFO("Found {} lgrs", data.size());
            for (auto lgr : data) {
                LOG_INFO("{} by {} ({} downloads)", lgr.LGRName, lgr.KuskiData.Kuski,
                         lgr.Downloads);
            }
            done = true;
        },
        [](const std::string& error) { internal_error(error); });

    while (!done) {
        eol_api::update();
    }
    eol_api::cleanup();
}
