#include "platform/implementation.h"

#include "api/api.h"
#include "editor/dialog.h"
#include "editor/editor.h"
#include "eol/eol.h"
#include "eol/settings.h"
#include "main.h"
#include "pic/pic8.h"
#include "pic/surface.h"
#include "platform/sdl/gl_renderer.h"
#include "platform/sdl/keyboard.h"
#include "platform/text_input.h"
#include "sound/engine.h"
#include <SDL.h>
#include <algorithm>
#include <chrono>
#include <cstring>
#include <filesystem>
#include <format>

static SDL_Window* SDLWindow = nullptr;
static SDL_Surface* SDLSurfaceMain = nullptr;
static SDL_Surface* SDLSurfacePaletted = nullptr;
static palette* CurrentPalette = nullptr;

static bool LeftMouseDown = false;
static bool MiddleMouseDown = false;
static bool RightMouseDown = false;

// Per-frame mouse state for was_left/right_mouse_just_clicked()
static bool LeftMouseDownPrevFrame = false;
static bool MiddleMouseDownPrevFrame = false;
static bool RightMouseDownPrevFrame = false;

static int MouseWheelDelta = 0;
static bool CursorRequested = true;
static long long LastMouseMotionTime = 0;
static constexpr long long CURSOR_HIDE_DELAY_MS = 1000;

void message_box(const char* text) {
    // As per docs, can be called even before SDL_Init
    // SDLWindow will either be a handle to the window, or nullptr if no parent
    SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Message", text, SDLWindow);
}

void platform_open_url(const char* url) {
    if (SDL_OpenURL(url) < 0) {
        message_box(SDL_GetError());
    }
}

long long get_milliseconds() { return SDL_GetTicks64(); }

static void refresh_software_surface() {
    SDLSurfaceMain = SDL_GetWindowSurface(SDLWindow);
    if (!SDLSurfaceMain) {
        internal_error(SDL_GetError());
    }
}

static void initialize_renderer(int width, int height) {
    if (EolSettings->renderer() == RendererType::OpenGL) {
        gl_init(SDLWindow, width, height, SDLSurfacePaletted->pitch);
    } else {
        refresh_software_surface();
    }
#ifdef DEBUG
    if (EolSettings->renderer() != RendererType::Software && SDLSurfaceMain) {
        internal_error("SDLSurfaceMain can only exist with software renderer!");
    }
#endif
}

static void resize_renderer(int width, int height) {
    if (EolSettings->renderer() == RendererType::OpenGL) {
        gl_resize(width, height, SDLSurfacePaletted->pitch);
    } else {
        refresh_software_surface();
    }
#ifdef DEBUG
    if (EolSettings->renderer() != RendererType::Software && SDLSurfaceMain) {
        internal_error("SDLSurfaceMain can only exist with software renderer!");
    }
#endif
}

static void create_palette_surface() {
    SDL_FreeSurface(SDLSurfacePaletted);
    SDLSurfacePaletted =
        SDL_CreateRGBSurfaceWithFormat(0, SCREEN_WIDTH, SCREEN_HEIGHT, 0, SDL_PIXELFORMAT_INDEX8);
    if (!SDLSurfacePaletted) {
        internal_error(SDL_GetError());
    }
}

static void apply_current_palette() {
    if (CurrentPalette) {
        CurrentPalette->set();
    }
}

static void create_surfaces(int width, int height) {
    create_palette_surface();
    initialize_renderer(width, height);
    apply_current_palette();
}

static void setup_surfaces(int width, int height) {
    create_palette_surface();
    resize_renderer(width, height);
    apply_current_palette();
}

static void destroy_window() {
    gl_cleanup();

    if (SDLSurfaceMain) {
        SDL_DestroyWindowSurface(SDLWindow);
        SDLSurfaceMain = nullptr;
    }
    if (SDLWindow) {
        SDL_DestroyWindow(SDLWindow);
        SDLWindow = nullptr;
    }
}

