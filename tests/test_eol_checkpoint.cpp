#include "main.h"
#include <filesystem>
#include <fstream>

#define JSON_DIAGNOSTICS 1
#include <nlohmann/json.hpp>
using json = nlohmann::ordered_json;

#define private public
#include "eol/checkpoint.h"

// endpoint object contains pointers that should not be stale
void test_eol_checkpoint_endpoint_pointers() {
    // From constructor
    checkpoint cp;
    ELMA_ASSERT(cp.start.other == &cp.end);
    ELMA_ASSERT(cp.start.parent == &cp);
    ELMA_ASSERT(cp.end.other == &cp.start);
    ELMA_ASSERT(cp.end.parent == &cp);

    // From json file
    auto cps = checkpoints::load_json("test.json");
    for (const auto& linear : cps->linear) {
        ELMA_ASSERT(linear.start.other == &linear.end);
        ELMA_ASSERT(linear.start.parent == &linear);
        ELMA_ASSERT(linear.end.other == &linear.start);
        ELMA_ASSERT(linear.end.parent == &linear);
    }
}

// Loading, saving produces the same json object
void test_eol_checkpoint_save_load() {
    // From json file
    auto cps = checkpoints::load_json("test.json");
    cps->level_filename = "tmp.lev";
    cps->save_json();

    json j1 = json::parse(std::ifstream("checkpoints/test.json"));
    json j2 = json::parse(std::ifstream("checkpoints/tmp.json"));
    ELMA_ASSERT(j1 == j2);

    std::filesystem::remove("checkpoints/tmp.json");
}
