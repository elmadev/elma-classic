#include "eol/eol.h"
#include "eol/settings.h"
#include "eol/status_messages.h"
#include "level/level.h"
#include "level/object.h"
#include "log.h"
#include "pic/abc8.h"
#include "pic/pic8.h"
#include "platform/implementation.h"
#include "platform/utils.h"
#include "util/util.h"
#include <algorithm>
#include <filesystem>
#include <format>

static std::string format_battle_result(BattleType type, uint32_t time, uint16_t apples) {
    using enum BattleType;
    if (type == FlagTag && time == 0 && apples == 0) {
        return "0:00";
    }
    if (type == Speed) {
        return std::format("{}.{:02}", time / 100, time % 100);
    }
    if (type == FinishCount) {
        return std::format("{} finish{}", time, time == 1 ? "" : "es");
    }
    if (time > 0) {
        char buf[32] = "";
        util::text::centiseconds_to_string(int(time), buf, true, true);
        return std::string(buf);
    }
    return std::format("{} apple{}", apples, apples == 1 ? "" : "s");
}

static std::string format_hms(int seconds) {
    seconds = std::max(seconds, 0);
    int hours = seconds / 3600;
    int mins = (seconds / 60) % 60;
    int secs = seconds % 60;

    if (hours > 0) {
        return std::format("{}:{:02}:{:02}", hours, mins, secs);
    }

    return std::format("{}:{:02}", mins, secs);
}

static std::string_view battle_type_prefix(BattleType t) {
    using enum BattleType;

    switch (t) {
    case Normal:
        return "";
    case OneLife:
        return "one-life ";
    case FirstFinish:
        return "first finish ";
    case Slowness:
        return "slowness ";
    case Survivor:
        return "survivor ";
    case LastCounts:
        return "last counts ";
    case FinishCount:
        return "finish-count ";
    case HourTT:
        return "1 hour TT ";
    case FlagTag:
        return "flag tag ";
    case Apple:
        return "apple ";
    case Speed:
        return "speed ";
    }
    return "";
}

static std::string format_battle_type(BattleType t) {
    std::string out = std::format("{}battle", battle_type_prefix(t));
    out.front() = static_cast<char>(std::toupper(static_cast<unsigned char>(out.front())));
    return out;
}

static std::string format_type_with_cripples(BattleType t, BattleAttributes::Kind attrs) {
    using namespace BattleAttributes;

    constexpr std::pair<Kind, std::string_view> cripples[] = {
        {NoVolt, "no-volt "},
        {NoTurn, "no-turn "},
        {OneTurn, "one-turn "},
        {NoBrake, "no-brake "},
        {NoThrottle, "no-throttle "},
        {AlwaysThrottle, "always-throttle "},
        {OneWheel, "one-wheel "},
        {Drunk, "drunk "},
        {Multi, "multi "},
    };

    std::string out{battle_type_prefix(t)};

    for (auto [flag, text] : cripples) {
        if (attrs & flag) {
            out += text;
        }
    }

    out += "battle";

    out.front() = static_cast<char>(std::toupper(static_cast<unsigned char>(out.front())));

    return out;
}

std::string eol::format_level(std::string_view level) {
    auto idx = get_internal_index(level);
    if (idx.has_value()) {
        return std::format("internal {:02}", *idx);
    }
    return std::format("{}.lev", level);
}

// First Finish battle results in Sju250.lev (apple bugs, see others)
void eol::set_battle_results_title(const char* label) {
    using namespace BattleAttributes;

    constexpr std::pair<Kind, std::string_view> extras[] = {
        {AcceptBugs, "apple bugs"},
        {AllowStarter, "allow starter"},
        {SeeOthers, "see others"},
    };

    std::string new_title = std::format("{} {}", format_battle_type(current_battle->type), label);
    if (current_battle->type != BattleType::HourTT) {
        new_title += std::format(" in {}", format_level(current_battle->level_filename));
    }

    std::string details;
    if (current_battle->type == BattleType::Apple) {
        uint32_t apple_count = current_battle->level_apple_count;
        details = std::format("{} apple{}", apple_count, apple_count == 1 ? "" : "s");
    }

    for (auto [flag, text] : extras) {
        if (current_battle->attributes & flag) {
            if (!details.empty()) {
                details += ", ";
            }
            details += text;
        }
    }

    if (!details.empty()) {
        new_title += std::format(" ({})", details);
    }

    battle_results_table.set_title(new_title);
}