static bool create_window(int window_pos_x, int window_pos_y, int width, int height) {
    if (EolSettings->renderer() == RendererType::OpenGL) {
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 4);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 1);
    }

    int window_flags = EolSettings->renderer() == RendererType::OpenGL ? SDL_WINDOW_OPENGL : 0;
    window_flags |= SDL_WINDOW_RESIZABLE;

    SDLWindow =
        SDL_CreateWindow("Elasto Mania", window_pos_x, window_pos_y, width, height, window_flags);
    if (!SDLWindow) {
        internal_error(SDL_GetError());
    }

    create_surfaces(width, height);
    return platform_apply_fullscreen_mode();
}

bool is_fullscreen() {
    Uint32 flags = SDL_GetWindowFlags(SDLWindow);
    return flags & (SDL_WINDOW_FULLSCREEN | SDL_WINDOW_FULLSCREEN_DESKTOP);
}

// This is called after the window has finished resizing.
void window_resize_event(int width, int height) {
    // Don't save the new size to EolSettings
    SCREEN_WIDTH = width;
    SCREEN_HEIGHT = height;
    setup_surfaces(width, height);
    on_resolution_change();
}

bool platform_apply_fullscreen_mode() {
    if (!SDLWindow) {
        return false;
    }

    int width = SCREEN_WIDTH;
    int height = SCREEN_HEIGHT;

    switch (EolSettings->fullscreen()) {
    case FullscreenMode::Windowed:
        SDL_SetWindowFullscreen(SDLWindow, 0);
        SDL_SetWindowSize(SDLWindow, SCREEN_WIDTH, SCREEN_HEIGHT);
        SDL_SetWindowPosition(SDLWindow, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED);
        break;
    case FullscreenMode::Fullscreen: {
        // Snap to the closest supported display mode if the current resolution
        // doesn't match (e.g. stale settings from a different monitor, or an
        // arbitrary windowed resolution).
        SDL_DisplayMode desired = {};
        desired.w = SCREEN_WIDTH;
        desired.h = SCREEN_HEIGHT;
        SDL_DisplayMode closest;
        if (!SDL_GetClosestDisplayMode(0, &desired, &closest)) {
            internal_error("No matching display mode found");
            break;
        }
        SDL_SetWindowDisplayMode(SDLWindow, &closest);
        if (closest.w != SCREEN_WIDTH || closest.h != SCREEN_HEIGHT) {
            SDL_SetWindowSize(SDLWindow, closest.w, closest.h);
        }
        SDL_SetWindowFullscreen(SDLWindow, SDL_WINDOW_FULLSCREEN);
        width = closest.w;
        height = closest.h;
        break;
    }
    case FullscreenMode::FullscreenDesktop:
        // The actual size can differ from the desktop display mode (e.g. macOS
        // excludes the notch area) and is only known after entering fullscreen.
        SDL_SetWindowFullscreen(SDLWindow, SDL_WINDOW_FULLSCREEN_DESKTOP);
        SDL_GetWindowSize(SDLWindow, &width, &height);
        break;
    }

    if (width != SCREEN_WIDTH || height != SCREEN_HEIGHT) {
        SCREEN_WIDTH = width;
        SCREEN_HEIGHT = height;
        EolSettings->persist_screen_width(width);
        EolSettings->persist_screen_height(height);
        setup_surfaces(width, height);
        return true;
    }

    resize_renderer(SCREEN_WIDTH, SCREEN_HEIGHT);
    return false;
}

void platform_init() {
    SDL_SetHint(SDL_HINT_VIDEO_ALLOW_SCREENSAVER, "1");

    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS)) {
        internal_error(SDL_GetError());
    }

    SDL_EventState(SDL_DROPFILE, SDL_DISABLE);
    SDL_EventState(SDL_DROPTEXT, SDL_DISABLE);

    create_window(SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, SCREEN_WIDTH, SCREEN_HEIGHT);

    keyboard::init();
    LastMouseMotionTime = get_milliseconds();
}

