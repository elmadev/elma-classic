#ifndef EOL_EOL_EVENTS_H
#define EOL_EOL_EVENTS_H

#include "eol/eol_types.h"
#include "eol/kuski.h"
#include "util/util.h"
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

class recorder;
struct driver;

constexpr int MAX_MESSAGE_LEN = 65;

struct login {
    bool success;
    unsigned int id;
    unsigned int id2;
};

struct new_kuski {
    kuski k;
};

struct kuski_logout {
    unsigned int id;
    unsigned int id2;
};

struct kuski_set_level {
    unsigned int id;
    char level[MAX_FILENAME_LEN + 1];
    bool multi;
};

struct kuski_new_shirt {
    char nick[16];
    std::span<const uint8_t> data;
};

enum class DownloadResult {
    Success,
    Fail,
    NotFound,
};

struct level_download_request {
    char level[MAX_FILENAME_LEN + 1];
};

struct battle_level_download_request {};

struct level_download {
    char level[MAX_FILENAME_LEN + 1];
    std::span<const uint8_t> data;
    DownloadResult result;
};

struct battle_win_rec_download_request {};

struct battle_win_rec_download {
    char rec[MAX_REPLAY_NAME_LEN + 1];
    std::span<const uint8_t> data;
    DownloadResult result;
};

struct enter_level {
    const level* lev;
    const char* name;
    EnterMode mode;
    driver* driv1;
    driver* driv2;
};

struct exit_level {
    const driver& driv;
    double time;
    int level_apple_count;
};

struct upload_rec {
    const level* lev;
    const char* name;
    recorder* rec;
};

struct spy_apple_data {
    unsigned int kuski_id;
    bool reset;
    bool apples_taken[MAX_OBJECTS];
};

struct apple_taken {
    motorst* mot;
    uint8_t apple_index;
    uint32_t num_apples;
};

struct restore_apple_battle_progress {
    bool apples_taken[MAX_OBJECTS];
};

struct stop_spy_data {
    unsigned int kuski_id;
};

struct server_config {
    // Number of frames to buffer before spy playback starts.
    uint8_t min_spy_frames;
};

struct send_kuski_data {
    unsigned int kuski_id;
    double time;
    motorst* mot;
    bike_metadata* metadata;
};

struct show_table {
    TableType table;
};

enum class ShownTo : uint8_t { Everyone = 0, Team, Nobody };

struct shown_to {
    ShownTo to;
};

struct chat_message {
    unsigned int kuski_id;
    uint64_t unix_timestamp;
    char message[MAX_MESSAGE_LEN + 1];
};

struct send_chat {
    unsigned int kuski_id;
    std::string_view message;
};

struct send_pm {
    unsigned int from_kuski_id;
    unsigned int to_kuski_id; // 0 = team chat
    bool is_team_chat;
    std::string_view message;
};

struct private_message {
    unsigned int from_kuski_id;
    unsigned int to_kuski_id;
    uint64_t unix_timestamp;
    char message[MAX_MESSAGE_LEN + 1];
};

struct team_message {
    unsigned int from_kuski_id;
    uint64_t unix_timestamp;
    char message[MAX_MESSAGE_LEN + 1];
};

struct info_message {
    std::string message;
};

struct battle_started {
    battle bat;
};

struct battle_countdown_ended {};

struct battle_ended {
    bool aborted;
};

struct battle_time_sync {
    long long local_start_ms;
};

struct battle_line_update {
    unsigned int kuski_id;
    unsigned int kuski_id2;
    uint32_t score; // Best time, speed, or finish count depending on battle type
    uint16_t apple_count;
    uint16_t rank;
};

struct flag_owner_changed {
    unsigned int kuski_id;
};

struct battle_queue_entry {
    unsigned int designer_id;
    BattleType battle_type;
    uint8_t duration_minutes;
};

struct battle_queue_update {
    std::vector<battle_queue_entry> entries;
};

struct finished_time {
    unsigned int kuski_id;
    unsigned int kuski_id2; // 0 when the finish was single-player
    char level[MAX_FILENAME_LEN + 1];
    uint32_t time; // In centiseconds
};

struct best_times_entry {
    std::string nick;
    int32_t time; // In centiseconds, 0 on levels with hidden times
    bool is_bug;
    std::string legacy_label; // Empty for EOL times
};

struct best_times_update {
    bool has_accept_bugs;
    // When set, the last entry is our own PR, ranked kuski_pr_position.
    bool kuski_pr_separately;
    uint32_t kuski_pr_position;
    std::vector<best_times_entry> entries;
};

struct invalid_version {
    std::string message;
};

#endif
