#include "eol/eol.h"
#include "eol/console.h"
#include "eol/help_table.h"
#include "eol/settings.h"
#include "eol/status_messages.h"
#include "game/driver.h"
#include "level/level.h"
#include "log.h"
#include "menu/external.h"
#include "pic/pic8.h"
#include "platform/implementation.h"
#include "platform/utils.h"
#include "util/util.h"
#include <algorithm>
#include <cctype>
#include <cstring>
#include <ctime>
#include <filesystem>
#include <format>
#include <fstream>
#include <string>
#include <string_view>

eol* EolClient = nullptr;

static tm local_tm(uint64_t unix_timestamp) {
    time_t t = static_cast<time_t>(unix_timestamp);
    tm tm{};
#ifdef _WIN32
    localtime_s(&tm, &t);
#else
    localtime_r(&t, &tm);
#endif
    return tm;
}

static kuski* get_kuski(std::vector<kuski>& kuskis, unsigned int id) {
    for (kuski& k : kuskis) {
        if (k.id == id) {
            return &k;
        }
    }

    return nullptr;
}

static kuski* get_kuski(std::vector<kuski>& kuskis, std::string_view nick) {
    auto it = std::ranges::find_if(
        kuskis, [&](kuski& k) { return std::string_view{k.nick} == nick && k.is_player; });
    return it != kuskis.end() ? &*it : nullptr;
}

eol::eol()
    : proto(*this),
      id(0),
      id2(0),
      cur_table(nullptr),
      help_table("Help"),
      players_online_table("Players online"),
      battle_results_table("Battle results"),
      battle_queue_table("Battle queue"),
      finished_times_table("Finished times"),
      best_times_table("Best times") {
    help_table.set_overflow(eol_table::Overflow::WrapGroups);
    players_online_table.add_column(100, eol_table::Align::Left);
    players_online_table.add_column(100, eol_table::Align::Right);
    battle_results_table.add_column(100, eol_table::Align::Left);
    battle_results_table.add_column(100, eol_table::Align::Right);
    battle_queue_table.add_column(80, eol_table::Align::Left);
    battle_queue_table.add_column(160, eol_table::Align::Center);
    battle_queue_table.add_column(80, eol_table::Align::Right);
    finished_times_table.add_column(130, eol_table::Align::Left);
    finished_times_table.add_column(160, eol_table::Align::Center);
    finished_times_table.add_column(80, eol_table::Align::Right);
    finished_times_table.set_overflow(eol_table::Overflow::NewestRows);
    best_times_table.add_column(100, eol_table::Align::Left);
    best_times_table.add_column(100, eol_table::Align::Right);
    // Zero width so legacy source labels hang off the right edge, keeping
    // rank/nick/time centered under the title.
    best_times_table.add_column(0, eol_table::Align::Left);
}

void eol::reset() {
    id = 0;
    id2 = 0;
    delete shirt_;
    shirt_ = nullptr;
    kuskis_.clear();
    current_battle.reset();
    online_apple_battle.clear();
    battle_queue_.clear();
    set_table(TableType::None);
    spy_kuski_id.reset();
    apple_battle_apple_taken_ = false;
}

static void set_short_nick(const std::string& nick, char* short_nick) {
    size_t j = 0;
    for (char c : nick) {
        if (std::isalnum(static_cast<unsigned char>(c))) {
            short_nick[j++] = c;
            short_nick[j] = 0;
            if (j == 3) {
                break;
            }
        }
    }
}

std::string eol::battle_rec_name(std::string_view level_name, uint32_t battle_id) {
    return std::format("{}_{:03d}{}.rec", level_name, battle_id % 1000, short_nick_);
}