void platform_resize_window(int width, int height) {
    if (!SDLWindow) {
        internal_error("platform_resize_window no window!");
    }

    if (!is_fullscreen()) {
        // Keep window centered
        int x;
        int y;
        SDL_GetWindowPosition(SDLWindow, &x, &y);
        int dx = SCREEN_WIDTH - width;
        int dy = SCREEN_HEIGHT - height;
        SDL_SetWindowPosition(SDLWindow, x + dx / 2, y + dy / 2);
    }

    SCREEN_WIDTH = width;
    SCREEN_HEIGHT = height;

    if (EolSettings->fullscreen() == FullscreenMode::Fullscreen) {
        SDL_DisplayMode desired = {};
        desired.w = width;
        desired.h = height;
        SDL_DisplayMode closest;
        if (!SDL_GetClosestDisplayMode(0, &desired, &closest)) {
            internal_error("No matching display mode found");
            return;
        }
        if (closest.w != width || closest.h != height) {
            width = closest.w;
            height = closest.h;
            SCREEN_WIDTH = width;
            SCREEN_HEIGHT = height;
            EolSettings->persist_screen_width(width);
            EolSettings->persist_screen_height(height);
        }

        if (EolSettings->renderer() == RendererType::Software) {
            // Recreate the window in fullscreen software mode to avoid issues
            // with window surfaces not resizing after a display mode change.
            platform_recreate_window();
            return;
        }

        // Cycle fullscreen off and back on to force SDL2 to apply the new
        // display mode (SDL_SetWindowFullscreen is a no-op when already fullscreen).
        SDL_SetWindowFullscreen(SDLWindow, 0);
        SDL_SetWindowDisplayMode(SDLWindow, &closest);
        SDL_SetWindowFullscreen(SDLWindow, SDL_WINDOW_FULLSCREEN);
    } else {
        SDL_SetWindowSize(SDLWindow, width, height);
    }

    setup_surfaces(width, height);
}

std::vector<std::pair<int, int>> platform_get_display_modes() {
    std::vector<std::pair<int, int>> modes;
    int count = SDL_GetNumDisplayModes(0);
    for (int i = 0; i < count; i++) {
        SDL_DisplayMode mode;
        if (SDL_GetDisplayMode(0, i, &mode) == 0) {
            std::pair<int, int> res = {mode.w, mode.h};
            if (std::find(modes.begin(), modes.end(), res) == modes.end()) {
                modes.push_back(res);
            }
        }
    }
    std::sort(modes.begin(), modes.end());
    return modes;
}

std::pair<int, int> platform_get_desktop_resolution() {
    SDL_DisplayMode mode;
    if (SDL_GetDesktopDisplayMode(0, &mode) == 0) {
        return {mode.w, mode.h};
    }
    return {SCREEN_WIDTH, SCREEN_HEIGHT};
}

void platform_recreate_window() {
    int x;
    int y;
    SDL_GetWindowPosition(SDLWindow, &x, &y);
    destroy_window();
    if (create_window(x, y, SCREEN_WIDTH, SCREEN_HEIGHT)) {
        on_resolution_change();
    }
}

bool has_window() { return SDLWindow != nullptr; }

static bool SurfaceLocked = false;

void lock_backbuffer(pic8& view, bool flipped) {
    if (SurfaceLocked) {
        internal_error("lock_backbuffer SurfaceLocked!");
    }
    SurfaceLocked = true;

    int pitch = SDLSurfacePaletted->pitch;
    int width = SDLSurfacePaletted->w;
    int height = SDLSurfacePaletted->h;
    unsigned char* pixels = (unsigned char*)SDLSurfacePaletted->pixels;
    view.subview(width, height, pixels, pitch, flipped);
}

void unlock_backbuffer() {
    if (!SurfaceLocked) {
        internal_error("unlock_backbuffer !SurfaceLocked!");
    }
    SurfaceLocked = false;

    if (EolSettings->renderer() == RendererType::OpenGL) {
        gl_upload_frame((unsigned char*)SDLSurfacePaletted->pixels, SDLSurfacePaletted->pitch);
        gl_present();
        SDL_GL_SwapWindow(SDLWindow);
    } else {
        SDL_BlitSurface(SDLSurfacePaletted, nullptr, SDLSurfaceMain, nullptr);
        SDL_UpdateWindowSurface(SDLWindow);
    }
}

bool platform_render_error(pic8* buffer) {
    if (!SDLWindow || !SDLSurfacePaletted || !buffer) {
        return false;
    }

    SurfaceLocked = false;
    pic8 view;
    lock_backbuffer(view, false);
    blit8(&view, buffer);
    unlock_backbuffer();
    return true;
}

