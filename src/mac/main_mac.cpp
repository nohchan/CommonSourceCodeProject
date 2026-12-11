#define SDL_MAIN_HANDLED
#include <SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include <vector>
#include <string>
#include <algorithm>
#include "emu.h"
#include "Android/osd.h"

EMU* emu = NULL;
char documentDir[_MAX_PATH], emulatorDir[_MAX_PATH], applicationDir[_MAX_PATH], configPath[_MAX_PATH];
bool resetFlag = false;
static std::string fd_name[4], hdd_name, cd_name, tape_name, cart_name;
static std::string base_name(const std::string& p) {
    size_t pos = p.find_last_of("/\\");
    return (pos == std::string::npos) ? p : p.substr(pos + 1);
}


static std::string get_ext_lower(const char* p) {
    const char* d = p ? strrchr(p, '.') : nullptr;
    if (!d) return "";
    std::string e = d;
    std::transform(e.begin(), e.end(), e.begin(), ::tolower);
    return e;
}

static std::string open_mac_file_dialog(const char* title, const char* def_dir = nullptr) {
    std::string dir = def_dir ? def_dir : get_application_path();
    while (dir.size() > 1 && dir.back() == '/') dir.pop_back();
    char cmd[2048], buf[1024] = {0};
    snprintf(cmd, sizeof(cmd), "%s/mac_file_dialog.sh \"%s\" \"%s\"", getenv("HOME"), title, dir.c_str());
    FILE* fp = popen(cmd, "r");
    if (!fp) return "";
    if (fgets(buf, sizeof(buf), fp)) {
        size_t l = strlen(buf);
        while (l > 0 && (buf[l - 1] == '\n' || buf[l - 1] == '\r')) buf[--l] = '\0';
    }
    pclose(fp);
    return buf;
}

static int sdl_to_vk(SDL_Keycode sym, bool* ext = nullptr) {
    if (ext) *ext = false;
    if (sym >= SDLK_a && sym <= SDLK_z) return 'A' + (sym - SDLK_a);
    if (sym >= SDLK_0 && sym <= SDLK_9) return '0' + (sym - SDLK_0);
    if (sym >= SDLK_KP_0 && sym <= SDLK_KP_9) return VK_NUMPAD0 + (sym - SDLK_KP_0);
    if (sym >= SDLK_F1 && sym <= SDLK_F12) return VK_F1 + (sym - SDLK_F1);
    switch (sym) {
        case SDLK_KP_0: return VK_NUMPAD0;
        case SDLK_KP_1: return VK_NUMPAD1;
        case SDLK_KP_2: return VK_NUMPAD2;
        case SDLK_KP_3: return VK_NUMPAD3;
        case SDLK_KP_4: return VK_NUMPAD4;
        case SDLK_KP_5: return VK_NUMPAD5;
        case SDLK_KP_6: return VK_NUMPAD6;
        case SDLK_KP_7: return VK_NUMPAD7;
        case SDLK_KP_8: return VK_NUMPAD8;
        case SDLK_KP_9: return VK_NUMPAD9;
        case SDLK_KP_ENTER: if (ext) *ext = true; return VK_RETURN;
        case SDLK_KP_EQUALS: return 0x92;
        case SDLK_KP_PERIOD: return VK_DECIMAL;
        case SDLK_KP_PLUS: return VK_ADD;
        case SDLK_KP_MINUS: return VK_SUBTRACT;
        case SDLK_KP_MULTIPLY: return VK_MULTIPLY;
        case SDLK_KP_DIVIDE: if (ext) *ext = true; return VK_DIVIDE;
        case SDLK_RETURN: return VK_RETURN;
        case SDLK_ESCAPE: return VK_ESCAPE;
        case SDLK_BACKSPACE: return VK_BACK;
        case SDLK_TAB: return VK_TAB;
        case SDLK_SPACE: return VK_SPACE;
        case SDLK_UP: if (ext) *ext = true; return VK_UP;
        case SDLK_DOWN: if (ext) *ext = true; return VK_DOWN;
        case SDLK_LEFT: if (ext) *ext = true; return VK_LEFT;
        case SDLK_RIGHT: if (ext) *ext = true; return VK_RIGHT;
        case SDLK_INSERT: if (ext) *ext = true; return VK_INSERT;
        case SDLK_DELETE: if (ext) *ext = true; return VK_DELETE;
        case SDLK_HOME: if (ext) *ext = true; return VK_HOME;
        case SDLK_END: if (ext) *ext = true; return VK_END;
        case SDLK_PAGEUP: if (ext) *ext = true; return VK_PRIOR;
        case SDLK_PAGEDOWN: if (ext) *ext = true; return VK_NEXT;
        case SDLK_LSHIFT: case SDLK_RSHIFT: return VK_SHIFT;
        case SDLK_LCTRL: return VK_CONTROL;
        case SDLK_RCTRL: if (ext) *ext = true; return VK_CONTROL;
        case SDLK_LALT: return VK_MENU;
        case SDLK_RALT: if (ext) *ext = true; return VK_MENU;
        case SDLK_CAPSLOCK: return VK_CAPITAL;
        case SDLK_MINUS: return VK_OEM_MINUS;
        case SDLK_EQUALS: return VK_OEM_PLUS;
        case SDLK_COMMA: return VK_OEM_COMMA;
        case SDLK_PERIOD: return VK_OEM_PERIOD;
        case SDLK_SLASH: return VK_OEM_2;
        case SDLK_SEMICOLON: return VK_OEM_1;
        case SDLK_QUOTE: return VK_OEM_7;
        case SDLK_BACKQUOTE: return VK_OEM_3;
        case SDLK_LEFTBRACKET: return VK_OEM_4;
        case SDLK_BACKSLASH: return VK_OEM_5;
        case SDLK_RIGHTBRACKET: return VK_OEM_6;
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

    std::string help;
#ifdef USE_FLOPPY_DISK
    help += "Cmd+1:FD1 | Cmd+2:FD2 | ";
#endif
#ifdef USE_HARD_DISK
    help += "Cmd+3:HDD | ";
#endif
#ifdef USE_COMPACT_DISC
    help += "Cmd+4:CD | ";
#endif
#ifdef USE_TAPE
    help += "Cmd+5:TAPE | ";
#endif
#ifdef USE_CART
    help += "Cmd+6:CART | ";
#endif
#if defined(USE_MONITOR_TYPE) || defined(USE_BOOT_MODE)
    help += "Cmd+Shift+M:Mode | ";
#endif
    help += "Cmd+R:Reset";

    printf("=== CSCP Mac ===\n%s\n", help.c_str()); fflush(stdout);
    SDL_SetHint(SDL_HINT_MAC_BACKGROUND_APP, "0");
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_EVENTS) < 0) return 1;

    initialize_config();
    config.romaji_to_kana = false;
    emu = new EMU(nullptr);
