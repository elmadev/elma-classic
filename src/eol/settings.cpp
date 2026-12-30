#include "eol/settings.h"
#include "editor/editor.h"
#include "eol/checkpoint.h"
#include "eol/eol.h"
#include "game/state.h"
#include "level/level.h"
#include "main.h"
#include "physics/init.h"
#include "pic/lgr.h"
#include "pic/surface.h"
#include "platform/implementation.h"
#include "platform/utils.h"
#include "renderer/canvas.h"
#include "renderer/object_overlay.h"
#include <filesystem>
#include <fstream>
#define JSON_DIAGNOSTICS 1
#include <nlohmann/json.hpp>
#include <utility>

using json = nlohmann::ordered_json;

#define SETTINGS_JSON "settings.json"

eol_settings* EolSettings = nullptr;

template <typename T> Default<T>::operator T() const { return value; }

template <typename T> Default<T>& Default<T>::operator=(T v) {
    value = std::move(v);
    return *this;
}

template <typename T> void Default<T>::mark_persisted() { persisted = value; }

template <typename T> void Default<T>::reset_to_persisted() { value = persisted; }

template <typename T> void Default<T>::reset_to_default() {
    value = def;
    persisted = def;
}

template <typename T> Clamp<T>::operator T() const { return value; }

template <typename T> Clamp<T>& Clamp<T>::operator=(T v) {
    value = (v < min) ? min : (v > max ? max : v);
    return *this;
}

template <typename T> void Clamp<T>::mark_persisted() { persisted = value; }

template <typename T> void Clamp<T>::reset_to_persisted() { value = persisted; }

template <typename T> void Clamp<T>::reset_to_default() {
    value = def;
    persisted = def;
}

template struct Default<bool>;
template struct Default<MapAlignment>;
template struct Default<HorizontalAlign>;
template struct Default<VerticalAlign>;
template struct Default<RendererType>;
template struct Default<FullscreenMode>;
template struct Default<ChatVisibility>;
template struct Default<CheckpointsEnabled>;
template struct Default<CheckpointSpeed>;
template struct Default<ShownTo>;
template struct Default<AutoSaveReplay>;
template struct Default<DikScancode>;
template struct Default<combo_scancode>;
template struct Default<std::string>;
template struct Default<eol_table::Align>;
template struct Clamp<int>;
template struct Clamp<double>;

void eol_settings::set_pictures_in_background(bool b) {
    if (pictures_in_background_ == b) {
        return;
    }
    pictures_in_background_ = b;
    canvas::invalidate_canvases();
}

void eol_settings::set_default_ground(bool b) {
    default_ground_ = b;
    if (Level && Lgr) {
        Lgr->reload_default_textures(*Level, SCREEN_WIDTH);
    }
}
void eol_settings::set_default_sky(bool b) {
    default_sky_ = b;
    if (Level && Lgr) {
        Lgr->reload_default_textures(*Level, SCREEN_WIDTH);
    }
}

void eol_settings::set_renderer(RendererType r) {
    if (renderer_ == r) {
        return;
    }

    renderer_ = r;
    if (has_window()) {
        platform_recreate_window();
    }
}

void eol_settings::set_fullscreen(FullscreenMode f) {
    if (fullscreen_ == f) {
        return;
    }

    fullscreen_ = f;
    if (has_window() && platform_apply_fullscreen_mode()) {
        on_resolution_change();
    }
}

void eol_settings::set_zoom(double z) {
    if (z != zoom_) {
        zoom_ = z;
        set_zoom_factor();
        lgrfile::invalidate_lgr_cache();
        init_gravity_arrows();
    }
}

void eol_settings::set_minimap_zoom(double z) {
    if (z != minimap_zoom_) {
        minimap_zoom_ = z;
        set_minimap_zoom_factor();
        canvas::invalidate_canvases();
    }
}

void eol_settings::set_zoom_textures(bool zoom_textures) {
    zoom_textures_ = zoom_textures;

    lgrfile::invalidate_lgr_cache();
}

void eol_settings::set_zoom_grass(bool zoom_grass) {
    zoom_grass_ = zoom_grass;

    lgrfile::invalidate_lgr_cache();
}

