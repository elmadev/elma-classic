#include "menu/intro.h"
#include "eol/settings.h"
#include "game/state.h"
#include "main.h"
#include "menu/main.h"
#include "menu/options.h"
#include "menu/pic.h"
#include "menu/player.h"
#include "pic/pic8.h"
#include "pic/surface.h"
#include "platform/implementation.h"
#include "platform/scancode.h"
#include "systems_init.h"

static void show_intro_screen() {
    pic8* intro_screen = lock_backbuffer_pic(false);
    intro_screen->fill_box(BLACK_PALETTE_ID);
    blit8(intro_screen, Intro, SCREEN_WIDTH / 2 - Intro->get_width() / 2,
          SCREEN_HEIGHT / 2 - Intro->get_height() / 2);
    unlock_backbuffer_pic();
}

void menu_intro() {
    systems_init::init_pre_intro();

    // Load intro.pcx and hide the version
    if (!EolSettings->skip_intro()) {
        Intro = new pic8("intro.pcx");
        Intro->fill_box(0, 410, Intro->get_width(), 450, Intro->gpixel(0, 409));
        Intro->add_transparency();
    }

    // Display intro.pcx
    MenuPalette->set();
    if (!EolSettings->skip_intro()) {
        show_intro_screen();
    }

    systems_init::init_post_intro();

    // Await for key input before scrolling intro.pcx
    if (!EolSettings->skip_intro()) {
        while (true) {
            handle_events();
            if (get_any_key_just_pressed()) {
                break;
            }
            show_intro_screen();
        }
    }

    if (State->player_count == 0) {
        while (!menu_player_create(true)) {
            menu_prompt_exit();
        }
    } else {
        if (!EolSettings->skip_intro()) {
            while (!menu_player_choose(true, false)) {
                menu_prompt_exit();
            }
        }
    }

    if (EolSettings->nick().empty() && EolSettings->password().empty()) {
        menu_online();
    }

    menu_main();

    internal_error("menu_intro!");
}
