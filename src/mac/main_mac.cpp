#define SDL_MAIN_HANDLED
#include <SDL.h>
#include <unistd.h>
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
    if (sym == SDLK_F12 || sym == SDLK_RALT) return 0x15;
    if (sym >= SDLK_F1 && sym <= SDLK_F10) return VK_F1 + (sym - SDLK_F1);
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


#include <map>
#include <deque>

struct KanaStroke { int vk; bool shift; };
static bool g_romaji_mode = false;
static bool g_kana_locked = false;
static std::string g_romaji_buf;

struct QueuedKey { int vk; bool shift; int hold_frames; };
static std::deque<QueuedKey> g_key_queue;

static void send_vk_tap(EMU* emu, int vk, bool shift) {
    (void)emu;
    g_key_queue.push_back({vk, shift, 2});
}

static const std::map<std::string, std::vector<KanaStroke>>& get_romaji_table() {
    static const std::map<std::string, std::vector<KanaStroke>> tbl = {
        {"A", {{0x31,false}}},
        {"I", {{0x32,false}}},
        {"U", {{0x33,false}}},
        {"E", {{0x34,false}}},
        {"O", {{0x35,false}}},
        {"KA", {{0x51,false}}},
        {"KI", {{0x57,false}}},
        {"KU", {{0x45,false}}},
        {"KE", {{0x52,false}}},
        {"KO", {{0x54,false}}},
        {"SA", {{0x41,false}}},
        {"SHI", {{0x53,false}}},
        {"SI", {{0x53,false}}},
        {"SU", {{0x44,false}}},
        {"SE", {{0x46,false}}},
        {"SO", {{0x47,false}}},
        {"TA", {{0x5A,false}}},
        {"CHI", {{0x58,false}}},
        {"TI", {{0x58,false}}},
        {"TSU", {{0x43,false}}},
        {"TU", {{0x43,false}}},
        {"TE", {{0x56,false}}},
        {"TO", {{0x42,false}}},
        {"NA", {{0x36,false}}},
        {"NI", {{0x37,false}}},
        {"NU", {{0x38,false}}},
        {"NE", {{0x39,false}}},
        {"NO", {{0x30,false}}},
        {"HA", {{0x59,false}}},
        {"HI", {{0x55,false}}},
        {"FU", {{0x49,false}}},
        {"HU", {{0x49,false}}},
        {"HE", {{0x4F,false}}},
        {"HO", {{0x50,false}}},
        {"MA", {{0x48,false}}},
        {"MI", {{0x4A,false}}},
        {"MU", {{0x4B,false}}},
        {"ME", {{0x4C,false}}},
        {"MO", {{0xBB,false}}},
        {"YA", {{0x4E,false}}},
        {"YU", {{0x4D,false}}},
        {"YO", {{0xBC,false}}},
        {"RA", {{0xBD,false}}},
        {"RI", {{0xDE,false}}},
        {"RU", {{0xDC,false}}},
        {"RE", {{0xC0,false}}},
        {"RO", {{0xDB,false}}},
        {"WA", {{0xBE,false}}},
        {"WO", {{0xBF,false}}},
        {"NN", {{0xE2,false}}},
        {"N'", {{0xE2,false}}},
        {"-", {{0xBA,true}}},
        {"GA", {{0x51,false},{0xBA,false}}},
        {"GI", {{0x57,false},{0xBA,false}}},
        {"GU", {{0x45,false},{0xBA,false}}},
        {"GE", {{0x52,false},{0xBA,false}}},
        {"GO", {{0x54,false},{0xBA,false}}},
        {"ZA", {{0x41,false},{0xBA,false}}},
        {"JI", {{0x53,false},{0xBA,false}}},
        {"ZI", {{0x53,false},{0xBA,false}}},
        {"ZU", {{0x44,false},{0xBA,false}}},
        {"ZE", {{0x46,false},{0xBA,false}}},
        {"ZO", {{0x47,false},{0xBA,false}}},
        {"DA", {{0x5A,false},{0xBA,false}}},
        {"DI", {{0x58,false},{0xBA,false}}},
        {"DU", {{0x43,false},{0xBA,false}}},
        {"DE", {{0x56,false},{0xBA,false}}},
        {"DO", {{0x42,false},{0xBA,false}}},
        {"BA", {{0x59,false},{0xBA,false}}},
        {"BI", {{0x55,false},{0xBA,false}}},
        {"BU", {{0x49,false},{0xBA,false}}},
        {"BE", {{0x4F,false},{0xBA,false}}},
        {"BO", {{0x50,false},{0xBA,false}}},
        {"PA", {{0x59,false},{0xDD,false}}},
        {"PI", {{0x55,false},{0xDD,false}}},
        {"PU", {{0x49,false},{0xDD,false}}},
        {"PE", {{0x4F,false},{0xDD,false}}},
        {"PO", {{0x50,false},{0xDD,false}}},
        {"VU", {{0x33,false},{0xBA,false}}},
        {"KYA", {{0x57,false},{0x4E,true}}},
        {"KYU", {{0x57,false},{0x4D,true}}},
        {"KYO", {{0x57,false},{0xBC,true}}},
        {"SHA", {{0x53,false},{0x4E,true}}},
        {"SHU", {{0x53,false},{0x4D,true}}},
        {"SHO", {{0x53,false},{0xBC,true}}},
        {"SYA", {{0x53,false},{0x4E,true}}},
        {"SYU", {{0x53,false},{0x4D,true}}},
        {"SYO", {{0x53,false},{0xBC,true}}},
        {"CHA", {{0x58,false},{0x4E,true}}},
        {"CHU", {{0x58,false},{0x4D,true}}},
        {"CHO", {{0x58,false},{0xBC,true}}},
        {"TYA", {{0x58,false},{0x4E,true}}},
        {"TYU", {{0x58,false},{0x4D,true}}},
        {"TYO", {{0x58,false},{0xBC,true}}},
        {"NYA", {{0x37,false},{0x4E,true}}},
        {"NYU", {{0x37,false},{0x4D,true}}},
        {"NYO", {{0x37,false},{0xBC,true}}},
        {"HYA", {{0x55,false},{0x4E,true}}},
        {"HYU", {{0x55,false},{0x4D,true}}},
        {"HYO", {{0x55,false},{0xBC,true}}},
        {"MYA", {{0x4A,false},{0x4E,true}}},
        {"MYU", {{0x4A,false},{0x4D,true}}},
        {"MYO", {{0x4A,false},{0xBC,true}}},
        {"RYA", {{0xDE,false},{0x4E,true}}},
        {"RYU", {{0xDE,false},{0x4D,true}}},
        {"RYO", {{0xDE,false},{0xBC,true}}},
        {"GYA", {{0x57,false},{0xBA,false},{0x4E,true}}},
        {"GYU", {{0x57,false},{0xBA,false},{0x4D,true}}},
        {"GYO", {{0x57,false},{0xBA,false},{0xBC,true}}},
        {"JA", {{0x53,false},{0xBA,false},{0x4E,true}}},
        {"JU", {{0x53,false},{0xBA,false},{0x4D,true}}},
        {"JO", {{0x53,false},{0xBA,false},{0xBC,true}}},
        {"JYA", {{0x53,false},{0xBA,false},{0x4E,true}}},
        {"JYU", {{0x53,false},{0xBA,false},{0x4D,true}}},
        {"JYO", {{0x53,false},{0xBA,false},{0xBC,true}}},
        {"ZYA", {{0x53,false},{0xBA,false},{0x4E,true}}},
        {"ZYU", {{0x53,false},{0xBA,false},{0x4D,true}}},
        {"ZYO", {{0x53,false},{0xBA,false},{0xBC,true}}},
        {"DYA", {{0x58,false},{0xBA,false},{0x4E,true}}},
        {"DYU", {{0x58,false},{0xBA,false},{0x4D,true}}},
        {"DYO", {{0x58,false},{0xBA,false},{0xBC,true}}},
        {"BYA", {{0x55,false},{0xBA,false},{0x4E,true}}},
        {"BYU", {{0x55,false},{0xBA,false},{0x4D,true}}},
        {"BYO", {{0x55,false},{0xBA,false},{0xBC,true}}},
        {"PYA", {{0x55,false},{0xDD,false},{0x4E,true}}},
        {"PYU", {{0x55,false},{0xDD,false},{0x4D,true}}},
        {"PYO", {{0x55,false},{0xDD,false},{0xBC,true}}},
        {"FA", {{0x49,false},{0x31,true}}},
        {"FI", {{0x49,false},{0x32,true}}},
        {"FE", {{0x49,false},{0x34,true}}},
        {"FO", {{0x49,false},{0x35,true}}},
        {"WI", {{0x33,false},{0x32,true}}},
        {"WE", {{0x33,false},{0x34,true}}},
        {"XA", {{0x31,true}}},
        {"XI", {{0x32,true}}},
        {"XU", {{0x33,true}}},
        {"XE", {{0x34,true}}},
        {"XO", {{0x35,true}}},
        {"LA", {{0x31,true}}},
        {"LI", {{0x32,true}}},
        {"LU", {{0x33,true}}},
        {"LE", {{0x34,true}}},
        {"LO", {{0x35,true}}},
        {"XTSU", {{0x43,true}}},
        {"LTSU", {{0x43,true}}},
        {"XTU", {{0x43,true}}},
        {"LTU", {{0x43,true}}},
        {"XYA", {{0x4E,true}}},
        {"XYU", {{0x4D,true}}},
        {"XYO", {{0xBC,true}}},
        {"LYA", {{0x4E,true}}},
        {"LYU", {{0x4D,true}}},
        {"LYO", {{0xBC,true}}}
    };
    return tbl;
}