void eol_settings::set_default_lgr_name(std::string name) {
    if (default_lgr_name_.value == name) {
        return;
    }

    if (!Level || !Lgr) {
        default_lgr_name_ = std::move(name);
        return;
    }

    if (strcmpi(Level->lgr_name, "default") == 0) {
        // Level uses default.lgr
        lgrfile::invalidate_lgr_cache();
    } else if (strcmpi(lgrfile::current_lgr_name(), "default") == 0) {
        // Level does not use default.lgr, but we are using default.lgr as a fallback
        lgrfile::invalidate_lgr_cache();
    } else if (strcmpi(Level->lgr_name, default_lgr_name_.value.c_str()) != 0 &&
               strcmpi(lgrfile::current_lgr_name(), default_lgr_name_.value.c_str()) == 0) {
        // Level does not use the previous default_lgr_name,
        // but we are using the previous default_lgr_name as an override
        lgrfile::invalidate_lgr_cache();
    } else {
        // The level was using a non-default LGR, don't invalidate the cache since the
        // default is not currently loaded.
    }

    default_lgr_name_ = std::move(name);
}

void eol_settings::set_fancyboost(bool b) {
    fancyboost_ = b;
    lgrfile::invalidate_lgr_cache();
}

void eol_settings::set_cripple_no_throttle(bool b) {
    cripple_no_throttle_ = b;
    if (b) {
        cripple_always_throttle_ = false;
    }
}

void eol_settings::set_cripple_always_throttle(bool b) {
    cripple_always_throttle_ = b;
    if (b) {
        cripple_no_throttle_ = false;
    }
}

void eol_settings::set_cripple_no_turn(bool b) {
    cripple_no_turn_ = b;
    if (b) {
        cripple_one_turn_ = false;
    }
}

void eol_settings::set_cripple_one_turn(bool b) {
    cripple_one_turn_ = b;
    if (b) {
        cripple_no_turn_ = false;
    }
}

void eol_settings::set_shown_to(ShownTo s) {
    shown_to_ = s;
    if (EolClient) {
        EolClient->announce_shown_to();
    }
}

void eol_settings::set_checkpoint_table_speed(CheckpointSpeed s) {
    checkpoint_table_speed_ = s;
    if (Checkpoints) {
        Checkpoints->enumerate();
    }
}

/*
 * This uses the nlohmann json library to (de)serialise `eol_settings` to json.
 *
 * from_json() / to_json() can be overloaded to provide custom (de)serialisation for types.
 *
 * `FIELD_LIST` is a list of all the fields from `eol_settings` to be put into the json.
 * `JSON_FIELD` handles serialization through getter/setter methods, allowing validation
 * and constraints to be applied. These macros are used to avoid repeating code.
 *
 * The value for a missing field when reading the json is the default value set by the
 * `eol_settings` constructor.
 */

void to_json(json& j, const MapAlignment& m) {
    switch (m) {
    case MapAlignment::None:
        j = "none";
        break;
    case MapAlignment::Left:
        j = "left";
        break;
    case MapAlignment::Middle:
        j = "middle";
        break;
    case MapAlignment::Right:
        j = "right";
        break;
    }
}

void from_json(const json& j, MapAlignment& m) {
    if (j == "none") {
        m = MapAlignment::None;
    } else if (j == "left") {
        m = MapAlignment::Left;
    } else if (j == "middle") {
        m = MapAlignment::Middle;
    } else if (j == "right") {
        m = MapAlignment::Right;
    } else {
        throw("[json.exception.type_error.302] (/map_alignment) invalid value");
    }
}

void to_json(json& j, const eol_table::Align& a) {
    switch (a) {
    case eol_table::Align::Left:
        j = "left";
        break;
    case eol_table::Align::Center:
        j = "center";
        break;
    case eol_table::Align::Right:
        j = "right";
        break;
    }
}

void from_json(const json& j, eol_table::Align& a) {
    if (j == "left") {
        a = eol_table::Align::Left;
    } else if (j == "center") {
        a = eol_table::Align::Center;
    } else if (j == "right") {
        a = eol_table::Align::Right;
    }
}