void eol::process(const login& l) {
    if (l.success) {
        if (id != l.id || id2 != l.id2) {
            StatusMessages->add("login successful");
            id = l.id;
            id2 = l.id2;

            kuski self{};
            self.id = id;
            std::string nick = EolSettings->nick();
            set_short_nick(nick, short_nick_);
            strncpy(self.nick, nick.c_str(), sizeof(self.nick) - 1);
            shirt_ = load_shirt(nick);
            self.is_player = true;
            self.is_online = true;
            process(new_kuski{self});

            if (id2 != 0 && id2 != id) {
                self.id = id2;
                self.is_player = false;
                process(new_kuski{self});
            }
        }
    } else {
        StatusMessages->add("login unsuccessful");
    }
}

pic8* eol::load_shirt(std::string_view nick) {
    constexpr int SHIRT_BMP_WIDTH_MIN = 149;
    constexpr int SHIRT_BMP_WIDTH_MAX = 152;
    constexpr int SHIRT_BMP_HEIGHT = 101;

    char path[4 + sizeof(kuski::nick) + 4 + 1] = {};
    std::format_to_n(path, sizeof(path) - 1, "bmp/{}.bmp", nick);

    pic8* pic_shirt = pic8::from_bmp(path);
    if (pic_shirt && pic_shirt->get_width() >= SHIRT_BMP_WIDTH_MIN &&
        pic_shirt->get_width() <= SHIRT_BMP_WIDTH_MAX &&
        pic_shirt->get_height() <= SHIRT_BMP_HEIGHT) {
        return pic_shirt;
    }

    return nullptr;
}

void eol::process(const new_kuski& nk) {
    auto pos = std::ranges::lower_bound(
        kuskis_, nk.k.nick, [](const char* a, const char* b) { return strcmpi(a, b) < 0; },
        [](const kuski& k) { return k.nick; });
    kuski k = nk.k;
    if (k.is_player && k.is_online) {
        k.shirt = load_shirt(k.nick);
    }
    kuskis_.insert(pos, k);
    sync_players_online_table();
}

void eol::process(const kuski_logout& kl) {
    if (pm_kuski_id && (*pm_kuski_id == kl.id || *pm_kuski_id == kl.id2)) {
        StatusMessages->add(std::format("{} logged out, cancelling PM", lookup_nick(*pm_kuski_id)));
        pm_kuski_id.reset();
        if (Console->is_input_active() && !Console->in_command_prompt()) {
            Console->deactivate_input();
        }
    }

    if (spy_kuski_id && (*spy_kuski_id == kl.id || *spy_kuski_id == kl.id2)) {
        StatusMessages->add(
            std::format("{} logged out, cancelling spy", lookup_nick(*spy_kuski_id)));
        spy_kuski_id.reset();
    }

    for (kuski& k : kuskis_) {
        if (k.id == kl.id || k.id == kl.id2) {
            k.is_online = false;
            k.clear_spy_data();
            if (spy_kuski_id && *spy_kuski_id == k.id) {
                spy_kuski_id.reset();
            }
        }
    }
    sync_players_online_table();
}

void eol::process(const kuski_set_level& l) {
    kuski* k = get_kuski(kuskis_, l.id);
    if (!k) {
        return;
    }

    strncpy(k->level, (const char*)l.level, MAX_FILENAME_LEN);
    k->multi = l.multi;
    sync_players_online_table();
}

void eol::process(const kuski_new_shirt& ns) {
    kuski* k = get_kuski(kuskis_, ns.nick);
    if (!k) {
        return;
    }

    std::error_code ec;
    std::filesystem::create_directory("bmp", ec);
    if (ec) {
        LOG_ERROR("Failed to create bmp directory!");
        return;
    }

    std::string path = std::format("bmp/{}.bmp", (const char*)k->nick);
    std::ofstream file(path, std::ios::binary);
    file.write((const char*)ns.data.data(), ns.data.size());
    file.flush();
    delete k->shirt;
    k->shirt = load_shirt(k->nick);
}

