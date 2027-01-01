#ifndef MENU_PLAY_H
#define MENU_PLAY_H

#include <string>

void menu_play();

void replay_from_file(const char* filename);

// Pass either the internal_index or the external_filename
// Update top ten and show finish message
// time_message examples:
//      "You Failed to Finish! (A/B died first)"
//       "(A:/B:/null) 00:14:00 Best Time!/You Made the Top Ten!"
// Update top ten and save external level file but don't save state.dat file
// Returns rank: - 0-9 for top ten, -1 for unfinished and 10 for outside of topten
int update_top_ten(int time, char* time_message, int internal_index, const char* external_filename);

enum class MenuLevel { Esc, PlayAgain, PlayNext, Skip };
// Pass either the internal_index or the external_filename
MenuLevel menu_level(int internal_index, bool nav_on_play_next, int time, const char* time_message,
                     int rank, const char* external_filename);

void loading_screen();

std::string format_rec_name(const std::string& level_name, char player, int time, int i,
                            bool apple_battle_rec);

#endif
