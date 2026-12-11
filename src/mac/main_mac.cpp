#define SDL_MAIN_HANDLED
#include <SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include <vector>
#include <string>
#include "emu.h"
#include "Android/osd.h"

EMU* emu = NULL;

char documentDir[_MAX_PATH];
char emulatorDir[_MAX_PATH];
char applicationDir[_MAX_PATH];
char configPath[_MAX_PATH];
bool resetFlag = false;

// Mac標準ファイル選択ダイアログ (osascript経由でネイティブFinderダイアログを開く)
static std::string open_mac_file_dialog(const char* title, const char* default_dir = nullptr) {
    std::string dir = default_dir ? default_dir : get_application_path();
    while (dir.size() > 1 && dir.back() == '/') dir.pop_back();
    char cmd[2048];
    snprintf(cmd, sizeof(cmd), "%s/mac_file_dialog.sh \"%s\" \"%s\"", getenv("HOME"), title, dir.c_str());
    FILE* fp = popen(cmd, "r");
    if (!fp) return "";
    char buf[1024] = {0};
    if (fgets(buf, sizeof(buf), fp)) {
        size_t len = strlen(buf);
        while (len > 0 && (buf[len - 1] == '\n' || buf[len - 1] == '\r')) {
            buf[--len] = '\0';
        }
    }
    pclose(fp);
    return std::string(buf);
}

static int sdl_to_vk(SDL_Keycode sym) {
    if (sym >= SDLK_a && sym <= SDLK_z) return 'A' + (sym - SDLK_a);
    if (sym >= SDLK_0 && sym <= SDLK_9) return '0' + (sym - SDLK_0);
    if (sym >= SDLK_KP_0 && sym <= SDLK_KP_9) return VK_NUMPAD0 + (sym - SDLK_KP_0);
    switch (sym) {
        case SDLK_RETURN: case SDLK_KP_ENTER: return VK_RETURN;
        case SDLK_ESCAPE: return VK_ESCAPE;
        case SDLK_BACKSPACE: return VK_BACK;
        case SDLK_TAB: return VK_TAB;
        case SDLK_SPACE: return VK_SPACE;
        case SDLK_UP: return VK_UP;
        case SDLK_DOWN: return VK_DOWN;
        case SDLK_LEFT: return VK_LEFT;
        case SDLK_RIGHT: return VK_RIGHT;
        case SDLK_LSHIFT: case SDLK_RSHIFT: return VK_SHIFT;
        case SDLK_LCTRL: case SDLK_RCTRL: return VK_CONTROL;
        case SDLK_LALT: case SDLK_RALT: return VK_MENU;
        case SDLK_MINUS: return VK_OEM_MINUS;
        case SDLK_EQUALS: return VK_OEM_PLUS;
        case SDLK_COMMA: return VK_OEM_COMMA;
        case SDLK_PERIOD: return VK_OEM_PERIOD;
        case SDLK_SLASH: return VK_OEM_2;
        case SDLK_SEMICOLON: return VK_OEM_1;
        case SDLK_LEFTBRACKET: return VK_OEM_4;
        case SDLK_BACKSLASH: return VK_OEM_5;
        case SDLK_RIGHTBRACKET: return VK_OEM_6;
        case SDLK_F1: return VK_F1;
        case SDLK_F2: return VK_F2;
        case SDLK_F3: return VK_F3;
        case SDLK_F4: return VK_F4;
        case SDLK_F5: return VK_F5;
        case SDLK_F6: return VK_F6;
        case SDLK_F7: return VK_F7;
        case SDLK_F8: return VK_F8;
        case SDLK_F9: return VK_F9;
        case SDLK_F10: return VK_F10;
        case SDLK_F11: return VK_F11;
        case SDLK_F12: return VK_F12;
        default: return 0;
    }
}