static bool translate_jis_kana_to_x1b(int vk, bool is_shift, KanaStroke& out) {
    static const std::map<std::pair<int, bool>, KanaStroke> tbl = {
        {{0x30, false}, {0xBE, false}},
        {{0x31, false}, {0x38, false}},
        {{0x32, false}, {0x49, false}},
        {{0x33, false}, {0x31, false}},
        {{0x34, false}, {0x33, false}},
        {{0x35, false}, {0x34, false}},
        {{0x36, false}, {0x35, false}},
        {{0x37, false}, {0x4E, false}},
        {{0x38, false}, {0x4D, false}},
        {{0x39, false}, {0xBC, false}},
        {{0x41, false}, {0x58, false}},
        {{0x42, false}, {0x54, false}},
        {{0x43, false}, {0x47, false}},
        {{0x44, false}, {0x53, false}},
        {{0x45, false}, {0x32, false}},
        {{0x46, false}, {0x59, false}},
        {{0x47, false}, {0x57, false}},
        {{0x48, false}, {0x45, false}},
        {{0x49, false}, {0x37, false}},
        {{0x4A, false}, {0x48, false}},
        {{0x4B, false}, {0x30, false}},
        {{0x4C, false}, {0xDE, false}},
        {{0x4D, false}, {0xBB, false}},
        {{0x4E, false}, {0x4A, false}},
        {{0x4F, false}, {0xBD, false}},
        {{0x50, false}, {0x46, false}},
        {{0x51, false}, {0x5A, false}},
        {{0x52, false}, {0x44, false}},
        {{0x53, false}, {0x42, false}},
        {{0x54, false}, {0x51, false}},
        {{0x55, false}, {0x36, false}},
        {{0x56, false}, {0x55, false}},
        {{0x57, false}, {0x56, false}},
        {{0x58, false}, {0x41, false}},
        {{0x59, false}, {0xE2, false}},
        {{0x5A, false}, {0x43, false}},
        {{0x6C, false}, {0x39, false}},
        {{0x6F, false}, {0x4C, false}},
        {{0xBA, false}, {0x52, false}},
        {{0xBB, false}, {0xC0, false}},
        {{0xBC, false}, {0x39, false}},
        {{0xBD, false}, {0x50, false}},
        {{0xBE, false}, {0xDC, false}},
        {{0xBF, false}, {0x4C, false}},
        {{0xC0, false}, {0xBA, false}},
        {{0xDB, false}, {0xDD, false}},
        {{0xDC, false}, {0xBA, true}},
        {{0xDD, false}, {0x4B, false}},
        {{0xDE, false}, {0x4F, false}},
        {{0xE2, false}, {0xDB, false}},
        {{0x30, true}, {0xBF, false}},
        {{0x31, true}, {0x38, false}},
        {{0x32, true}, {0x49, false}},
        {{0x33, true}, {0x31, true}},
        {{0x34, true}, {0x33, true}},
        {{0x35, true}, {0x34, true}},
        {{0x36, true}, {0x35, true}},
        {{0x37, true}, {0x4E, true}},
        {{0x38, true}, {0x4D, true}},
        {{0x39, true}, {0xBC, true}},
        {{0x41, true}, {0x58, false}},
        {{0x42, true}, {0x54, false}},
        {{0x43, true}, {0x47, false}},
        {{0x44, true}, {0x53, false}},
        {{0x45, true}, {0x32, true}},
        {{0x46, true}, {0x59, false}},
        {{0x47, true}, {0x57, false}},
        {{0x48, true}, {0x45, false}},
        {{0x49, true}, {0x37, false}},
        {{0x4A, true}, {0x48, false}},
        {{0x4B, true}, {0x30, false}},
        {{0x4C, true}, {0xDE, false}},
        {{0x4D, true}, {0xBB, false}},
        {{0x4E, true}, {0x4A, false}},
        {{0x4F, true}, {0xBD, false}},
        {{0x50, true}, {0x46, false}},
        {{0x51, true}, {0x5A, false}},
        {{0x52, true}, {0x44, false}},
        {{0x53, true}, {0x42, false}},
        {{0x54, true}, {0x51, false}},
        {{0x55, true}, {0x36, false}},
        {{0x56, true}, {0x55, false}},
        {{0x57, true}, {0x56, false}},
        {{0x58, true}, {0x41, false}},
        {{0x59, true}, {0xE2, false}},
        {{0x5A, true}, {0x43, true}},
        {{0x6C, true}, {0x6C, true}},
        {{0x6F, true}, {0x6F, true}},
        {{0xBA, true}, {0x52, false}},
        {{0xBB, true}, {0xC0, false}},
        {{0xBC, true}, {0x6C, true}},
        {{0xBD, true}, {0x50, false}},
        {{0xBE, true}, {0xBF, true}},
        {{0xBF, true}, {0x6F, true}},
        {{0xC0, true}, {0xBA, false}},
        {{0xDB, true}, {0xDB, true}},
        {{0xDC, true}, {0xBA, true}},
        {{0xDD, true}, {0xDD, true}},
        {{0xDE, true}, {0x4F, false}},
        {{0xE2, true}, {0xDB, false}}
    };
    auto it = tbl.find({vk, is_shift});
    if (it != tbl.end()) {
        out = it->second;
        return true;
    }
    return false;
}

