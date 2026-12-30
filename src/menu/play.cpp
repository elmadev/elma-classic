#include "menu/play.h"
#include "editor/editor.h"
#include "eol/eol.h"
#include "eol/settings.h"
#include "game/game.h"
#include "game/level_load.h"
#include "game/recorder.h"
#include "level/level.h"
#include "log.h"
#include "main.h"
#include "menu/best_times.h"
#include "menu/dialog.h"
#include "menu/external.h"
#include "menu/nav.h"
#include "menu/pic.h"
#include "menu/replay.h"
#include "menu/skip.h"
#include "physics/flagtag.h"
#include "physics/init.h"
#include "pic/abc8.h"
#include "platform/implementation.h"
#include "renderer/timer.h"
#include "util/util.h"
#include <algorithm>
#include <cstring>
#include <filesystem>
#include <format>
#include <optional>

static bool menu_overwrite(const std::string& filename) {
    menu_nav nav(filename + " already exists!");
    nav.y_entries = 200;
    nav.dy = 40;
    nav.y_title = 100;

    nav.add_row("Overwrite " + filename);
    nav.add_row("Cancel");
    return nav.navigate() == 0;
}

static void menu_save_play(int internal_index, const char* external_filename, int level_id,
                           int time) {
    // Get level name
    std::string level_name;
    if (external_filename) {
        level_name = external_filename;
    } else {
        level_name =
            std::format("{}: {}", internal_index + 1, get_internal_level_name(internal_index));
    }

    // Add level time
    if (time > 0) {
        char time_text[64];
        util::text::centiseconds_to_string(time, time_text, true, true);
        level_name = std::format("{} ({})", level_name, (const char*)time_text);
    }

    // Prompt for filename
    std::string prompt = std::format("{}\nPlease enter the filename:", level_name);
    std::string input = "";
    while (true) {
        std::optional<std::string> filename =
            menu_prompt_filename(prompt, input, MAX_REPLAY_NAME_LEN);
        if (!filename) {
            return;
        }

        // Confirm overwrite if file already exists
        input = *filename;
        std::string path = input + ".rec";
        std::string full_path = "rec/" + path;
        if (std::filesystem::exists(full_path)) {
            if (!menu_overwrite(path)) {
                continue;
            }
        }

        // Save file
        recorder::save_rec_file(path.c_str(), level_id);
        return;
    }
}

int update_top_ten(int time, char* time_message, int internal_index,
                   const char* external_filename) {
    // Check if internal or external
    bool external_level = external_filename != nullptr;

    time_message[0] = 0;

    if (OutOfBounds) {
        strcpy(time_message, "You Went Out of Bounds!");
        return -1;
    }

    // Dead
    if (time <= 0) {
        strcpy(time_message, "You Failed to Finish!");
        if (WhoDiedFirst == 1) {
            strcat(time_message, "    (A died first)");
        }
        if (WhoDiedFirst == 2) {
            strcat(time_message, "    (B died first)");
        }
        return -1;
    }

    if (!external_level) {
        State->reload_toptens();
    }

    // Display finish time
    char tmp[10];
    util::text::centiseconds_to_string(time, tmp);
    if (Single) {
        sprintf(time_message, "%s", tmp);
    } else {
        if (Player1Finished) {
            sprintf(time_message, "A:   %s", tmp);
        } else {
            sprintf(time_message, "B:   %s", tmp);
        }
    }

    // Grab top ten table
    topten_set* tten_set;
    if (external_level) {
        tten_set = &Level->toptens;
    } else {
        tten_set = &State->toptens[internal_index];
    }
    topten* tten = &tten_set->single;
    if (!Single) {
        tten = &tten_set->multi;
    }

    if (external_level && Level->file_has_changed(external_filename)) {
        menu_dialog("The level file has changed", "after it was loaded!",
                    "The time was not saved.");
        return 10;
    }

    // Calculate top ten position
    int rank = 0;
    while (rank < tten->times_count) {
        if (tten->times[rank] > time) {
            break;
        }
        rank++;
    }

    if (rank >= MAX_TIMES) {
        // Not in top ten
        return rank;
    }
    if (rank == 0) {
        strcat(time_message, "     Best Time!");
    } else if (rank != tten->times_count) {
        strcat(time_message, "     You Made the Top Ten");
    }

    // Shift existing times over by 1 rank
    for (int i = tten->times_count - 1; i >= rank; i--) {
        if (i >= MAX_TIMES - 1) {
            continue;
        }
        tten->times[i + 1] = tten->times[i];
        strncpy(tten->names1[i + 1], tten->names1[i], sizeof(player_name));
        strncpy(tten->names2[i + 1], tten->names2[i], sizeof(player_name));
    }

    // Add new time
    tten->times[rank] = time;
    strncpy(tten->names1[rank], State->player1, sizeof(player_name));
    strncpy(tten->names2[rank], State->player2, sizeof(player_name));
    tten->times_count = std::min(MAX_TIMES, tten->times_count + 1);

    // Save external levels (state.dat is not saved)
    if (external_level) {
        Level->save_topten(external_filename);
    }

    return rank;
}