void eol::sync_players_online_table() {
    players_online_table.clear_rows();
    std::vector<const kuski*> by_id;
    by_id.reserve(kuskis_.size());
    for (const kuski& k : kuskis()) {
        by_id.push_back(&k);
    }
    // "players online" table is ordered by login time, so sort by id
    std::ranges::sort(by_id, {}, &kuski::id);
    for (const kuski* k : by_id) {
        players_online_table.add_row({std::format("{}{}", k->nick, k->multi ? " (M)" : ""),
                                      strlen(k->level) > 0 ? format_level(k->level) : ""});
    }
}

const char* eol::find_nick(unsigned int kuski_id) const {
    auto match = std::ranges::find(all_kuskis(), kuski_id, &kuski::id);
    return match != all_kuskis().end() ? match->nick : nullptr;
}

std::string_view eol::lookup_nick(unsigned int kuski_id) const {
    const char* nick = find_nick(kuski_id);
    return nick ? nick : "?";
}

void eol::process(const finished_time& ft) {
    constexpr size_t MAX_FINISHED_TIMES = 500;

    if (!get_kuski(kuskis_, ft.kuski_id)) {
        return;
    }
    if (ft.kuski_id2 != 0 && !get_kuski(kuskis_, ft.kuski_id2)) {
        return;
    }

    finished_times_.push_back(ft);
    if (finished_times_.size() > MAX_FINISHED_TIMES) {
        finished_times_.erase(finished_times_.begin());
    }
    sync_finished_times_table();
}

bool eol::in_finished_times_view(const finished_time& ft) const {
    bool multi_finish = ft.kuski_id2 != 0;
    switch (finished_times_filter_) {
    case FinishedTimesFilter::All:
        return !multi_finish;
    case FinishedTimesFilter::Internal:
        return !multi_finish && get_internal_index(ft.level).has_value();
    case FinishedTimesFilter::External:
        return !multi_finish && !get_internal_index(ft.level).has_value();
    case FinishedTimesFilter::Multi:
        return multi_finish;
    }
    return false;
}

void eol::sync_finished_times_table() {
    finished_times_table.clear_rows();
    for (const finished_time& ft : finished_times_) {
        if (!in_finished_times_view(ft)) {
            continue;
        }

        std::string nick(lookup_nick(ft.kuski_id));
        if (ft.kuski_id2 != 0) {
            nick += std::format(" & {}", lookup_nick(ft.kuski_id2));
        }
        char time_buf[32] = "";
        util::text::centiseconds_to_string(int(ft.time), time_buf, true, true);
        finished_times_table.add_row({nick, format_level(ft.level), time_buf});
    }
}

void eol::cycle_finished_times_filter() {
    if (cur_table != &finished_times_table) {
        return;
    }

    switch (finished_times_filter_) {
    case FinishedTimesFilter::All:
        finished_times_filter_ = FinishedTimesFilter::Internal;
        finished_times_table.set_title("Finished internal times");
        break;
    case FinishedTimesFilter::Internal:
        finished_times_filter_ = FinishedTimesFilter::External;
        finished_times_table.set_title("Finished external times");
        break;
    case FinishedTimesFilter::External:
        finished_times_filter_ = FinishedTimesFilter::Multi;
        finished_times_table.set_title("Finished multi times");
        finished_times_table.set_column_width(0, 130);
        break;
    case FinishedTimesFilter::Multi:
        finished_times_filter_ = FinishedTimesFilter::All;
        finished_times_table.set_title("Finished times");
        finished_times_table.set_column_width(0, 80);
        break;
    }
    select_table(finished_times_table_type());
    sync_finished_times_table();
}

void eol::clear_finished_times() {
    if (cur_table != &finished_times_table) {
        return;
    }

    finished_times_.clear();
    sync_finished_times_table();
}