void to_json(json& j, const HorizontalAlign& a) {
    switch (a) {
    case HorizontalAlign::Left:
        j = "left";
        break;
    case HorizontalAlign::Center:
        j = "center";
        break;
    case HorizontalAlign::Right:
        j = "right";
        break;
    }
}

void from_json(const json& j, HorizontalAlign& a) {
    if (j == "left") {
        a = HorizontalAlign::Left;
    } else if (j == "center") {
        a = HorizontalAlign::Center;
    } else if (j == "right") {
        a = HorizontalAlign::Right;
    }
}

void to_json(json& j, const VerticalAlign& a) {
    switch (a) {
    case VerticalAlign::Top:
        j = "top";
        break;
    case VerticalAlign::Center:
        j = "center";
        break;
    case VerticalAlign::Bottom:
        j = "bottom";
        break;
    }
}

void from_json(const json& j, VerticalAlign& a) {
    if (j == "top") {
        a = VerticalAlign::Top;
    } else if (j == "center") {
        a = VerticalAlign::Center;
    } else if (j == "bottom") {
        a = VerticalAlign::Bottom;
    }
}

void to_json(json& j, const RendererType& r) {
    switch (r) {
    case RendererType::Software:
        j = "software";
        break;
    case RendererType::OpenGL:
        j = "opengl";
        break;
    }
}

void from_json(const json& j, RendererType& r) {
    if (j == "software") {
        r = RendererType::Software;
    } else if (j == "opengl") {
        r = RendererType::OpenGL;
    } else {
        throw("[json.exception.type_error.302] (/renderer) invalid value");
    }
}

void to_json(json& j, const FullscreenMode& f) {
    switch (f) {
    case FullscreenMode::Windowed:
        j = "windowed";
        break;
    case FullscreenMode::Fullscreen:
        j = "fullscreen";
        break;
    case FullscreenMode::FullscreenDesktop:
        j = "fullscreen_desktop";
        break;
    }
}

void from_json(const json& j, FullscreenMode& f) {
    if (j == "windowed") {
        f = FullscreenMode::Windowed;
    } else if (j == "fullscreen") {
        f = FullscreenMode::Fullscreen;
    } else if (j == "fullscreen_desktop") {
        f = FullscreenMode::FullscreenDesktop;
    } else {
        throw("[json.exception.type_error.302] (/fullscreen) invalid value");
    }
}

void to_json(json& j, const ChatVisibility& c) {
    switch (c) {
    case ChatVisibility::Shown:
        j = "shown";
        break;
    case ChatVisibility::PublicHidden:
        j = "public_hidden";
        break;
    case ChatVisibility::Hidden:
        j = "hidden";
        break;
    }
}

void from_json(const json& j, ChatVisibility& c) {
    if (j == "shown") {
        c = ChatVisibility::Shown;
    } else if (j == "public_hidden") {
        c = ChatVisibility::PublicHidden;
    } else if (j == "hidden") {
        c = ChatVisibility::Hidden;
    } else {
        throw("[json.exception.type_error.302] (/chat_visibility) invalid value");
    }
}

void to_json(json& j, const CheckpointsEnabled& a) {
    switch (a) {
    case CheckpointsEnabled::Never:
        j = "never";
        break;
    case CheckpointsEnabled::OnlyLinear:
        j = "no apples";
        break;
    case CheckpointsEnabled::BothIfLinear:
        j = "if lines exist";
        break;
    case CheckpointsEnabled::Both:
        j = "both";
        break;
    }
}

void from_json(const json& j, CheckpointsEnabled& a) {
    if (j == "never") {
        a = CheckpointsEnabled::Never;
    } else if (j == "no apples") {
        a = CheckpointsEnabled::OnlyLinear;
    } else if (j == "if lines exist") {
        a = CheckpointsEnabled::BothIfLinear;
    } else if (j == "both") {
        a = CheckpointsEnabled::Both;
    }
}

void to_json(json& j, const CheckpointSpeed& a) {
    switch (a) {
    case CheckpointSpeed::Off:
        j = "off";
        break;
    case CheckpointSpeed::IfSpeedometer:
        j = "if speedometer";
        break;
    case CheckpointSpeed::On:
        j = "on";
        break;
    }
}

