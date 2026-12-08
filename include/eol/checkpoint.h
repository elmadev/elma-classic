#ifndef EOL_CHECKPOINT_H
#define EOL_CHECKPOINT_H

#include "eol/clickable.h"
#include "vect2.h"
#include <list>
#include <memory>
#include <optional>
#include <string>
#include <vector>

struct checkpoint;
class level;
struct motorst;
class pic8;

struct checkpoint_state : clickable {
    std::string label;
    bool active;
    std::optional<int> latest_centiseconds;
    std::optional<int> diff_centiseconds;
    std::optional<int> best_centiseconds;
    std::optional<double> latest_speed;
    std::optional<double> best_speed;

    std::string format_latest_centiseconds() const;
    std::string format_diff_centiseconds() const;
    std::string format_best_time() const;
    std::string format_latest_speed() const;
    std::string format_best_speed() const;

    vect2 click_anchor;
    std::string overlay_text;
    int overlay_text_width;

    // Trigger this checkpoint and update time/speed
    void trigger(const motorst& mot, double time, bool is_game);

    // Reset latest time and speed for the next run
    void reset();

    // Erase best time and speed
    void reset_best();

    void left_clicked(const game_mouse& pos) override;
    void middle_clicked(const game_mouse& pos) override;
    void right_clicked(const game_mouse& pos) override;
    int distance(const game_mouse& pos) const override;

    // Set position of text overlay
    void update_position(vect2 anchor);
    void update_position(vect2 start, vect2 end);

    // Update title of this checkpoint
    void set_label(std::string new_label);

    // Update text overlay contents
    void update_overlay_text();

    // Render text overlay
    void render(pic8& screen, vect2 corner) const;

    checkpoint_state();
};

struct endpoint : game_clickable {
  private:
    static constexpr double MINIMUM_LENGTH = 0.2;

    checkpoint* parent;
    endpoint* other;

    vect2 constrain_anchor_pos(vect2 coord);

  public:
    void left_clicked(const game_mouse& pos) override;
    void middle_clicked(const game_mouse& pos) override;
    void right_clicked(const game_mouse& pos) override;

    // Set position while also enforcing the minimum line length
    void set_anchor(vect2 coord, bool constrain);

    static void held_callback(const game_mouse& pos, const mouse_input& input);

    endpoint(checkpoint* parent, endpoint* other, vect2 coord)
        : game_clickable(coord),
          parent(parent),
          other(other) {}

    // Disable copy/move
    endpoint(const endpoint&) = delete;
    endpoint& operator=(const endpoint&) = delete;
    endpoint(endpoint&&) = delete;
    endpoint& operator=(endpoint&&) = delete;
};

struct checkpoint : clickable {
    endpoint start;
    endpoint end;

    enum class Polarity { Both, Positive, Negative };
    Polarity polarity;

    checkpoint_state state;

    void left_clicked(const game_mouse& pos) override;
    void middle_clicked(const game_mouse& pos) override;
    void right_clicked(const game_mouse& pos) override;
    int distance(const game_mouse& pos) const override;
    void render(pic8& screen, vect2 corner) const;
    bool is_touching(const motorst& mot) const;

    static void held_callback(const game_mouse& pos, const mouse_input& input);

    checkpoint(vect2 coord)
        : start(this, &end, coord),
          end(this, &start, coord),
          polarity(Polarity::Both) {}
    checkpoint()
        : start(this, &end, {0.0, 0.0}),
          end(this, &start, {0.0, 0.0}),
          polarity(Polarity::Both) {}

    // Disable copy/move
    checkpoint(const checkpoint&) = delete;
    checkpoint& operator=(const checkpoint&) = delete;
    checkpoint(checkpoint&&) = delete;
    checkpoint& operator=(checkpoint&&) = delete;
};

struct checkpoints {
    std::list<checkpoint> linear;
    std::vector<checkpoint_state> objects;

    std::string level_filename;
    int food_index_offset = 0;
    int crc = 0;

    static inline bool Editor = false;
    static inline bool Render = false;

    // Remove a checkpoint from the checkpoint list
    void remove(checkpoint* target);

    // Handle click with checkpoint editor open
    void editor_click(const game_mouse& pos, const mouse_input& input);

    // Render checkpoints
    void render_all(pic8& screen, vect2 corner);

    // Return checkpoint closest to pos within grabbing distance
    void get_closest(const game_mouse& pos, int& dist, clickable*& closest);

    // Trigger linear checkpoints touched by the bike
    void update_touching(const motorst& mot, double time, bool is_game);

    // Trigger one object collected by the bike
    void update_object(int object_id, const motorst& mot, double time, bool is_game);

    // Label checkpoints from 1 to N
    void enumerate();

    // Prepare checkpoints for a new game loop
    void setup(bool is_replay);

    // Load checkpoint data for a specific level
    static void load_level(const std::string& filename, const level& lev);

    void save_json();
    std::unique_ptr<checkpoints> static load_json(const std::string& level_filename);
};

extern std::unique_ptr<checkpoints> Checkpoints;

#endif