void eol::process(const best_times_update& bt) {
    best_times_table.set_title(bt.has_accept_bugs ? "Best times (Apple bugs allowed)"
                                                  : "Best times");
    best_times_table.clear_rows();

    if (bt.entries.empty()) {
        return;
    }

    size_t rank_width = 2;

    // A multi-digit PR position widens the rank column of every row so the dots line up.
    if (bt.kuski_pr_separately) {
        rank_width = std::max<size_t>(2, std::to_string(bt.kuski_pr_position).size());
    }

    auto add_entry = [&](const best_times_entry& e, uint32_t rank) {
        char time_buf[32] = "";
        if (e.time <= 0) {
            // Levels with hidden times but visible positions
            // report 0 for everyone but yourself.
            strcpy(time_buf, "hidden");
        } else {
            util::text::centiseconds_to_string(e.time, time_buf, true, true);
        }

        std::string flags;
        if (!e.legacy_label.empty() || e.is_bug) {
            flags = std::format(" {}{}{}", e.legacy_label, e.legacy_label.empty() ? "" : " ",
                                e.is_bug ? "(bug)" : "");
        }

        best_times_table.add_row(
            {std::format("{:>{}}. {}", rank, rank_width, e.nick), time_buf, std::move(flags)});
    };

    size_t top_count = bt.entries.size() - (bt.kuski_pr_separately ? 1 : 0);
    for (size_t i = 0; i < top_count; i++) {
        add_entry(bt.entries[i], i + 1);
    }

    // Kuskis own PR when outside the list, behind a "..." separator if there is a gap.
    if (bt.kuski_pr_separately) {
        if (bt.kuski_pr_position > bt.entries.size()) {
            best_times_table.add_row({std::format("{:>{}}", "...", rank_width + 1), "", ""});
        }
        add_entry(bt.entries.back(), bt.kuski_pr_position);
    }
}

void eol::process(const chat_message& msg) {
    std::string_view nick = lookup_nick(msg.kuski_id);
    tm tm = local_tm(msg.unix_timestamp);
    std::string line = std::format("{:02}:{:02}:{:02} <{}> {}", tm.tm_hour, tm.tm_min, tm.tm_sec,
                                   nick, (const char*)msg.message);
    Console->add_line(line, console::LineType::Chat);
}

void eol::process(const private_message& msg) {
    std::string_view from_nick = lookup_nick(msg.from_kuski_id);
    std::string_view to_nick = lookup_nick(msg.to_kuski_id);
    tm tm = local_tm(msg.unix_timestamp);
    std::string line = std::format("{:02}:{:02}:{:02} <{}>-><{}> {}", tm.tm_hour, tm.tm_min,
                                   tm.tm_sec, from_nick, to_nick, (const char*)msg.message);
    Console->add_line(line, console::LineType::Pm);
}

void eol::process(const team_message& msg) {
    std::string_view nick = lookup_nick(msg.from_kuski_id);
    tm tm = local_tm(msg.unix_timestamp);
    std::string line = std::format("{:02}:{:02}:{:02} [Team] <{}> {}", tm.tm_hour, tm.tm_min,
                                   tm.tm_sec, nick, (const char*)msg.message);
    Console->add_line(line, console::LineType::Team);
}

void eol::process(const info_message& msg) { StatusMessages->add(msg.message); }

void eol::process(const spy_data& sd) {
    kuski* k = get_kuski(kuskis_, sd.kuski_id);
    if (k) {
        k->add_spy_data(sd, min_spy_frames);
    }
}

void eol::process(const spy_apple_data& sd) {
    kuski* k = get_kuski(kuskis_, sd.kuski_id);
    if (!k) {
        return;
    }

    if (sd.reset) {
        k->clear_apple_data();
    }

    for (int i = 0; i < MAX_OBJECTS; ++i) {
        if (sd.apples_taken[i]) {
            k->apples_taken[i] = true;
        }
    }
}

void eol::process(const stop_spy_data& sd) {
    kuski* k = get_kuski(kuskis_, sd.kuski_id);
    if (k) {
        k->stop_spy_data();
    }
}