void replay_previous_run() {
    load_level_play(Rec1->level_filename);
    bool reset_player_visibility = true;
    while (true) {
        Rec1->rewind();
        Rec2->rewind();
        if (replay_loop(Rec1->level_filename, !reset_player_visibility)) {
            if (Level->objects_flipped) {
                internal_error("replay_previous_run flipped!");
            }
            return;
        }
        reset_player_visibility = false;
    }
}

void replay_from_file(const char* filename) {
    bool reset_play_visibility = true;
    while (true) {
        Rec1->rewind();
        Rec2->rewind();
        if (replay_loop(filename, !reset_play_visibility)) {
            if (Level->objects_flipped) {
                internal_error("replay_from_file flipped!");
            }
            return;
        }
        if (Level->objects_flipped) {
            internal_error("replay_from_file flipped!");
        }
        reset_play_visibility = false;
    }
}

std::string format_rec_name(const std::string& level_name, char player, int time, int i,
                            bool apple_battle_rec) {
    // Excel column style numbering.
    // "a", "b", "c", ..., "z", "aa", "ab"
    const auto base26 = [](int value) -> std::string {
        std::string result = "";
        while (value > 0) {
            int mod = (value - 1) % 26;
            result.insert(result.begin(), static_cast<char>('a' + mod));
            value = (value - mod) / 26;
        }
        return result;
    };

    const auto format_time = [](int time) -> std::string {
        char text[100];
        util::text::centiseconds_to_string(time, text, true, true);
        std::string result = text;
        if (time >= 60000) {
            // Drop centiseconds if time is over 10 minutes
            result.erase(result.size() - 3);
        }
        // Remove colons
        std::erase(result, ':');
        return result;
    };

    std::string version = (apple_battle_rec || i > 1) ? base26(i) : "";
    std::string time_str = apple_battle_rec ? "apl" : format_time(time);

    // Trim down the length of the replay file to fit within the maximum length
    int len = level_name.length() + sizeof(player) + time_str.length() +
              std::max(1, (int)version.length());
    int overflow = len - MAX_REPLAY_NAME_LEN;
    if (overflow > 0 && overflow < time_str.size()) {
        time_str.erase(time_str.size() - overflow);
    }

    std::string ret = std::format("{}{}{}{}.rec", level_name, player, time_str, version);
    if (ret.length() > MAX_REPLAY_EXT_LEN) {
        LOG_ERROR("Unable to auto save replay filename {}", ret);
        return "";
    }
    return ret;
}