static bool process_romaji_key(EMU* emu, int vk) {
    if (vk == 0xBD) { // '-' 長音
        g_romaji_buf.clear();
        send_vk_tap(emu, 0xBA, true);
        return true;
    }
    if (vk < 'A' || vk > 'Z') {
        if (vk == 0x08 && !g_romaji_buf.empty()) { g_romaji_buf.pop_back(); return true; }
        g_romaji_buf.clear();
        return false;
    }
    char ch = (char)vk;
    const auto& tbl = get_romaji_table();
    // 子音重ね (例: KK -> ッ + K)
    if (g_romaji_buf.size() == 1 && g_romaji_buf[0] == ch && ch != 'N' && ch != 'A' && ch != 'I' && ch != 'U' && ch != 'E' && ch != 'O') {
        send_vk_tap(emu, 0x43, true); // ッ
        return true;
    }
    // 撥音 N + 子音 (例: NK -> ン + K)
    if (g_romaji_buf == "N" && ch != 'A' && ch != 'I' && ch != 'U' && ch != 'E' && ch != 'O' && ch != 'Y' && ch != 'N') {
        send_vk_tap(emu, 0xE2, false); // ン
        g_romaji_buf.clear();
    }
    g_romaji_buf.push_back(ch);
    auto it = tbl.find(g_romaji_buf);
    if (it != tbl.end()) {
        for (const auto& st : it->second) send_vk_tap(emu, st.vk, st.shift);
        g_romaji_buf.clear();
        return true;
    }
    // 前方一致がなければバッファリセットして単体再評価
    bool prefix_ok = false;
    for (const auto& kv : tbl) {
        if (kv.first.rfind(g_romaji_buf, 0) == 0) { prefix_ok = true; break; }
    }
    if (!prefix_ok) {
        g_romaji_buf.clear();
        g_romaji_buf.push_back(ch);
        auto it2 = tbl.find(g_romaji_buf);
        if (it2 != tbl.end()) {
            for (const auto& st : it2->second) send_vk_tap(emu, st.vk, st.shift);
            g_romaji_buf.clear();
        }
    }
    return true;
}