bool eol::in_apple_battle() const {
    return current_battle && current_battle->type == BattleType::Apple &&
           proto.playing_battle_level();
}

bool eol::kuski_has_flag(unsigned int kuski_id) const {
    return current_battle && current_battle->type == BattleType::FlagTag &&
           current_battle->flag_owner_id == kuski_id && proto.in_battle_level();
}

bool eol::own_bike_has_flag() const { return kuski_has_flag(id) && proto.playing_battle_level(); }

// Battle types where finishing is impossible: the exit is hidden and untouchable.
static bool battle_type_hides_exit(BattleType t) {
    using enum BattleType;
    return t == Apple || t == FlagTag || t == Speed;
}

bool eol::battle_hides_exit() const {
    return current_battle && battle_type_hides_exit(current_battle->type) &&
           proto.playing_battle_level();
}

bool eol::battle_hides_times() const {
    return current_battle && !(current_battle->attributes & BattleAttributes::SeeTimes) &&
           proto.playing_battle_level();
}

static bool has_countdown(BattleType t) {
    using enum BattleType;
    return t == OneLife || t == FirstFinish || t == Apple || t == FinishCount || t == FlagTag;
}

// Flag tag shows the countdown but lets you drive while waiting for the flag.
static bool freezes_during_countdown(BattleType t) {
    return has_countdown(t) && t != BattleType::FlagTag;
}

bool eol::bike_frozen_by_countdown() const {
    return current_battle && current_battle->in_countdown &&
           freezes_during_countdown(current_battle->type) && proto.playing_battle_level() &&
           get_milliseconds() < current_battle->local_start_ms;
}

std::optional<BattleAttributes::Kind> eol::battle_cripples() const {
    if (!current_battle || !proto.playing_battle_level()) {
        return std::nullopt;
    }
    using namespace BattleAttributes;
    return static_cast<Kind>(current_battle->attributes & CrippleMask);
}

void apple_battle_progress::clear() { std::ranges::fill(taken, false); }

void apple_battle_progress::record(int object_index) { taken[object_index] = true; }

void apple_battle_progress::apply(const level& lev) const {
    for (int i = 0; i < MAX_OBJECTS; i++) {
        object* obj = lev.objects[i];
        if (!obj) {
            break;
        }
        if (obj->type == object::Type::Food && taken[i] &&
            obj->property == object::Property::None) {
            obj->active = false;
        }
    }
}

void eol::record_apple_for_apple_battle(int object_index) {
    if (in_apple_battle()) {
        online_apple_battle.record(object_index);
        apple_battle_apple_taken_ = true;
    }
}

void eol::process(const flag_owner_changed& e) {
    if (!current_battle) {
        LOG_ERROR("Received flag_owner_changed message, but no battle is active");
        return;
    }

    current_battle->flag_owner_id = e.kuski_id;
}

void eol::process(const battle_started& bs) {
    current_battle = bs.bat;
    current_battle->level_exists = std::filesystem::exists(
        std::format("lev/{}.lev", (const char*)current_battle->level_filename));
    battle_pr.result.reset();
    battle_pr.apple_count = 0;
    battle_leaderboard_.clear();
    battle_leaderboard_type_ = current_battle->type;
    online_apple_battle.clear();
    set_battle_results_title("standings");
    sync_battle_results_table();

    if (current_battle->in_countdown) {
        StatusMessages->add("battle countdown started");
    } else {
        StatusMessages->add("battle running");
    }
}

