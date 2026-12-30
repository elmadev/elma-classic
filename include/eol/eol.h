#ifndef EOL_EOL_H
#define EOL_EOL_H

#include "eol/eol_events.h"
#include "eol/eol_table.h"
#include "eol/protocol.h"
#include <optional>
#include <ranges>
#include <string>
#include <string_view>
#include <vector>

class abc8;
struct driver;
class pic8;

class eol {
  public:
    eol();

    void connect() { proto.connect(); }
    bool connected() const { return proto.connected(); }
    void disconnect() {
        proto.disconnect();
        reset();
    }
    void tick() { proto.tick(); }
    void reset();

    const char* short_nick() { return short_nick_; }
    pic8* shirt() const { return shirt_; }

    std::string battle_rec_name(std::string_view level_name, uint32_t battle_id);

    bool play_offline() const { return proto.play_offline(); }

    void process(const login&);
    void process(const new_kuski&);
    void process(const kuski_logout&);
    void process(const kuski_set_level&);
    void process(const kuski_new_shirt& ns);
    void process(const chat_message&);
    void process(const private_message&);
    void process(const team_message&);
    void process(const info_message&);
    void process(const spy_data&);
    void process(const spy_apple_data&);
    void process(const stop_spy_data&);
    void process(const server_config&);
    void process(const battle_started&);
    void process(const battle_countdown_ended&);
    void process(const battle_ended&);
    void process(const battle_time_sync&);
    void process(const battle_line_update&);
    void process(const flag_owner_changed&);
    void process(const battle_queue_update&);
    void process(const finished_time&);
    void process(const best_times_update&);
    void process(const restore_apple_battle_progress&);
    void process(const level_download&);
    void process(const battle_win_rec_download&);
    void process(const invalid_version&);

    void download_level(std::string_view name);
    void download_battle_level();
    void download_battle_win_rec() { proto.send(battle_win_rec_download_request{}); }

    void enter_level(const char* level_name, const level* lev, EnterMode mode, driver* driv1,
                     driver* driv2);
    void exit_level(const driver& d, const level* lev, double time, int level_apple_count,
                    bool spying);
    void send_chat(std::string_view message);
    void send_kuski_data(double time, driver& driv);

    void set_table(TableType);
    void render_table(pic8& dest, abc8& title_font, abc8& data_font) const;

    auto kuskis() const {
        return kuskis_ |
               std::views::filter([](const kuski& k) { return k.is_online && k.is_player; });
    }
    void toggle_battle_status() const;
    void toggle_show_battle_leader() const;
    void render_battle_status(pic8& dest, abc8& font) const;
    void render_battle_leader(pic8& dest, abc8& font) const;
    void render_battle_countdown(pic8& dest, abc8& large_font, abc8& data_font) const;

    bool in_apple_battle() const;
    // Was any apple taken this run (in an apple battle)
    bool apple_battle_apple_taken() const { return apple_battle_apple_taken_; }
    bool battle_hides_exit() const;
    bool battle_hides_times() const;
    std::optional<BattleAttributes::Kind> battle_cripples() const;
    bool kuski_has_flag(unsigned int kuski_id) const;
    bool own_bike_has_flag() const;

    bool bike_frozen_by_countdown() const;

    void record_apple_taken(motorst* mot, int object_index, int num_apples);

    void toggle_battle_results() { set_table(TableType::BattleResults); }
    void toggle_battle_queue() { set_table(TableType::BattleQueue); }
    void toggle_finished_times() { set_table(finished_times_table_type()); }
    void cycle_finished_times_filter();
    void clear_finished_times();
    void cycle_help_table();
    void toggle_best_times() { set_table(TableType::BestTimes); }

    const kuski* spy_kuski();
    void spy_next_kuski();
    void spy_prev_kuski();
    void update_spy_kuskis();

    void toggle_team_chat();
    void cycle_shown_to();
    void announce_shown_to();

    void pm_next_kuski();
    void pm_prev_kuski();
    void pm_jump_to_char(char c);
    void clear_pm_kuski();
    std::string chat_prompt() const;

    static pic8* load_shirt(std::string_view nick);

    bool levels_locked() const { return levels_locked_; }
    void toggle_levels_locked() { levels_locked_ = !levels_locked_; }

  private:
    eol_table* table_for(TableType);
    void select_table(TableType);
    void sync_players_online_table();
    void sync_battle_results_table();
    void sync_battle_queue_table();
    bool in_finished_times_view(const finished_time&) const;
    void sync_finished_times_table();

    void set_battle_results_title(const char* label);
    std::string battle_status_line() const;
    std::string battle_leader_line() const;

    void record_apple_for_apple_battle(int object_index);

    const std::vector<kuski>& all_kuskis() const { return kuskis_; }
    const char* find_nick(unsigned int kuski_id) const;
    std::string_view lookup_nick(unsigned int kuski_id) const;
    void send_chat_line(std::string_view message);

    static std::string format_level(std::string_view level);

    struct battle_leaderboard_entry {
        unsigned int kuski_id;
        unsigned int kuski_id2;
        uint32_t score;
        uint16_t apple_count;
    };
    void upsert_leaderboard_entry(const battle_leaderboard_entry& entry, uint16_t rank);

    bool update_battle_rec(const struct exit_level& el);

    protocol proto;
    unsigned int id;
    unsigned int id2;
    char short_nick_[4] = {};
    pic8* shirt_ = nullptr;
    std::vector<kuski> kuskis_;
    std::optional<battle> current_battle;
    struct {
        std::optional<double> result;
        uint32_t apple_count = 0;
    } battle_pr;
    apple_battle_progress online_apple_battle;
    std::vector<battle_leaderboard_entry> battle_leaderboard_;
    BattleType battle_leaderboard_type_ = BattleType::Normal;
    std::vector<battle_queue_entry> battle_queue_;
    enum class FinishedTimesFilter { All, Internal, External, Multi };
    FinishedTimesFilter finished_times_filter_ = FinishedTimesFilter::All;
    TableType finished_times_table_type() const {
        return finished_times_filter_ == FinishedTimesFilter::Multi ? TableType::FinishedMultiTimes
                                                                    : TableType::FinishedTimes;
    }
    std::vector<finished_time> finished_times_;
    eol_table* cur_table;
    eol_table help_table;
    eol_table players_online_table;
    eol_table battle_results_table;
    eol_table battle_queue_table;
    eol_table finished_times_table;
    eol_table best_times_table;
    std::optional<unsigned int> spy_kuski_id;
    int min_spy_frames = 3;
    bool is_team_chat = false;
    std::optional<unsigned int> pm_kuski_id;
    bool levels_locked_ = true;
    bool apple_battle_apple_taken_ = false;
};

extern eol* EolClient;

#endif