static void focus_sdl_window(SDL_Window* window) {
    SDL_RaiseWindow(window);
    SDL_SetModState(KMOD_NONE);
    char cmd[256];
    snprintf(cmd, sizeof(cmd), "osascript -e 'tell application \"System Events\" to set frontmost of the first process whose unix id is %d to true' >/dev/null 2>&1 &", (int)getpid());
    system(cmd);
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
    const _TCHAR* ini_path = create_local_path(_T("%s.ini"), _T(CONFIG_NAME));
    printf("[Config] INI path: %s\n", ini_path);
    load_config(ini_path);
    save_config(ini_path);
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
                SDL_Scancode sc = ev.key.keysym.scancode;
                SDL_Keycode sym = ev.key.keysym.sym;
                const Uint8* ks = SDL_GetKeyboardState(NULL);
                bool is_cmd = ks[SDL_SCANCODE_LGUI] || ks[SDL_SCANCODE_RGUI] || ((ev.key.keysym.mod & KMOD_GUI) != 0);
                bool is_shift = ks[SDL_SCANCODE_LSHIFT] || ks[SDL_SCANCODE_RSHIFT] || ((ev.key.keysym.mod & KMOD_SHIFT) != 0);

                if (sc == SDL_SCANCODE_LGUI || sc == SDL_SCANCODE_RGUI) continue;

                if (is_cmd) {
                    if (sc == SDL_SCANCODE_Q) { running = false; }
                    else if (sc == SDL_SCANCODE_R || sc == SDL_SCANCODE_ESCAPE) {
                        if (is_shift) {
                            printf("[CMD] Special Reset\n");
                            emu->special_reset();
                        } else {
                            printf("[CMD] Cold Reset\n");
                            emu->reset();
                            emu->special_reset();
                        }
                    }
                    else if (sc == SDL_SCANCODE_M && is_shift) {
#ifdef USE_MONITOR_TYPE
                        config.monitor_type = (config.monitor_type + 1) % USE_MONITOR_TYPE; emu->update_config();
#endif
                        emu->special_reset();
                    }
#ifdef USE_FLOPPY_DISK
                    else if (sc == SDL_SCANCODE_1) {
                        if (is_shift) { emu->close_floppy_disk(0); fd_name[0].clear(); printf("[CMD] FD1 Ejected\n"); }
                        else { std::string p = open_mac_file_dialog("FD1"); focus_sdl_window(window); if (!p.empty()) { emu->open_floppy_disk(0, p.c_str(), 0); fd_name[0] = base_name(p); } }
                    }
                    else if (sc == SDL_SCANCODE_2) {
                        if (is_shift) { emu->close_floppy_disk(1); fd_name[1].clear(); printf("[CMD] FD2 Ejected\n"); }
                        else { std::string p = open_mac_file_dialog("FD2"); focus_sdl_window(window); if (!p.empty()) { emu->open_floppy_disk(1, p.c_str(), 0); fd_name[1] = base_name(p); } }
                    }
#endif
#ifdef USE_HARD_DISK
                    else if (sc == SDL_SCANCODE_3) {
                        if (is_shift) { emu->close_hard_disk(0); hdd_name.clear(); printf("[CMD] HDD Ejected\n"); }
                        else { std::string p = open_mac_file_dialog("HDD"); focus_sdl_window(window); if (!p.empty()) { emu->open_hard_disk(0, p.c_str()); hdd_name = base_name(p); } }
                    }
#endif
#ifdef USE_COMPACT_DISC
                    else if (sc == SDL_SCANCODE_4) {
                        if (is_shift) { emu->close_compact_disc(0); cd_name.clear(); printf("[CMD] CD Ejected\n"); }
                        else { std::string p = open_mac_file_dialog("CD"); focus_sdl_window(window); if (!p.empty()) { emu->open_compact_disc(0, p.c_str()); cd_name = base_name(p); } }
                    }
#endif
#ifdef USE_TAPE
                    else if (sc == SDL_SCANCODE_5) {
                        if (is_shift) { emu->close_tape(0); tape_name.clear(); printf("[CMD] TAPE Ejected\n"); }
                        else { std::string p = open_mac_file_dialog("TAPE"); focus_sdl_window(window); if (!p.empty()) { emu->play_tape(0, p.c_str()); tape_name = base_name(p); } }
                    }
#endif
#ifdef USE_CART
                    else if (sc == SDL_SCANCODE_6) {
                        if (is_shift) { emu->close_cart(0); cart_name.clear(); printf("[CMD] CART Ejected\n"); }
                        else { std::string p = open_mac_file_dialog("CART"); focus_sdl_window(window); if (!p.empty()) { emu->open_cart(0, p.c_str()); cart_name = base_name(p); } }
                    }
#endif
                    continue;
                }
                bool ext = false, rep = (ev.key.repeat != 0);
                int vk = (sc == SDL_SCANCODE_LANG1) ? 0x15 : sdl_to_vk(sym, &ext);
                if (vk != 0) {
                    
                    if (vk == 0x15) {
                        if (rep) continue;
                        if (is_shift) {
                            g_romaji_mode = !g_romaji_mode;
                            g_romaji_buf.clear();
                            if (g_romaji_mode && !g_kana_locked) {
                                g_kana_locked = true;
                                g_key_queue.push_back({0x15, false, 2});
                            }
                            printf("[ROMAJI-KANA] %s\n", g_romaji_mode ? "ON (Shift+Kana)" : "OFF");
                        } else {
                            g_kana_locked = !g_kana_locked;
                            if (!g_kana_locked) { g_romaji_mode = false; g_romaji_buf.clear(); }
                            printf("[KANA] %s (0x15)\n", g_kana_locked ? "ON" : "OFF");
                            g_key_queue.push_back({0x15, false, 2});
                        }
                        continue;
                    }
                    if (g_romaji_mode && !is_cmd) {
                        if (!rep && process_romaji_key(emu, vk)) continue;
                    } else if (g_kana_locked && !is_cmd) {
                        KanaStroke ks_out;
                        if (translate_jis_kana_to_x1b(vk, is_shift, ks_out)) {
                            if (!rep) send_vk_tap(emu, ks_out.vk, ks_out.shift);
                            continue;
                        }
                    }
                    printf("[KEY_DOWN] sym=%d vk=0x%02X\n", sym, vk);
                    emu->key_down(vk, ext, rep);
                }
            }
            if (ev.type == SDL_KEYUP) {
                if (g_romaji_mode) {
                    SDL_Keycode usym = ev.key.keysym.sym;
                    if ((usym >= 'a' && usym <= 'z') || usym == SDLK_MINUS) continue;
                } else if (g_kana_locked) {
                    bool dummy_ext = false;
                    int uvk = sdl_to_vk(ev.key.keysym.sym, &dummy_ext);
                    KanaStroke dummy_ks;
                    if (uvk && (translate_jis_kana_to_x1b(uvk, false, dummy_ks) || translate_jis_kana_to_x1b(uvk, true, dummy_ks))) continue;
                }
                if (ev.key.keysym.scancode == SDL_SCANCODE_LANG1 || ev.key.keysym.sym == SDLK_F12 || ev.key.keysym.sym == SDLK_RALT) continue;
                bool ext = false, rep = (ev.key.repeat != 0);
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
            if (g_romaji_mode) {
                st += g_romaji_buf.empty() ? " | [ローマ字カナ]" : (" | [ローマ字カナ:" + g_romaji_buf + "]");
            } else if (g_kana_locked) {
                st += " | [カナ]";
            } else {
                st += " | [ABC]";
            }
            SDL_SetWindowTitle(window, st.c_str());
        }
        uint64_t frame_start = SDL_GetPerformanceCounter();
        static int active_vk = 0;
        static bool active_shift = false;
        static int active_rem = 0;
        if (active_rem > 0) {
            if (--active_rem == 0 && active_vk != 0) {
                emu->key_up(active_vk, false);
                if (active_shift) emu->key_up(0x10, false);
                active_vk = 0;
            }
        } else if (!g_key_queue.empty()) {
            QueuedKey qk = g_key_queue.front();
            g_key_queue.pop_front();
            active_vk = qk.vk;
            active_shift = qk.shift;
            active_rem = qk.hold_frames;
            if (active_shift) emu->key_down(0x10, false, false);
            emu->key_down(active_vk, false, false);
        }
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
    save_config(create_local_path(_T("%s.ini"), _T(CONFIG_NAME)));
    delete emu; if (texture) SDL_DestroyTexture(texture);
    SDL_DestroyRenderer(renderer); SDL_DestroyWindow(window); SDL_Quit();
    return 0;
}