void eol::process(const battle_countdown_ended&) {
    if (!current_battle) {
        LOG_ERROR("Received battle_countdown_ended message, but no battle is active");
        return;
    }

    current_battle->in_countdown = false;
    current_battle->local_start_ms = std::min(current_battle->local_start_ms, get_milliseconds());
    StatusMessages->add("battle running");
}

void eol::process(const restore_apple_battle_progress& e) {
    static_assert(std::is_same_v<decltype(e.apples_taken), decltype(online_apple_battle.taken)>);
    std::ranges::copy(e.apples_taken, online_apple_battle.taken);

    auto apple_count = std::ranges::count(e.apples_taken, true);
    StatusMessages->add(std::format("apple battle progress restored ({} apple{} taken)",
                                    apple_count, apple_count == 1 ? "" : "s"));
}

void eol::process(const battle_ended& be) {
    set_battle_results_title("results");
    current_battle.reset();
    online_apple_battle.clear();
    StatusMessages->add(be.aborted ? "battle aborted"
                                   : std::format("battle over ({} for results)",
                                                 dik_to_string(EolSettings->battle_results_key())));
}

void eol::toggle_battle_status() const {
    EolSettings->set_show_battle_status(!EolSettings->show_battle_status());
    StatusMessages->add(EolSettings->show_battle_status() ? "battle status line shown"
                                                          : "battle status line hidden");
}

void eol::toggle_show_battle_leader() const {
    EolSettings->set_show_battle_leader(!EolSettings->show_battle_leader());
    StatusMessages->add(EolSettings->show_battle_leader() ? "leader from battle status shown"
                                                          : "leader from battle status hidden");
}

void eol::upsert_leaderboard_entry(const battle_leaderboard_entry& entry, uint16_t rank) {
    // Reconnecting mid-battle assigns a new kuski id, so the stale line is only
    // found by nick; multi lines may also arrive with the pair swapped.
    auto nick_eq = [](const char* a, const char* b) { return a && b && strcmpi(a, b) == 0; };
    const char* nick = find_nick(entry.kuski_id);
    const char* nick2 = find_nick(entry.kuski_id2);
    std::erase_if(battle_leaderboard_, [&](const battle_leaderboard_entry& e) {
        const char* e_nick = find_nick(e.kuski_id);
        const char* e_nick2 = find_nick(e.kuski_id2);
        return ((e.kuski_id == entry.kuski_id || nick_eq(e_nick, nick)) &&
                (e.kuski_id2 == entry.kuski_id2 || nick_eq(e_nick2, nick2))) ||
               ((e.kuski_id == entry.kuski_id2 || nick_eq(e_nick, nick2)) &&
                (e.kuski_id2 == entry.kuski_id || nick_eq(e_nick2, nick)));
    });
    size_t idx = std::min<size_t>(rank, battle_leaderboard_.size());
    battle_leaderboard_.insert(battle_leaderboard_.begin() + idx, entry);
    sync_battle_results_table();
}

void eol::sync_battle_results_table() {
    battle_results_table.clear_rows();

    for (size_t i = 0; i < battle_leaderboard_.size(); i++) {
        const battle_leaderboard_entry& entry = battle_leaderboard_[i];
        std::string nick = entry.kuski_id2 != 0
                               ? std::format("{}. {} & {}", i + 1, lookup_nick(entry.kuski_id),
                                             lookup_nick(entry.kuski_id2))
                               : std::format("{}. {}", i + 1, lookup_nick(entry.kuski_id));
        std::string result =
            format_battle_result(battle_leaderboard_type_, entry.score, entry.apple_count);
        battle_results_table.add_row({std::move(nick), std::move(result)});
    }
}

void eol::process(const battle_line_update& e) {
    upsert_leaderboard_entry({.kuski_id = e.kuski_id,
                              .kuski_id2 = e.kuski_id2,
                              .score = e.score,
                              .apple_count = e.apple_count},
                             e.rank);
}