#ifdef USE_FLOPPY_DISK
    if (argc >= 2) emu->open_floppy_disk(0, argv[1], 0);
    if (argc >= 3) emu->open_floppy_disk(1, argv[2], 0);
#endif

    std::string title = "CSCP Mac [" + help + "]";
    SDL_Window* window = SDL_CreateWindow(title.c_str(), SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
        768, 512, SDL_WINDOW_SHOWN | SDL_WINDOW_RESIZABLE | SDL_WINDOW_INPUT_FOCUS);
    SDL_Renderer* renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_ACCELERATED);
    SDL_RaiseWindow(window);
    SDL_StopTextInput();

    int tex_w = 0, tex_h = 0;
    SDL_Texture* texture = NULL;
    std::vector<uint32_t> argb_buf;
    bool running = true;

    while (running) {
        SDL_Event ev;
        while (SDL_PollEvent(&ev)) {
            if (ev.type == SDL_QUIT) running = false;
            else if (ev.type == SDL_WINDOWEVENT) {
                if (ev.window.event == SDL_WINDOWEVENT_FOCUS_LOST && emu->get_osd()) emu->get_osd()->key_lost_focus();
                else if (ev.window.event == SDL_WINDOWEVENT_FOCUS_GAINED) SDL_StopTextInput();
            } else if (ev.type == SDL_MOUSEBUTTONDOWN) {
                SDL_RaiseWindow(window); SDL_StopTextInput();
            } else if (ev.type == SDL_KEYDOWN) {
                SDL_Keymod mod = SDL_GetModState();
                if (mod & KMOD_GUI) {
#ifdef USE_FLOPPY_DISK
                    if (ev.key.keysym.sym == SDLK_1) { std::string p = open_mac_file_dialog("FD1"); if (!p.empty()) emu->open_floppy_disk(0, p.c_str(), 0); }
                    else if (ev.key.keysym.sym == SDLK_2) { std::string p = open_mac_file_dialog("FD2"); if (!p.empty()) emu->open_floppy_disk(1, p.c_str(), 0); }
#endif
#ifdef USE_HARD_DISK
                    if (ev.key.keysym.sym == SDLK_3) { std::string p = open_mac_file_dialog("HDD"); if (!p.empty()) emu->open_hard_disk(0, p.c_str()); hdd_name = base_name(p); }
#endif
#ifdef USE_COMPACT_DISC
                    if (ev.key.keysym.sym == SDLK_4) { std::string p = open_mac_file_dialog("CD"); if (!p.empty()) emu->open_compact_disc(0, p.c_str()); cd_name = base_name(p); }
#endif
#ifdef USE_TAPE
                    if (ev.key.keysym.sym == SDLK_5) { std::string p = open_mac_file_dialog("TAPE"); if (!p.empty()) emu->play_tape(0, p.c_str()); tape_name = base_name(p); }
#endif
#ifdef USE_CART
                    if (ev.key.keysym.sym == SDLK_6) { std::string p = open_mac_file_dialog("CART"); if (!p.empty()) emu->open_cart(0, p.c_str()); cart_name = base_name(p); }
#endif
                    if ((mod & KMOD_SHIFT) && ev.key.keysym.sym == SDLK_m) {
#ifdef USE_MONITOR_TYPE
                        config.monitor_type = (config.monitor_type + 1) % USE_MONITOR_TYPE; emu->update_config();
#ifdef USE_SPECIAL_RESET
                        emu->special_reset();
#else
                        emu->reset();
#endif
#elif defined(USE_BOOT_MODE)
                        config.boot_mode = (config.boot_mode + 1) % USE_BOOT_MODE; emu->update_config(); emu->reset();
#endif
                    } else if (ev.key.keysym.sym == SDLK_r) {
                        if (mod & KMOD_SHIFT) emu->reset();
                        else {
#ifdef USE_SPECIAL_RESET
                            emu->special_reset();
#else
                            emu->reset();
#endif
                        }
                    }
                    continue;
                }
                bool ext = false;
                int vk = sdl_to_vk(ev.key.keysym.sym, &ext);
                printf("[KEY_DOWN] sym=%d vk=0x%02X\n", (int)ev.key.keysym.sym, vk); fflush(stdout);
                if (vk) {
                    bool rep = (ev.key.repeat != 0);
                    emu->key_down(vk, ext, rep);
                }
            } else if (ev.type == SDL_KEYUP) {
                bool ext = false;
                int vk = sdl_to_vk(ev.key.keysym.sym, &ext);
                printf("[KEY_DOWN] sym=%d vk=0x%02X\n", (int)ev.key.keysym.sym, vk); fflush(stdout);
                if (vk) {
                    emu->key_up(vk, ext);
                }
            } else if (ev.type == SDL_DROPFILE) {
                char* d = ev.drop.file; std::string ext = get_ext_lower(d);
                int drv = (SDL_GetModState() & KMOD_SHIFT) ? 1 : 0; bool ok = false;
#ifdef USE_HARD_DISK
                if (!ok && (ext==".hdf"||ext==".hds"||ext==".nhd"||ext==".vhd"||ext==".hdd")) { emu->open_hard_disk(0, d); hdd_name = base_name(d); ok = true; }
#endif
#ifdef USE_COMPACT_DISC
                if (!ok && (ext==".iso"||ext==".cue"||ext==".ccd"||ext==".mds")) { emu->open_compact_disc(0, d); cd_name = base_name(d); ok = true; }
#endif
#ifdef USE_TAPE
                if (!ok && (ext==".tap"||ext==".t88"||ext==".p6"||ext==".mzt"||ext==".cmt"||ext==".wav"||ext==".cas")) { emu->play_tape(0, d); tape_name = base_name(d); ok = true; }
#endif
#ifdef USE_CART
                if (!ok && (ext==".rom"||ext==".bin"||ext==".col"||ext==".sg"||ext==".sms")) { emu->open_cart(0, d); cart_name = base_name(d); ok = true; }
#endif
#ifdef USE_FLOPPY_DISK
                if (!ok) { emu->open_floppy_disk(drv, d, 0); ok = true; }
#endif
                SDL_free(d);
            }
        }
        static int title_tick = 0;
        if (++title_tick >= 6) {
            title_tick = 0;
            std::string st = "CSCP Mac";
#ifdef USE_FLOPPY_DISK
            uint32_t acc = emu->is_floppy_disk_accessed();
            for (int i = 0; i < 2; i++) {
                bool ins = emu->is_floppy_disk_inserted(i);
                bool busy = (acc & (1 << i)) != 0;
                const char* led = busy ? "🔴LOAD" : (ins ? "🟢" : "⚪");
                std::string nm = ins ? (fd_name[i].empty() ? "Disk" : fd_name[i]) : "---";
                char buf[128];
                snprintf(buf, sizeof(buf), " | FD%d:[%s]%s", i + 1, led, nm.c_str());
                st += buf;
            }
#endif
#ifdef USE_HARD_DISK
            {
                bool ins = emu->is_hard_disk_inserted(0);
                const char* led = ins ? "🟢" : "⚪";
                st += std::string(" | HDD:[") + led + "]" + (ins ? hdd_name : "---");
            }
#endif
#ifdef USE_TAPE
            {
                bool ins = emu->is_tape_inserted(0);
                const char* led = ins ? (emu->is_tape_playing(0) ? "🔴▶" : "🟢■") : "⚪";
                st += std::string(" | TAPE:[") + led + "]" + (ins ? tape_name : "---");
            }
#endif
            st += " | " + help;
            SDL_SetWindowTitle(window, st.c_str());
        }
        uint64_t frame_start = SDL_GetPerformanceCounter();
        int run_frames = emu->run(); if (run_frames <= 0) run_frames = 1;
        emu->draw_screen();
        OSD* osd = emu->get_osd();
        bitmap_t* bmp = osd ? osd->get_mac_screen_buffer() : NULL;
        if (bmp && bmp->initialized() && bmp->width > 0 && bmp->height > 0) {
            int draw_w = osd->get_vm_window_width(), draw_h = osd->get_vm_window_height();
            if (draw_w <= 0 || draw_w > bmp->width) draw_w = bmp->width;
            if (draw_h <= 0 || draw_h > bmp->height) draw_h = bmp->height;
            if (draw_w != tex_w || draw_h != tex_h) {
                if (texture) SDL_DestroyTexture(texture);
                tex_w = draw_w; tex_h = draw_h;
                texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, tex_w, tex_h);
                argb_buf.resize(tex_w * tex_h);
                int win_w = osd->get_vm_window_width_aspect(), win_h = osd->get_vm_window_height_aspect();
                if (win_w <= 0) win_w = tex_w; if (win_h <= 0) win_h = tex_h;
                SDL_SetWindowSize(window, win_w < 800 ? win_w * 2 : win_w, win_h < 600 ? win_h * 2 : win_h);
                SDL_SetWindowPosition(window, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED);
            }
            for (int y = 0; y < tex_h; y++) {
                scrntype_t* src = bmp->get_buffer(y); uint32_t* dst = &argb_buf[y * tex_w];
                if (sizeof(scrntype_t) == 4) { for (int x = 0; x < tex_w; x++) dst[x] = 0xFF000000u | (uint32_t)src[x]; }
                else {
                    for (int x = 0; x < tex_w; x++) {
                        uint16_t c = (uint16_t)src[x];
                        dst[x] = 0xFF000000u | ((((c>>11)&0x1F)*255/31)<<16) | ((((c>>5)&0x3F)*255/63)<<8) | ((c&0x1F)*255/31);
                    }
                }
            }
            SDL_UpdateTexture(texture, NULL, argb_buf.data(), tex_w * sizeof(uint32_t));
            SDL_RenderClear(renderer); SDL_RenderCopy(renderer, texture, NULL, NULL); SDL_RenderPresent(renderer);
        }
        double fps = emu->get_frame_rate(); if (fps <= 10.0 || fps > 120.0) fps = 59.94;
        const double target_ms = (1000.0 / fps) * run_frames;
        while (true) {
            double elapsed_ms = (double)(SDL_GetPerformanceCounter() - frame_start) * 1000.0 / (double)SDL_GetPerformanceFrequency();
            if (elapsed_ms >= target_ms) break;
            if (target_ms - elapsed_ms > 2.0) SDL_Delay(1);
        }
    }
    delete emu; if (texture) SDL_DestroyTexture(texture);
    SDL_DestroyRenderer(renderer); SDL_DestroyWindow(window); SDL_Quit();
    return 0;
}