void eol::process(const server_config& sc) { min_spy_frames = sc.min_spy_frames; }

void eol::process(const level_download& ld) {
    const char* level_name = (const char*)ld.level;
    switch (ld.result) {
    case DownloadResult::Success: {
        for (char c : ld.level) {
            if (c && !util::text::is_filename_char(c)) {
                StatusMessages->add(std::format("error: level {}.lev failed download", level_name));
                return;
            }
        }
        std::string path = std::format("lev/{}.lev", level_name);
        std::ofstream file(path, std::ios::binary);
        file.write((const char*)ld.data.data(), ld.data.size());
        invalidate_external_levels();
        if (current_battle && strcmp(level_name, current_battle->level_filename) == 0) {
            current_battle->level_exists = true;
        }
        StatusMessages->add(std::format("level {}.lev downloaded", level_name));
        break;
    }
    case DownloadResult::Fail:
        StatusMessages->add(std::format("error: level {}.lev failed download", level_name));
        break;
    case DownloadResult::NotFound:
        StatusMessages->add(std::format("level {}.lev not saved in the database", level_name));
        break;
    }
}

void eol::process(const battle_win_rec_download& rd) {
    const char* rec_name = (const char*)rd.rec;
    switch (rd.result) {
    case DownloadResult::Success: {
        for (char c : rd.rec) {
            if (c && !util::text::is_filename_char(c)) {
                StatusMessages->add(
                    std::format("error: rec {}.rec has invalid characters", rec_name));
                return;
            }
        }
        std::string path = std::format("rec/{}.rec", rec_name);
        std::ofstream file(path, std::ios::binary);
        if (file) {
            file.write((const char*)rd.data.data(), rd.data.size());
            StatusMessages->add(std::format("replay {}.rec downloaded", rec_name));
        } else {
            StatusMessages->add(std::format("error: failed to write {}.rec", rec_name));
        }
        break;
    }
    case DownloadResult::Fail:
        StatusMessages->add(std::format("error: rec {}.rec failed download", rec_name));
        break;
    case DownloadResult::NotFound:
        /* unreachable for battle win rec */
        LOG_ERROR("battle win rec not found!");
        break;
    }
}

void eol::process(const invalid_version& msg) {
    EolSettings->set_play_offline(true);
    disconnect();
    StatusMessages->add(msg.message);
}

void eol::download_level(std::string_view name) {
    level_download_request req{};
    int size = std::min(name.size(), sizeof(req.level) - 1);
    strncpy((char*)req.level, name.data(), size);
    proto.send(req);
}

void eol::download_battle_level() {
    if (!current_battle) {
        return;
    }
    // Internal battles, 1H TT, etc don't have level files.
    if (!(current_battle->attributes & BattleAttributes::Uploaded)) {
        return;
    }
    if (current_battle->download_requested) {
        return;
    }

    proto.send(battle_level_download_request{});
    current_battle->download_requested = true;
}

void eol::enter_level(const char* level_name, const level* lev, EnterMode mode, driver* driv1,
                      driver* driv2) {
    apple_battle_apple_taken_ = false;

    struct enter_level el{
        .lev = lev, .name = level_name, .mode = mode, .driv1 = driv1, .driv2 = driv2};
    proto.send(el);

    if ((mode == EnterMode::Play || mode == EnterMode::Spy) && in_apple_battle()) {
        online_apple_battle.apply(*lev);
    }

    if (cur_table == &help_table) {
        help_table_text::sync_table(help_table);
    }
}

void eol::record_apple_taken(motorst* mot, int object_index, int num_apples) {
    if (object_index < 0 || object_index >= MAX_OBJECTS) {
        LOG_ERROR("Calling record_apple_taken with invalid object index {}", object_index);
        return;
    }

    record_apple_for_apple_battle(object_index);

    proto.send(apple_taken{
        .mot = mot,
        .apple_index = static_cast<uint8_t>(object_index),
        .num_apples = static_cast<uint32_t>(num_apples),
    });
}