int main(int argc, char* argv[]) {
    const char* home = getenv("HOME");
    if (!home) home = ".";
    snprintf(documentDir, sizeof(documentDir), "%s/Downloads", home);
    snprintf(emulatorDir, sizeof(emulatorDir), "%s/Downloads", home);
    snprintf(applicationDir, sizeof(applicationDir), "%s/Downloads", home);
    mkdir(documentDir, 0755);

    printf("=== CSCP Mac (SDL2) Launcher ===\n");
    printf("Shortcuts: Cmd+1 (Open FD1) | Cmd+2 (Open FD2) | Cmd+R (Reset)\n");
    fflush(stdout);

    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_EVENTS) < 0) {
        fprintf(stderr, "SDL_Init failed: %s\n", SDL_GetError());
        return 1;
    }

    initialize_config();

    printf("[STEP 1] Creating EMU instance...\n"); fflush(stdout);
    emu = new EMU(nullptr);
    printf("[STEP 2] EMU created successfully!\n"); fflush(stdout);

#ifdef USE_FLOPPY_DISK
    if (argc >= 2) {
        printf("[STEP 3] Mounting FD1: %s\n", argv[1]); fflush(stdout);
        emu->open_floppy_disk(0, argv[1], 0);
    }
    if (argc >= 3) {
        printf("[STEP 3] Mounting FD2: %s\n", argv[2]); fflush(stdout);
        emu->open_floppy_disk(1, argv[2], 0);
    }
