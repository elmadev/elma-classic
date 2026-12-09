#include "eol/help_table.h"
#include "eol/checkpoint.h"
#include "eol/eol_table.h"

namespace help_table_text {

enum class Page { Help1, Help2, Checkpoints };
Page page = Page::Help1;

#define ROW_0() table.add_row({"", "", ""})
#define ROW_1(a) table.add_row({"", a, ""})
#define ROW_2(a, b) table.add_row({a, "", b})
#define GET_ROW(_0, _1, _2, NAME, ...) NAME
#define ROW(...) GET_ROW(dummy __VA_OPT__(, ) __VA_ARGS__, ROW_2, ROW_1, ROW_0)(__VA_ARGS__)

void sync_table(eol_table& table) {
    if (checkpoints::Editor && page != Page::Checkpoints) {
        page = Page::Checkpoints;
    }
    if (!checkpoints::Editor && page == Page::Checkpoints) {
        page = Page::Help1;
    }

    table.clear_rows();
    table.clear_columns();
    switch (page) {
    case Page::Help1:
        table.set_title("Help (1/2)");
        break;
    case Page::Help2:
        table.set_title("Help (2/2)");
        break;
    case Page::Checkpoints:
        table.set_title("Checkpoints Help");
        table.add_column(200, eol_table::Align::Left);
        table.add_column(0, eol_table::Align::Center);
        table.add_column(200, eol_table::Align::Left);
        ROW("You can add checkpoints to track your best time anywhere in the level!");
        ROW("Apples automatically count as checkpoints");
        ROW("Add custom line checkpoints using left/middle/right-click");
        ROW();
        ROW();
        ROW("Make sure you check the Options menu for customization:");
        ROW();
        ROW("Checkpoints Enabled:", "");
        ROW("     Never", "Checkpoints are disabled on all levels");
        ROW("     Lines Enabled, Apples Disabled",
            "Line checkpoints are enabled; apple checkpoints are disabled");
        ROW("     Enabled if Lines Exist",
            "If any line checkpoint exists, all checkpoints are enabled");
        ROW("     Always", "All checkpoints are always enabled");
        ROW();
        ROW("Checkpoints Time Diff:", "Show time difference compared to previous best time");
        ROW();
        ROW("Checkpoints Speed:", "Show speed when reaching a checkpoint");
        ROW();
        ROW();
        ROW("Mouse buttons:");
        ROW();
        ROW("Left click", "Create line checkpoint");
        ROW("", "Move line checkpoint");
        ROW();
        ROW("Middle click (Ctrl + Left click)", "Toggle checkpoint direction");
        ROW("", "(useful for turnaround levels)");
        ROW();
        ROW("Right click", "Delete line checkpoint");
        ROW("", "Cancel movement of held checkpoint");
        ROW("", "Reset checkpoint best time");
        break;
    }
}

void reset(eol_table& table) {
    page = Page::Help1;
    sync_table(table);
}

bool cycle(eol_table& table) {
    switch (page) {
    case Page::Help1:
        page = Page::Help2;
        break;
    case Page::Help2:
    case Page::Checkpoints:
        return false;
    }
    sync_table(table);
    return true;
}

} // namespace help_table_text