void eol::exit_level(const driver& d, const level* lev, double time, int level_apple_count,
                     bool spying) {
    for (kuski& k : kuskis_) {
        k.clear_spy_data();
        k.clear_apple_data();
    }

    spy_kuski_id.reset();
    struct exit_level fl{.driv = d, .time = time, .level_apple_count = level_apple_count};
    proto.send(fl);

    if (!spying && update_battle_rec(fl)) {
        std::string_view view;
        uint32_t battle_id = proto.pending_battle_rec_battle_id();
        if (battle_id) {
            view = proto.pending_battle_rec_level();
        } else {
            view = d.rec->level_filename;
            view.remove_suffix(strlen(".lev"));
            battle_id = proto.battle_id();
        }
        std::string rec_name = battle_rec_name(view, battle_id);
        recorder::save_rec_file(rec_name.c_str(), lev->level_id);
    }

    if (!spying) {
        struct upload_rec ur{.lev = lev, .name = d.rec->level_filename, .rec = d.rec};
        proto.send(ur);
    }
}

void eol::send_chat(std::string_view message) {
    constexpr size_t MAX_LEN = MAX_MESSAGE_LEN;
    constexpr size_t MAX_INPUT_LEN = MAX_LEN * 3;
    constexpr size_t SPLIT_MARGIN = 20;
    if (message.empty() || message.size() > MAX_INPUT_LEN) {
        return;
    }
    while (message.size() > MAX_LEN) {
        size_t split = message.rfind(' ', MAX_LEN);
        if (split == std::string_view::npos || split < MAX_LEN - SPLIT_MARGIN) {
            split = MAX_LEN;
        }
        send_chat_line(message.substr(0, split));
        message.remove_prefix(split);
        if (!message.empty() && message.front() == ' ') {
            message.remove_prefix(1);
        }
    }
    send_chat_line(message);
}

void eol::send_chat_line(std::string_view message) {
    if (pm_kuski_id) {
        proto.send(send_pm{.from_kuski_id = id,
                           .to_kuski_id = *pm_kuski_id,
                           .is_team_chat = false,
                           .message = message});
    } else if (is_team_chat) {
        proto.send(send_pm{
            .from_kuski_id = id, .to_kuski_id = 0, .is_team_chat = true, .message = message});
    } else {
        struct send_chat sc{.kuski_id = id, .message = message};
        proto.send(sc);
    }
}

void eol::send_kuski_data(double time, driver& d) {
    const struct send_kuski_data data{
        .kuski_id = id, .time = time, .mot = d.mot, .metadata = &d.meta};
    proto.send(data);
}

eol_table* eol::table_for(TableType table) {
    switch (table) {
    case TableType::None:
        return nullptr;
    case TableType::Help:
        return &help_table;
    case TableType::PlayersOnline:
        return &players_online_table;
    case TableType::BattleResults:
        return &battle_results_table;
    case TableType::BattleQueue:
        return &battle_queue_table;
    case TableType::FinishedTimes:
    case TableType::FinishedMultiTimes:
        return &finished_times_table;
    case TableType::BestTimes:
        return &best_times_table;
    }
    return nullptr;
}

void eol::select_table(TableType table) {
    cur_table = table_for(table);
    proto.send(show_table{.table = table});
}

void eol::set_table(TableType table) {
    select_table(cur_table == table_for(table) ? TableType::None : table);
}

void eol::cycle_help_table() {
    if (cur_table != &help_table) {
        select_table(TableType::Help);
        help_table_text::reset(help_table);
        return;
    }
    bool show = help_table_text::cycle(help_table);
    select_table(show ? TableType::Help : TableType::None);
}