void eol::process(const battle_time_sync& bts) {
    if (!current_battle) {
        LOG_ERROR("Received battle_time_sync message, but no battle is active");
        return;
    }

    current_battle->local_start_ms = bts.local_start_ms;
}

static int battle_status_y(const abc8& font) {
    return 15 + font.line_height() * (1 + EolSettings->chat_lines());
}

std::string eol::battle_status_line() const {
    const std::string type_text =
        format_type_with_cripples(current_battle->type, current_battle->attributes);
    const std::string level_text = format_level(current_battle->level_filename);
    const std::string duration_text = format_hms(current_battle->duration * 60);
    const std::string_view designer = lookup_nick(current_battle->designer_id);

    const long long target_ms =
        current_battle->in_countdown
            ? current_battle->local_start_ms
            : current_battle->local_start_ms + current_battle->duration * 60000LL;
    const long long left_ms = target_ms - get_milliseconds();
    const std::string time_text = format_hms(static_cast<int>((left_ms + 999) / 1000));

    std::string out;
    if (current_battle->in_countdown && current_battle->type == BattleType::FlagTag) {
        out = std::format("{} in {} by {} - flag will be given in {} ({})", type_text, level_text,
                          designer, time_text, duration_text);
    } else if (current_battle->in_countdown) {
        out = std::format("{} in {} by {} starts in {} ({})", type_text, level_text, designer,
                          time_text, duration_text);
    } else if (current_battle->type == BattleType::HourTT) {
        out = std::format("{} by {} ends in {}", type_text, designer, time_text);
    } else {
        out = std::format("{} in {} by {} ends in {} / {}", type_text, level_text, designer,
                          time_text, duration_text);
    }

    if ((current_battle->attributes & BattleAttributes::Uploaded) &&
        !current_battle->download_requested) {
        out += std::format(" ({} to {})", dik_to_string(EolSettings->download_battle_level_key()),
                           current_battle->level_exists ? "rewrite" : "download");
    }

    return out;
}

void eol::render_battle_status(pic8& dest, abc8& font) const {
    if (!EolSettings->show_battle_status() || !current_battle) {
        return;
    }

    const std::string line = battle_status_line();
    font.write_centered(&dest, dest.get_width() / 2, battle_status_y(font), line.c_str());
}

std::string eol::battle_leader_line() const {
    std::string flag_text;
    if (current_battle->type == BattleType::FlagTag && current_battle->flag_owner_id &&
        (*current_battle->flag_owner_id != id || proto.playing_battle_level())) {
        flag_text = std::format("{} has the flag", lookup_nick(*current_battle->flag_owner_id));
    }

    if (!(current_battle->attributes & BattleAttributes::SeeTimes)) {
        return flag_text.empty() ? "Times hidden" : flag_text;
    }

    if (battle_leaderboard_.empty()) {
        return flag_text;
    }

    const battle_leaderboard_entry& leader = battle_leaderboard_.front();
    if (leader.score == 0 && leader.apple_count == 0) {
        return flag_text;
    }

    // An unfinished internal counts as STATS_MAX_TIME, so this total means nothing was finished.
    if (current_battle->type == BattleType::HourTT &&
        leader.score == (INTERNAL_LEVEL_COUNT - 1) * STATS_MAX_TIME) {
        return flag_text;
    }

    const std::string result =
        format_battle_result(current_battle->type, leader.score, leader.apple_count);
    std::string line =
        leader.kuski_id2 != 0
            ? std::format("Battle leaders: {} & {} {}", lookup_nick(leader.kuski_id),
                          lookup_nick(leader.kuski_id2), result)
            : std::format("Battle leader: {} {}", lookup_nick(leader.kuski_id), result);
    if (!flag_text.empty()) {
        line += std::format(", {}", flag_text);
    }
    return line;
}