#endif

    SDL_Window* window = SDL_CreateWindow("CSCP Mac [Cmd+1:FD1 | Cmd+2:FD2 | Cmd+R:Reset]",
        SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
        768, 512, SDL_WINDOW_SHOWN | SDL_WINDOW_RESIZABLE);
    SDL_Renderer* renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_ACCELERATED);

    int tex_w = 0, tex_h = 0;
    SDL_Texture* texture = NULL;
    std::vector<uint32_t> argb_buf;

    bool running = true;
    while (running) {
        SDL_Event ev;
        while (SDL_PollEvent(&ev)) {
            if (ev.type == SDL_QUIT) {
                running = false;
            } else if (ev.type == SDL_KEYDOWN) {
                SDL_Keymod mod = SDL_GetModState();
                // Command + 1 / 2 / R でネイティブファイル選択＆リセット
                if (mod & KMOD_GUI) {
#ifdef USE_FLOPPY_DISK
                    if (ev.key.keysym.sym == SDLK_1) {
                        std::string path = open_mac_file_dialog("Select Floppy Disk for FD1");
                        if (!path.empty()) {
                            printf("Mounted FD1: %s\n", path.c_str()); fflush(stdout);
                            emu->open_floppy_disk(0, path.c_str(), 0);
                        }
                        continue;
                    } else if (ev.key.keysym.sym == SDLK_2) {
                        std::string path = open_mac_file_dialog("Select Floppy Disk for FD2");
                        if (!path.empty()) {
                            printf("Mounted FD2: %s\n", path.c_str()); fflush(stdout);
                            emu->open_floppy_disk(1, path.c_str(), 0);
                        }
                        continue;
                    }
#endif
                    if (ev.key.keysym.sym == SDLK_m) {
#ifdef USE_MONITOR_TYPE
                        config.monitor_type = (config.monitor_type + 1) % USE_MONITOR_TYPE;
                        printf("Monitor Type changed -> %d (%s)\n", config.monitor_type,
                            config.monitor_type == 0 ? "High-Res (24kHz)" : "Standard (15kHz)");
                        fflush(stdout);
                        emu->update_config();
#ifdef USE_SPECIAL_RESET
                        emu->special_reset();
#else
                        emu->reset();
#endif
#elif defined(USE_BOOT_MODE)
                        config.boot_mode = (config.boot_mode + 1) % USE_BOOT_MODE;
                        printf("Boot Mode changed -> %d\n", config.boot_mode);
                        fflush(stdout);
                        emu->update_config();
                        emu->reset();
#endif
                        continue;
                    }
                    if (ev.key.keysym.sym == SDLK_r) {
                        printf("Resetting VM...\n"); fflush(stdout);
                        emu->reset();
                        continue;
                    }
                }
                int vk = sdl_to_vk(ev.key.keysym.sym);
                if (vk) {
                    emu->key_down(vk, false, ev.key.repeat != 0);
                    if (emu->get_osd()) emu->get_osd()->key_down(vk, false, ev.key.repeat != 0);
                }
            } else if (ev.type == SDL_KEYUP) {
                int vk = sdl_to_vk(ev.key.keysym.sym);
                if (vk) {
                    emu->key_up(vk, false);
                    if (emu->get_osd()) emu->get_osd()->key_up(vk, false);
                }
            } else if (ev.type == SDL_DROPFILE) {
                char* dropped = ev.drop.file;
                int drv = (SDL_GetModState() & KMOD_SHIFT) ? 1 : 0;
                printf("Mounted FD%d: %s\n", drv + 1, dropped); fflush(stdout);
#ifdef USE_FLOPPY_DISK
                emu->open_floppy_disk(drv, dropped, 0);
#endif
                SDL_free(dropped);
            }
        }

        uint64_t frame_start = SDL_GetPerformanceCounter();

        int extra_frames = 0;
        int run_frames = emu->run();
        if (run_frames <= 0) run_frames = 1;
        emu->draw_screen();

        OSD* osd = emu->get_osd();
        bitmap_t* bmp = osd ? osd->get_mac_screen_buffer() : NULL;
        if (bmp && bmp->initialized() && bmp->width > 0 && bmp->height > 0) {
            int draw_w = osd->get_vm_window_width();
            int draw_h = osd->get_vm_window_height();
            if (draw_w <= 0 || draw_w > bmp->width) draw_w = bmp->width;
            if (draw_h <= 0 || draw_h > bmp->height) draw_h = bmp->height;

            if (draw_w != tex_w || draw_h != tex_h) {
                if (texture) SDL_DestroyTexture(texture);
                tex_w = draw_w;
                tex_h = draw_h;
                texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, tex_w, tex_h);
                argb_buf.resize(tex_w * tex_h);
                int win_w = osd->get_vm_window_width_aspect();
                int win_h = osd->get_vm_window_height_aspect();
                if (win_w <= 0) win_w = tex_w;
                if (win_h <= 0) win_h = tex_h;
                printf("Screen: bmp=%dx%d draw=%dx%d win=%dx%d scrntype=%zu\n", bmp->width, bmp->height, draw_w, draw_h, win_w, win_h, sizeof(scrntype_t)); fflush(stdout);
                SDL_SetWindowSize(window, win_w < 800 ? win_w * 2 : win_w, win_h < 600 ? win_h * 2 : win_h);
                SDL_SetWindowPosition(window, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED);
                            }
            for (int y = 0; y < tex_h; y++) {
                scrntype_t* src = bmp->get_buffer(y);
                uint32_t* dst = &argb_buf[y * tex_w];
                if (sizeof(scrntype_t) == 4) {
                    for (int x = 0; x < tex_w; x++) {
                        dst[x] = 0xFF000000u | (uint32_t)src[x];
                    }
                } else {
                    for (int x = 0; x < tex_w; x++) {
                        uint16_t c = (uint16_t)src[x];
                        uint8_t r = ((c >> 11) & 0x1F) * 255 / 31;
                        uint8_t g = ((c >> 5)  & 0x3F) * 255 / 63;
                        uint8_t b = (c & 0x1F)         * 255 / 31;
                        dst[x] = 0xFF000000u | (r << 16) | (g << 8) | b;
                    }
                }
            }
            SDL_UpdateTexture(texture, NULL, argb_buf.data(), tex_w * sizeof(uint32_t));
            SDL_RenderClear(renderer);
            SDL_RenderCopy(renderer, texture, NULL, NULL);
            SDL_RenderPresent(renderer);
        }

        double fps = emu->get_frame_rate();
        if (fps <= 10.0 || fps > 120.0) fps = 59.94;
        const double target_ms = (1000.0 / fps) * run_frames;
        while (true) {
            double elapsed_ms = (double)(SDL_GetPerformanceCounter() - frame_start) * 1000.0 / (double)SDL_GetPerformanceFrequency();
            if (elapsed_ms >= target_ms) break;
            if (target_ms - elapsed_ms > 2.0) SDL_Delay(1);
        }
    }

    delete emu;
    if (texture) SDL_DestroyTexture(texture);
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
}