palette::palette(unsigned char* palette_data) {
    SDL_Color* pal = new SDL_Color[256];
    for (int i = 0; i < 256; i++) {
        pal[i].r = palette_data[3 * i];
        pal[i].g = palette_data[3 * i + 1];
        pal[i].b = palette_data[3 * i + 2];
        pal[i].a = 0xFF;
    }
    data = (void*)pal;
}

palette::~palette() { delete[] (SDL_Color*)data; }

void palette::set() {
    CurrentPalette = this;
    SDL_SetPaletteColors(SDLSurfacePaletted->format->palette, (const SDL_Color*)data, 0, 256);
    if (EolSettings->renderer() == RendererType::OpenGL) {
        gl_update_palette(data);
    }
}

void handle_events() {
    keyboard::begin_frame();
    MouseWheelDelta = 0;
    LeftMouseDownPrevFrame = LeftMouseDown;
    MiddleMouseDownPrevFrame = MiddleMouseDown;
    RightMouseDownPrevFrame = RightMouseDown;

    SDL_Event event;
    while (SDL_PollEvent(&event)) {
        switch (event.type) {
        case SDL_QUIT:
            // Exit request probably sent by user to terminate program
            if (InEditor && LevelChanged) {
                // Disallow exiting if unsaved changes in editor
                break;
            }
            quit();
            break;
        case SDL_WINDOWEVENT:
            if (event.window.event == SDL_WINDOWEVENT_RESIZED) {
                window_resize_event(event.window.data1, event.window.data2);
            }
            break;
        case SDL_KEYDOWN: {
            SDL_Scancode scancode = event.key.keysym.scancode;
            keyboard::record_key_down(scancode);

#ifdef __APPLE__
            // macOS exclusive fullscreen captures the display and blocks
            // Cmd+Tab/M/H. Intercept them and minimize the window.
            if (EolSettings->fullscreen() == FullscreenMode::Fullscreen) {
                bool is_cmd = event.key.keysym.mod & KMOD_GUI;
                if (is_cmd && (scancode == SDL_SCANCODE_TAB || scancode == SDL_SCANCODE_M)) {
                    SDL_MinimizeWindow(SDLWindow);
                    break;
                }
                if (is_cmd && scancode == SDL_SCANCODE_H) {
                    SDL_HideWindow(SDLWindow);
                    break;
                }
            }
#endif

            // On macos, SDL suppresses SDL_TEXTINPUT while Ctrl is held, so
            // resolve the layout-specific keycode here to support LCtrl search.
            // Wayland delivers SDL_TEXTINPUT anyway and is de-duplicated below.
            if (EolSettings->lctrl_search()) {
                bool is_lctrl_pressed = event.key.keysym.mod & KMOD_LCTRL;
                if (is_lctrl_pressed) {
                    SDL_Keycode sym = SDL_GetKeyFromScancode(event.key.keysym.scancode);
                    if (sym > 0 && sym < 128) {
                        add_char_to_buffer((char)sym);
                    }
                }
            }
            break;
        }
        case SDL_TEXTINPUT:
            // Disallow SDL_TEXTINPUT if lctrl is held
            if (EolSettings->lctrl_search() && (SDL_GetModState() & KMOD_LCTRL)) {
                break;
            }
            add_text_to_buffer(event.text.text);
            break;
        case SDL_MOUSEWHEEL:
            MouseWheelDelta = event.wheel.y > 0 ? 1 : -1;
            break;
        case SDL_MOUSEBUTTONDOWN:
            if (event.button.button == SDL_BUTTON_LEFT) {
                SDL_Keymod mod = SDL_GetModState();
                if (mod & KMOD_CTRL) {
                    // Ctrl+Click is middle click in case the user has no middle button
                    MiddleMouseDown = true;
                } else {
                    LeftMouseDown = true;
                }
            }
            if (event.button.button == SDL_BUTTON_MIDDLE) {
                MiddleMouseDown = true;
            }
            if (event.button.button == SDL_BUTTON_RIGHT) {
                RightMouseDown = true;
            }
            break;
        case SDL_MOUSEBUTTONUP:
            if (event.button.button == SDL_BUTTON_LEFT) {
                if (LeftMouseDown) {
                    LeftMouseDown = false;
                } else {
                    MiddleMouseDown = false;
                }
            }
            if (event.button.button == SDL_BUTTON_MIDDLE) {
                MiddleMouseDown = false;
            }
            if (event.button.button == SDL_BUTTON_RIGHT) {
                RightMouseDown = false;
            }
            break;
        case SDL_MOUSEMOTION:
            LastMouseMotionTime = get_milliseconds();
            break;
        }
    }

    if (CursorRequested) {
        bool should_show = (get_milliseconds() - LastMouseMotionTime) < CURSOR_HIDE_DELAY_MS;
        SDL_ShowCursor(should_show ? SDL_ENABLE : SDL_DISABLE);
    }

    keyboard::end_frame();
    eol_api::update();
    EolClient->tick();
}