std::optional<std::string> auto_save_rec(level& lev, int rank, int internal_index,
                                         const char* external_filename, int time) {
    if (Rec1->is_empty()) {
        return std::nullopt;
    }
    recorder::save_rec_file(LAST_REC_FILENAME, lev.level_id);

    // Check if we should auto save replay
    bool should_save = false;
    bool is_apple_battle_rec = false;
    switch (EolSettings->automatically_save_replay()) {
    case AutoSaveReplay::Never:
        break;
    case AutoSaveReplay::Finished:
        should_save = rank >= 0;
        break;
    case AutoSaveReplay::TopTen:
        should_save = rank >= 0 && rank <= 9;
        break;
    case AutoSaveReplay::BestTime:
        should_save = rank == 0;
        break;
    }

    if (EolSettings->automatically_save_apple_battle_replay() &&
        EolClient->apple_battle_apple_taken()) {
        should_save = true;
        is_apple_battle_rec = true;
    }

    if (!should_save) {
        return std::nullopt;
    }

    // Generate replay name
    std::string level_name;
    if (external_filename) {
        level_name = external_filename;
        level_name.erase(level_name.size() - 4); // crop ".lev"
    } else {
        level_name = std::format("{:02}", internal_index + 1);
    }

    char player = State->player1[0];
    int i = 1;

    // Check for replay name conflicts
    std::string path = format_rec_name(level_name, player, time, i, is_apple_battle_rec);
    if (path.empty()) {
        return std::nullopt;
    }
    while (std::filesystem::exists(std::format("rec/{}", path))) {
        i++;
        path = format_rec_name(level_name, player, time, i, is_apple_battle_rec);
        if (path.empty()) {
            return std::nullopt;
        }
    }

    // Save replay
    LOG_INFO("Auto-saving rec: {}", path);
    recorder::save_rec_file(path.c_str(), lev.level_id);
    return path;
}

static text_line ExtraTimeText[14];