void from_json(const json& j, CheckpointSpeed& a) {
    if (j == "off") {
        a = CheckpointSpeed::Off;
    } else if (j == "if speedometer") {
        a = CheckpointSpeed::IfSpeedometer;
    } else if (j == "on") {
        a = CheckpointSpeed::On;
    }
}

void to_json(json& j, const ShownTo& h) {
    switch (h) {
    case ShownTo::Everyone:
        j = "everyone";
        break;
    case ShownTo::Team:
        j = "team";
        break;
    case ShownTo::Nobody:
        j = "nobody";
        break;
    }
}

void from_json(const json& j, ShownTo& h) {
    if (j == "everyone") {
        h = ShownTo::Everyone;
    } else if (j == "team") {
        h = ShownTo::Team;
    } else if (j == "nobody") {
        h = ShownTo::Nobody;
    } else {
        throw("[json.exception.type_error.302] (/shown_to) invalid value");
    }
}

void to_json(json& j, const AutoSaveReplay& s) {
    switch (s) {
    case AutoSaveReplay::Never:
        j = "never";
        break;
    case AutoSaveReplay::BestTime:
        j = "best time";
        break;
    case AutoSaveReplay::TopTen:
        j = "top ten";
        break;
    case AutoSaveReplay::Finished:
        j = "finished";
        break;
    }
}

void from_json(const json& j, AutoSaveReplay& s) {
    if (j == "never") {
        s = AutoSaveReplay::Never;
    } else if (j == "best time") {
        s = AutoSaveReplay::BestTime;
    } else if (j == "top ten") {
        s = AutoSaveReplay::TopTen;
    } else if (j == "finished") {
        s = AutoSaveReplay::Finished;
    } else {
        throw("[json.exception.type_error.302] (/auto_save_replay) invalid value");
    }
}

void to_json(json& j, const combo_scancode& r) { j = (unsigned long long)(r); }

void from_json(const json& j, combo_scancode& r) { r = combo_scancode((unsigned long long)(j)); }

