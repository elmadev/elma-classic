#ifndef EOL_HELP_TABLE_H
#define EOL_HELP_TABLE_H

class eol_table;

namespace help_table_text {

// Update help text
void sync_table(eol_table& table);

// Reset back to initial page
void reset(eol_table& table);

// Cycle to next page. Returns true if help table should be displayed
bool cycle(eol_table& table);

} // namespace help_table_text

#endif