void hide_cursor() {
    CursorRequested = false;
    SDL_ShowCursor(SDL_DISABLE);
}

void show_cursor() { CursorRequested = true; }

void get_mouse_position(int* x, int* y) { SDL_GetMouseState(x, y); }
void set_mouse_position(int x, int y) { SDL_WarpMouseInWindow(nullptr, x, y); }

bool was_left_mouse_just_clicked() { return LeftMouseDown && !LeftMouseDownPrevFrame; }

bool was_middle_mouse_just_clicked() { return MiddleMouseDown && !MiddleMouseDownPrevFrame; }

bool was_right_mouse_just_clicked() { return RightMouseDown && !RightMouseDownPrevFrame; }

std::string get_clipboard_text() {
    char* text = SDL_GetClipboardText();
    if (!text) {
        return {};
    }
    std::string result(text);
    SDL_free(text);
    return result;
}

int get_mouse_wheel_delta() { return MouseWheelDelta; }

static SDL_AudioDeviceID SDLAudioDevice;

static void audio_callback(void* /*udata*/, Uint8* stream, int len) {
    sound_mixer((short*)stream, len / 2);
}

void open_sound_device() {
    if (SDLAudioDevice) {
        internal_error("Sound device already open!");
    }

    SDL_AudioSpec desired_spec;
    memset(&desired_spec, 0, sizeof(desired_spec));
    desired_spec.callback = audio_callback;
    desired_spec.freq = SOUND_SAMPLE_RATE;
    desired_spec.channels = 1;
    desired_spec.samples = 512;
    desired_spec.format = AUDIO_S16LSB;

    if (SDL_InitSubSystem(SDL_INIT_AUDIO) < 0) {
        internal_error(std::string("Failed to initialize audio subsystem:\n") + SDL_GetError());
    }
    SDL_AudioSpec obtained_spec;
    SDLAudioDevice = SDL_OpenAudioDevice(nullptr, 0, &desired_spec, &obtained_spec, 0);
    if (SDLAudioDevice == 0) {
        internal_error(std::string("Failed to open audio device:\n") + SDL_GetError());
    }
    if (obtained_spec.format != desired_spec.format) {
        internal_error("Failed to get correct audio format");
    }
    SDL_PauseAudioDevice(SDLAudioDevice, 0);
}

void close_sound_device() {
    if (!SDLAudioDevice) {
        return;
    }
    SDL_CloseAudioDevice(SDLAudioDevice);
    SDLAudioDevice = 0;
    SDL_QuitSubSystem(SDL_INIT_AUDIO);
}

bool platform_save_screenshot() {
    if (!SDLSurfacePaletted) {
        return false;
    }

    std::filesystem::create_directories("screenshots");

    auto now = std::chrono::system_clock::now();
    auto time = std::chrono::floor<std::chrono::seconds>(now);
    std::string filename = std::format("screenshots/{:%Y-%m-%d_%H-%M-%S}.bmp", time);

    return SDL_SaveBMP(SDLSurfacePaletted, filename.c_str()) == 0;
}

void enable_screensaver() { SDL_EnableScreenSaver(); }

void disable_screensaver() { SDL_DisableScreenSaver(); }