#define FIELD_LIST                                                                                 \
    JSON_FIELD(screen_width)                                                                       \
    JSON_FIELD(screen_height)                                                                      \
                                                                                                   \
    JSON_FIELD(high_quality_key)                                                                   \
    JSON_FIELD(pictures_in_background)                                                             \
    JSON_FIELD(default_ground)                                                                     \
    JSON_FIELD(default_sky)                                                                        \
    JSON_FIELD(default_ground_sky_key)                                                             \
    JSON_FIELD(zoom_out_key)                                                                       \
    JSON_FIELD(zoom_in_key)                                                                        \
                                                                                                   \
    JSON_FIELD(center_camera)                                                                      \
    JSON_FIELD(center_map)                                                                         \
    JSON_FIELD(map_alignment)                                                                      \
    JSON_FIELD(zoom)                                                                               \
    JSON_FIELD(minimap_zoom)                                                                       \
    JSON_FIELD(zoom_textures)                                                                      \
    JSON_FIELD(zoom_grass)                                                                         \
    JSON_FIELD(renderer)                                                                           \
    JSON_FIELD(fullscreen)                                                                         \
    JSON_FIELD(turn_time)                                                                          \
    JSON_FIELD(lctrl_search)                                                                       \
                                                                                                   \
    JSON_FIELD(alovolt_key_player_a)                                                               \
    JSON_FIELD(alovolt_key_player_b)                                                               \
    JSON_FIELD(brake_alias_key_player_a)                                                           \
    JSON_FIELD(brake_alias_key_player_b)                                                           \
    JSON_FIELD(one_frame_brake_key_player_a)                                                       \
    JSON_FIELD(one_frame_brake_key_player_b)                                                       \
    JSON_FIELD(escape_alias_key)                                                                   \
                                                                                                   \
    JSON_FIELD(replay_fast_2x_key)                                                                 \
    JSON_FIELD(replay_fast_4x_key)                                                                 \
    JSON_FIELD(replay_fast_8x_key)                                                                 \
    JSON_FIELD(replay_slow_2x_key)                                                                 \
    JSON_FIELD(replay_slow_4x_key)                                                                 \
    JSON_FIELD(replay_pause_key)                                                                   \
    JSON_FIELD(replay_rewind_key)                                                                  \
                                                                                                   \
    JSON_FIELD(show_others_key)                                                                    \
    JSON_FIELD(shown_to_key)                                                                       \
    JSON_FIELD(help_key)                                                                           \
    JSON_FIELD(spy_next_kuski_key)                                                                 \
    JSON_FIELD(spy_prev_kuski_key)                                                                 \
    JSON_FIELD(battle_queue_key)                                                                   \
    JSON_FIELD(toggle_locked_levels_key)                                                           \
    JSON_FIELD(download_battle_level_key)                                                          \
    JSON_FIELD(download_level_key)                                                                 \
    JSON_FIELD(players_online_key)                                                                 \
    JSON_FIELD(best_times_key)                                                                     \
    JSON_FIELD(battle_results_key)                                                                 \
    JSON_FIELD(finished_times_key)                                                                 \
    JSON_FIELD(cycle_finished_times_filter_key)                                                    \
    JSON_FIELD(clear_finished_times_key)                                                           \
    JSON_FIELD(chat_key)                                                                           \
    JSON_FIELD(show_chat_key)                                                                      \
    JSON_FIELD(team_chat_key)                                                                      \
    JSON_FIELD(pm_next_kuski_key)                                                                  \
    JSON_FIELD(pm_prev_kuski_key)                                                                  \
    JSON_FIELD(pm_clear_kuski_key)                                                                 \
    JSON_FIELD(battle_status_key)                                                                  \
    JSON_FIELD(battle_leader_key)                                                                  \
    JSON_FIELD(speedometer_key)                                                                    \
    JSON_FIELD(download_battle_rec_key)                                                            \
    JSON_FIELD(reconnect_key)                                                                      \
    JSON_FIELD(disconnect_key)                                                                     \
    JSON_FIELD(toggle_one_wheel_status_key)                                                        \
    JSON_FIELD(toggle_last_apple_time_key)                                                         \
                                                                                                   \
    JSON_FIELD(default_lgr_name)                                                                   \
    JSON_FIELD(fancyboost)                                                                         \
                                                                                                   \
    JSON_FIELD(show_last_apple_time)                                                               \
    JSON_FIELD(show_wheel_distance)                                                                \
    JSON_FIELD(show_lev_name_in_rec)                                                               \
    JSON_FIELD(show_gravity_arrows)                                                                \
                                                                                                   \
    JSON_FIELD(show_fps)                                                                           \
    JSON_FIELD(show_ups)                                                                           \
    JSON_FIELD(fps_limit_enabled)                                                                  \
    JSON_FIELD(fps_limit)                                                                          \
    JSON_FIELD(fps_limit_step)                                                                     \
    JSON_FIELD(decrement_fps_limit_key)                                                            \
    JSON_FIELD(increment_fps_limit_key)                                                            \
    JSON_FIELD(recording_fps)                                                                      \
                                                                                                   \
    JSON_FIELD(show_demo_menu)                                                                     \
    JSON_FIELD(show_help_menu)                                                                     \
    JSON_FIELD(show_about_menu)                                                                    \
    JSON_FIELD(show_best_times_menu)                                                               \
    JSON_FIELD(skip_intro)                                                                         \
    JSON_FIELD(still_objects)                                                                      \
    JSON_FIELD(all_internals_accessible)                                                           \
    JSON_FIELD(show_total_time)                                                                    \
    JSON_FIELD(show_timer_player_a)                                                                \
    JSON_FIELD(show_timer_player_b)                                                                \
    JSON_FIELD(show_minimap_player_a)                                                              \
    JSON_FIELD(show_minimap_player_b)                                                              \
    JSON_FIELD(show_replay_timer_player_a)                                                         \
    JSON_FIELD(show_replay_timer_player_b)                                                         \
    JSON_FIELD(show_replay_minimap_player_a)                                                       \
    JSON_FIELD(show_replay_minimap_player_b)                                                       \
    JSON_FIELD(minimap_width)                                                                      \
    JSON_FIELD(minimap_height)                                                                     \
    JSON_FIELD(minimap_opacity)                                                                    \
    JSON_FIELD(chat_lines)                                                                         \
    JSON_FIELD(large_font)                                                                         \
    JSON_FIELD(cripple_no_brake)                                                                   \
    JSON_FIELD(cripple_no_throttle)                                                                \
    JSON_FIELD(cripple_always_throttle)                                                            \
    JSON_FIELD(cripple_no_turn)                                                                    \
    JSON_FIELD(cripple_no_volt)                                                                    \
    JSON_FIELD(cripple_one_turn)                                                                   \
    JSON_FIELD(cripple_drunk)                                                                      \
    JSON_FIELD(cripple_one_wheel)                                                                  \
    JSON_FIELD(show_one_wheel_status)                                                              \
                                                                                                   \
    JSON_FIELD(hostname)                                                                           \
    JSON_FIELD(api_name)                                                                           \
    JSON_FIELD(tcp_port)                                                                           \
    JSON_FIELD(udp_port)                                                                           \
                                                                                                   \
    JSON_FIELD(nick)                                                                               \
    JSON_FIELD(password)                                                                           \
    JSON_FIELD(play_offline)                                                                       \
    JSON_FIELD(tcp_only)                                                                           \
                                                                                                   \
    JSON_FIELD(show_others)                                                                        \
    JSON_FIELD(show_battle_status)                                                                 \
    JSON_FIELD(show_battle_leader)                                                                 \
    JSON_FIELD(show_speedometer)                                                                   \
                                                                                                   \
    JSON_FIELD(table_alignment)                                                                    \
    JSON_FIELD(chat_visibility)                                                                    \
    JSON_FIELD(shown_to)                                                                           \
    JSON_FIELD(automatically_save_replay)                                                          \
    JSON_FIELD(automatically_save_apple_battle_replay)                                             \
                                                                                                   \
    JSON_FIELD(checkpoints_enabled)                                                                \
    JSON_FIELD(checkpoint_table_vertical_pos)                                                      \
    JSON_FIELD(checkpoint_table_horizontal_pos)                                                    \
    JSON_FIELD(checkpoint_table_dx)                                                                \
    JSON_FIELD(checkpoint_table_dy)                                                                \
    JSON_FIELD(checkpoint_table_height)                                                            \
    JSON_FIELD(checkpoint_table_diff)                                                              \
    JSON_FIELD(checkpoint_table_speed)