MenuLevel menu_level(int internal_index, bool nav_on_play_next, int time, const char* time_message,
                     int rank, const char* external_filename) {
    bool external_level = external_filename != nullptr;

    std::optional<std::string> auto_name =
        auto_save_rec(*Level, rank, internal_index, external_filename, time);

    player* player1 = State->get_player(State->player1);
    player* player2 = State->get_player(State->player2);

    // Determine whether to show Play Next, Skip Level, or neither
    int show_play_next = 0;
    int show_skip_level = 0;
    int default_choice = 0;
    if (Single && !external_level) {
        if ((EolSettings->all_internals_accessible() ||
             player1->levels_completed > internal_index) &&
            internal_index < INTERNAL_LEVEL_COUNT - 1) {
            show_play_next = 1;
        }
        if (!show_play_next && internal_index < INTERNAL_LEVEL_COUNT - 1) {
            show_skip_level = 1;
        }
        if (nav_on_play_next) {
            default_choice = 1;
        }
        if (nav_on_play_next && !show_play_next) {
            internal_error("nav_on_play_next && !show_play_next!");
        }
        if (show_skip_level && show_play_next) {
            internal_error("show_skip_level && show_play_next!");
        }
    }

    while (true) {
        // Title: Level 1: Warm Up or External: Unnamed
        std::string title;
        if (external_level) {
            if (strlen(Level->level_name) > LEVEL_NAME_LENGTH) {
                internal_error("menu_level level_name too long!");
            }
            title = std::format("External: {}", Level->level_name);
            if (MenuFont->len(title.c_str()) > 630) {
                title = std::format("Ext: {}", Level->level_name);
            }
        } else {
            title = std::format("Level {}: {}", internal_index + 1,
                                get_internal_level_name(internal_index));
        }

        menu_nav nav(title);

        // Show either the time_message from update_top_ten or FlagTag info
        std::string overlay_text;
        if (!Single && FlagTag && !OutOfBounds) {
            std::string letter = FlagTagAStarts ? "A" : "B";
            overlay_text = letter + " start with the flag next.";
        } else {
            overlay_text = std::string(time_message);
        }
        nav.add_overlay(overlay_text, 320, Single ? 454 : 398, OverlayAlignment::Centered);

        if (!Single) {
            // Show extra multiplayer information
            bool is_flagtag = FlagTag;

            int dx = 0;
            if (!is_flagtag) {
                dx = 100;
            }

            int y1 = 464;
            int y2 = 499;

            // Adjust horizontal spacing if player names are too long
            bool long_name =
                MenuFont->len(player1->name) > 160 || MenuFont->len(player2->name) > 160;
            std::string padding = long_name ? "" : "    ";

            // Name
            nav.add_overlay(std::format("Player A: {}{}", padding, player1->name), 10 + dx, y1);
            nav.add_overlay(std::format("Player B: {}{}", padding, player2->name), 10 + dx, y2);

            // Adjust horizontal spacing if player names are too long
            if (long_name) {
                dx += 40;
            }

            // Apple count
            nav.add_overlay(std::to_string(Motor1->apple_count), 380 + dx, y1);
            nav.add_overlay(std::to_string(Motor2->apple_count), 380 + dx, y2);

            // Flag time
            if (is_flagtag) {
                int time1 = (int)(FlagTimeA * TIME_TO_CENTISECONDS);
                char time_text1[20];
                util::text::centiseconds_to_string(time1, time_text1);
                nav.add_overlay(std::string(time_text1), 440 + dx, y1);
                int time2 = (int)(FlagTimeB * TIME_TO_CENTISECONDS);
                char time_text2[20];
                util::text::centiseconds_to_string(time2, time_text2);
                nav.add_overlay(std::string(time_text2), 440 + dx, y2);
            }
        }

        if (auto_name) {
            nav.add_overlay(std::format("Saved {}", *auto_name), 320, 539,
                            OverlayAlignment::Centered);
        }

        nav.x_left = 230;
        nav.y_entries = 110;
        nav.dy = 42;

        std::optional<MenuLevel> ret;

        nav.add_row("Play again", NAV_FUNC(&ret) { ret = MenuLevel::PlayAgain; });

        if (show_play_next) {
            nav.add_row("Play next", NAV_FUNC(&ret) { ret = MenuLevel::PlayNext; });
        }

        if (show_skip_level) {
            nav.add_row(
                "Skip level", NAV_FUNC(&ret, &internal_index) {
                    if (is_skippable(internal_index)) {
                        ret = MenuLevel::Skip;
                    }
                });
        }

        nav.add_row(
            "Replay", NAV_FUNC() {
                replay_previous_run();
                MenuPalette->set();
            });

        nav.add_row(
            "Save play", NAV_FUNC(&internal_index, &external_filename, &time) {
                menu_save_play(internal_index, external_filename, Level->level_id, time);
            });

        nav.add_row(
            "Level replays", NAV_FUNC() {
                recorder saved_rec1 = *Rec1;
                recorder saved_rec2 = *Rec2;
                int saved_multi = MultiplayerRec;
                menu_replay_level(Level->level_id);
                *Rec1 = saved_rec1;
                *Rec2 = saved_rec2;
                MultiplayerRec = saved_multi;
                MenuPalette->set();
            });

        nav.add_row(
            "Merge with", NAV_FUNC() {
                recorder saved_rec1 = *Rec1;
                recorder saved_rec2 = *Rec2;
                int saved_multi = MultiplayerRec;
                menu_merge_level(Level->level_id, LAST_REC_FILENAME);
                *Rec1 = saved_rec1;
                *Rec2 = saved_rec2;
                MultiplayerRec = saved_multi;
                MenuPalette->set();
            });

        nav.add_row(
            "Best times", NAV_FUNC(&external_level, &internal_index) {
                if (external_level) {
                    menu_external_topten(Level, Single);
                } else {
                    menu_internal_topten(internal_index, Single);
                }
            });

        nav.select_row(default_choice);

        while (true) {
            int choice = nav.navigate();

            if (choice < 0) {
                return MenuLevel::Esc;
            }
            if (ret) {
                return *ret;
            }
        }
    }
}

void loading_screen() {
    menu_pic menu;
    menu.clear();
    menu.add_line_centered("Loading", 320, 230);
    menu.render(true);
}

