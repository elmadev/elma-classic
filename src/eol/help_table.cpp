#include "eol/help_table.h"
#include "eol/checkpoint.h"
#include "eol/eol_table.h"

namespace help_table_text {

enum class Page { Help1, Help2, Checkpoints };
Page page = Page::Help1;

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