void eol::render_table(pic8& dest, abc8& title_font, abc8& data_font) const {
    if (!cur_table) {
        return;
    }

    int reserved_lines = 5 + EolSettings->chat_lines();
    cur_table->render(dest, title_font, data_font, EolSettings->table_alignment(), reserved_lines);
}

const kuski* eol::spy_kuski() { return spy_kuski_id ? get_kuski(kuskis_, *spy_kuski_id) : nullptr; }

template <typename Range>
static void set_spy_kuski(std::optional<unsigned int>& spy_kuski_id, Range&& range) {
    bool found_current = !spy_kuski_id;

    for (const kuski& k : range) {
        if (spy_kuski_id && *spy_kuski_id == k.id) {
            found_current = true;
            continue;
        }

        if (!k.spy_data()) {
            continue;
        }

        if (found_current) {
            spy_kuski_id = k.id;
            StatusMessages->add(std::format("now observing {}", k.nick));
            return;
        }
    }

    if (spy_kuski_id) {
        spy_kuski_id.reset();
        StatusMessages->add("not observing anyone anymore");
    }
}

void eol::spy_next_kuski() { set_spy_kuski(spy_kuski_id, kuskis()); }

void eol::spy_prev_kuski() { set_spy_kuski(spy_kuski_id, std::views::reverse(kuskis())); }

void eol::toggle_team_chat() {
    is_team_chat = !is_team_chat;
    StatusMessages->add(is_team_chat ? std::format("Team chat on (press {} to chat)",
                                                   dik_to_string(EolSettings->chat_key()))
                                     : "Team chat off");
}

void eol::announce_shown_to() { proto.send(shown_to{.to = EolSettings->shown_to()}); }

void eol::cycle_shown_to() {
    switch (EolSettings->shown_to()) {
    case ShownTo::Everyone:
        EolSettings->set_shown_to(ShownTo::Team);
        StatusMessages->add("only players of your team can see you");
        break;
    case ShownTo::Team:
        EolSettings->set_shown_to(ShownTo::Nobody);
        StatusMessages->add("other players can't see you");
        break;
    case ShownTo::Nobody:
        EolSettings->set_shown_to(ShownTo::Everyone);
        StatusMessages->add("other players can see you");
        break;
    }
}

template <typename Range>
static void cycle_pm_kuski(std::optional<unsigned int>& pm_kuski_id, Range&& range) {
    bool found_current = !pm_kuski_id;

    for (const kuski& k : range) {
        if (pm_kuski_id && *pm_kuski_id == k.id) {
            found_current = true;
            continue;
        }

        if (found_current) {
            pm_kuski_id = k.id;
            return;
        }
    }

    // wraps through the "no target" slot, back to public/team chat
    pm_kuski_id.reset();
}

void eol::pm_next_kuski() { cycle_pm_kuski(pm_kuski_id, kuskis()); }

void eol::pm_prev_kuski() { cycle_pm_kuski(pm_kuski_id, std::views::reverse(kuskis())); }

void eol::pm_jump_to_char(char c) {
    // nearest nick at or after the character, else the alphabetically last one
    const kuski* last = nullptr;
    for (const kuski& k : kuskis()) {
        if (tolower((unsigned char)k.nick[0]) >= tolower((unsigned char)c)) {
            pm_kuski_id = k.id;
            return;
        }
        last = &k;
    }
    if (last) {
        pm_kuski_id = last->id;
    }
}

void eol::clear_pm_kuski() { pm_kuski_id.reset(); }

std::string eol::chat_prompt() const {
    if (pm_kuski_id) {
        return std::format("-><{}> ", lookup_nick(*pm_kuski_id));
    }
    if (is_team_chat) {
        return "[Team] ";
    }
    return "";
}

void eol::update_spy_kuskis() {
    const uint32_t now = static_cast<uint32_t>(get_milliseconds());
    for (kuski& k : kuskis_) {
        k.update_spy_data(now, min_spy_frames);
    }
}