static void play_internal(int internal_index) {
    player* cur_player = State->get_player(State->player1);
    while (true) {
        finame filename;
        sprintf(filename, "QWQUU%03d.LEV", internal_index + 1);

        bool map_viewer = configure_game();
        loading_screen();

        load_level_play(filename);
        Rec1->erase(filename);
        Rec2->erase(filename);

        int time = game_loop(filename, map_viewer ? CameraMode::MapViewer : CameraMode::Normal);

        MenuPalette->set();
        if (Level->objects_flipped) {
            internal_error("play_internal objects_flipped!");
        }

        char time_message[100] = "";
        int rank = update_top_ten(time, time_message, internal_index, nullptr);

        // Check to see if we unlock a new internal level (only available in singleplayer)
        int unlocked_new_level = 0;
        if (time > 0) {
            cur_player->skipped[internal_index] = 0;
            if (cur_player->levels_completed == internal_index && Single) {
                cur_player->levels_completed++;
                if (cur_player->levels_completed < INTERNAL_LEVEL_COUNT) {
                    unlocked_new_level = 1;
                }
            }
            // Update state.dat after every finish
            State->save();
        }

        MenuLevel choice =
            menu_level(internal_index, unlocked_new_level, time, time_message, rank, nullptr);
        Rec1->erase(filename);
        Rec2->erase(filename);

        if (choice == MenuLevel::Esc) {
            cur_player->selected_level = internal_index + unlocked_new_level;
            return;
        }
        if (choice == MenuLevel::PlayAgain) {
            continue;
        }
        if (choice == MenuLevel::PlayNext) {
            internal_index++;
            cur_player->selected_level = internal_index;
        }
        if (choice == MenuLevel::Skip) {
            if (internal_index != cur_player->levels_completed) {
                internal_error("internal_index != cur_player->levels_completed!");
            }
            cur_player->skipped[internal_index] = 1;
            internal_index++;
            cur_player->selected_level = internal_index;
            cur_player->levels_completed++;
            State->reload_toptens();
            State->save();
        }
    }
}

void menu_play() {
    while (true) {
        // Get the total number of levels completed
        player* player1 = State->get_player(State->player1);
        int levels_completed = player1->levels_completed + 1;
        if (!State->single) {
            player* player2 = State->get_player(State->player2);
            levels_completed = std::max(levels_completed, player2->levels_completed + 1);
        }
        if (EolSettings->all_internals_accessible()) {
            levels_completed = INTERNAL_LEVEL_COUNT;
        }
        levels_completed = std::min(levels_completed, INTERNAL_LEVEL_COUNT);

        menu_nav nav("Select Level!");
        nav.search_pattern = SearchPattern::Internals;
        nav.max_search_len = 20;
        nav.select_row(player1->selected_level + 1);

        if (EolSettings->show_total_time()) {
            int finished = State->player_finished_level_count(player1->name, State->single);
            int level_count = INTERNAL_LEVEL_COUNT - 1;
            std::string total_text;
            if (finished == level_count) {
                char total_time_text[40];
                util::text::centiseconds_to_string(
                    State->player_total_time(player1->name, State->single), total_time_text, true);
                total_text = std::format("Total: {}", total_time_text);
            } else {
                total_text = std::format("Finished: {}/{}", finished, level_count);
            }
            nav.add_overlay(total_text, 630, 30, OverlayAlignment::Right, ScreenAnchor::RightEdge);
        }

        nav.add_row(
            "External File", NAV_FUNC(&player1) {
                player1->selected_level = -1;
                menu_external_levels();
            });

        for (int i = 0; i < levels_completed; i++) {
            std::string level_name =
                std::format("{} {}", i + 1,
                            player1->skipped[i] && !EolSettings->all_internals_accessible()
                                ? "SKIPPED!"
                                : get_internal_level_name(i));
            nav.add_row(level_name, NAV_FUNC() { play_internal(choice - 1); });
        }

        int choice = nav.navigate();
        if (choice < 0) {
            return;
        }
    }
}