#define JSON_FIELD(name)                                                                           \
    void eol_settings::persist_##name(decltype(eol_settings::name##_.value) v) {                   \
        set_##name(std::move(v));                                                                  \
        name##_.mark_persisted();                                                                  \
    }
FIELD_LIST
#undef JSON_FIELD

#define JSON_FIELD(name) {#name, s.name##_persisted()},
void to_json(json& j, const eol_settings& s) { j = json{FIELD_LIST}; }
#undef JSON_FIELD

#define JSON_FIELD(name)                                                                           \
    {                                                                                              \
        try {                                                                                      \
            auto value = j.value(#name, persist ? s.name##_persisted() : s.name());                \
            if (persist) {                                                                         \
                s.persist_##name(std::move(value));                                                \
            } else {                                                                               \
                s.set_##name(std::move(value));                                                    \
            }                                                                                      \
        } catch (json::exception & e) {                                                            \
            internal_error(std::string("Invalid parameter in ") + file + "!\n" + e.what());        \
        } catch (const char* e) {                                                                  \
            internal_error(std::string("Invalid parameter in ") + file + "!\n" + e);               \
        }                                                                                          \
    }
static void apply_json(const json& j, eol_settings& s, bool persist, const std::string& file) {
    FIELD_LIST
}
#undef JSON_FIELD

static void read_json(const std::string& file, bool persist) {
    std::ifstream i(file);
    json j = json::parse(i, nullptr, false);
    if (j.is_discarded() || !j.is_object()) {
        internal_error(file + " is corrupt! Please fix this or delete the file!");
    }
    apply_json(j, *EolSettings, persist, file);
}

void eol_settings::read_settings() {
    if (std::filesystem::exists(SETTINGS_JSON)) {
        read_json(SETTINGS_JSON, true);
    }
}

void eol_settings::read_overrides(const std::string& file) {
    if (!std::filesystem::exists(file)) {
        internal_error(file + " not found!");
    }
    read_json(file, false);
}

void eol_settings::write_settings() {
    std::ofstream o(SETTINGS_JSON);
    json j = *EolSettings;
    o << std::setw(4) << j << std::endl;
}

#define RESET_KEY(name) EolSettings->persist_##name(EolSettings->name##_default());

void eol_settings::reset_keys() {
    RESET_KEY(high_quality_key);

    RESET_KEY(default_ground_sky_key);
    RESET_KEY(zoom_out_key);
    RESET_KEY(zoom_in_key);
    RESET_KEY(decrement_fps_limit_key);
    RESET_KEY(increment_fps_limit_key);

    RESET_KEY(alovolt_key_player_a);
    RESET_KEY(alovolt_key_player_b);
    RESET_KEY(brake_alias_key_player_a);
    RESET_KEY(brake_alias_key_player_b);
    RESET_KEY(one_frame_brake_key_player_a);
    RESET_KEY(one_frame_brake_key_player_b);
    RESET_KEY(escape_alias_key);

    RESET_KEY(replay_fast_2x_key);
    RESET_KEY(replay_fast_4x_key);
    RESET_KEY(replay_fast_8x_key);
    RESET_KEY(replay_slow_2x_key);
    RESET_KEY(replay_slow_4x_key);
    RESET_KEY(replay_pause_key);
    RESET_KEY(replay_rewind_key);

    RESET_KEY(show_others_key);
    RESET_KEY(shown_to_key);
    RESET_KEY(help_key);
    RESET_KEY(spy_next_kuski_key);
    RESET_KEY(spy_prev_kuski_key);
    RESET_KEY(battle_queue_key);
    RESET_KEY(toggle_locked_levels_key);
    RESET_KEY(download_battle_level_key);
    RESET_KEY(download_level_key);
    RESET_KEY(players_online_key);
    RESET_KEY(best_times_key);
    RESET_KEY(battle_results_key);
    RESET_KEY(finished_times_key);
    RESET_KEY(cycle_finished_times_filter_key);
    RESET_KEY(clear_finished_times_key);
    RESET_KEY(chat_key);
    RESET_KEY(show_chat_key);
    RESET_KEY(team_chat_key);
    RESET_KEY(pm_next_kuski_key);
    RESET_KEY(pm_prev_kuski_key);
    RESET_KEY(pm_clear_kuski_key);
    RESET_KEY(battle_status_key);
    RESET_KEY(battle_leader_key);
    RESET_KEY(speedometer_key);
    RESET_KEY(download_battle_rec_key);
    RESET_KEY(reconnect_key);
    RESET_KEY(disconnect_key);
    RESET_KEY(toggle_one_wheel_status_key);
    RESET_KEY(toggle_last_apple_time_key);

    State->reset_keys();
}

void eol_settings::sync_controls_to_state(state* s) {
    if (!s) {
        return;
    }

    s->keys1.alovolt = EolSettings->alovolt_key_player_a();
    s->keys2.alovolt = EolSettings->alovolt_key_player_b();
    s->keys1.brake_alias = EolSettings->brake_alias_key_player_a();
    s->keys2.brake_alias = EolSettings->brake_alias_key_player_b();
    s->keys1.one_frame_brake = EolSettings->one_frame_brake_key_player_a();
    s->keys2.one_frame_brake = EolSettings->one_frame_brake_key_player_b();
}

void eol_settings::sync_controls_from_state(state* s) {
    if (!s) {
        return;
    }

    EolSettings->persist_alovolt_key_player_a(s->keys1.alovolt);
    EolSettings->persist_alovolt_key_player_b(s->keys2.alovolt);
    EolSettings->persist_brake_alias_key_player_a(s->keys1.brake_alias);
    EolSettings->persist_brake_alias_key_player_b(s->keys2.brake_alias);
    EolSettings->persist_one_frame_brake_key_player_a(s->keys1.one_frame_brake);
    EolSettings->persist_one_frame_brake_key_player_b(s->keys2.one_frame_brake);
}