void eol::render_battle_leader(pic8& dest, abc8& font) const {
    if (!EolSettings->show_battle_leader() || !EolSettings->show_battle_status() ||
        !current_battle) {
        return;
    }

    const std::string line = battle_leader_line();
    if (line.empty()) {
        return;
    }

    const int y = battle_status_y(font) - font.line_height();
    font.write_centered(&dest, dest.get_width() / 2, y, line.c_str());
}

void eol::render_battle_countdown(pic8& dest, abc8& large_font, abc8& data_font) const {
    if (!current_battle || !has_countdown(current_battle->type) ||
        current_battle->countdown_seconds == 0 || !proto.playing_battle_level()) {
        return;
    }

    const long long remaining_ms = current_battle->local_start_ms - get_milliseconds();

    std::string text;
    if (current_battle->in_countdown && remaining_ms > 0) {
        text = std::format("{}", std::max(1LL, (remaining_ms + 999) / 1000));
    } else if (remaining_ms > -1000) {
        // Show for the first second after the battle started
        text = current_battle->type == BattleType::FlagTag ? "0" : "GOOOOO!!!";
    } else {
        return;
    }

    const int y = eol_table::table_y_offset(dest, data_font) - 106;
    large_font.write_centered(&dest, dest.get_width() / 2, y, text.c_str());
}

void eol::process(const battle_queue_update& e) {
    battle_queue_ = e.entries;
    sync_battle_queue_table();
}

void eol::sync_battle_queue_table() {
    battle_queue_table.clear_rows();
    for (const battle_queue_entry& entry : battle_queue_) {
        std::string_view nick = lookup_nick(entry.designer_id);
        std::string duration =
            std::format("{} min{}", entry.duration_minutes, entry.duration_minutes == 1 ? "" : "s");
        battle_queue_table.add_row(
            {std::string(nick), format_battle_type(entry.battle_type), std::move(duration)});
    }
}

bool eol::update_battle_rec(const struct exit_level& el) {
    if (proto.pending_battle_rec_battle_id()) {
        return true;
    }

    if (!proto.in_battle_level() || !current_battle || current_battle->in_countdown) {
        return false;
    }

    const driver& d = el.driv;

    switch (current_battle->type) {
    case BattleType::Normal:
    case BattleType::FinishCount:
    case BattleType::FirstFinish:
    case BattleType::Slowness: {
        const bool finished = d.finish_time != 0;
        const int apple_count = d.mot->apple_count - d.mot->apple_bug_count;
        const bool all_apples = el.level_apple_count == apple_count;
        const bool accept_bugs = current_battle->attributes & BattleAttributes::AcceptBugs;
        const bool better_result =
            ((current_battle->type == BattleType::Normal ||
              current_battle->type == BattleType::FinishCount) &&
             el.time < battle_pr.result) ||
            (current_battle->type == BattleType::Slowness && el.time > battle_pr.result);
        if (finished && (all_apples || accept_bugs) && (!battle_pr.result || better_result)) {
            battle_pr.result = el.time;
            battle_pr.apple_count = apple_count;
            return true;
        }

        if ((!finished || !all_apples) && !battle_pr.result &&
            apple_count > battle_pr.apple_count) {
            battle_pr.apple_count = apple_count;
            return true;
        }
        break;
    }
    case BattleType::OneLife:
        if (!battle_pr.result) {
            battle_pr.result = el.time;
            return true;
        }
        break;
    case BattleType::LastCounts:
        return true;
    case BattleType::Survivor:
        if (!battle_pr.result || el.time > battle_pr.result) {
            battle_pr.result = el.time;
            return true;
        }
        break;
    case BattleType::Speed:
        if (!battle_pr.result || d.stats.max_speed > battle_pr.result) {
            battle_pr.result = d.stats.max_speed;
            return true;
        }
        break;
    case BattleType::HourTT:
    case BattleType::FlagTag:
    case BattleType::Apple:
        break;
    }

    return false;
}
