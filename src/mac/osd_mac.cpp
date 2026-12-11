#include "Android/osd.h"
#include "emu.h"
#include <SDL.h>

static SDL_AudioDeviceID g_audio_dev = 0;

void OSD::initialize(int rate, int samples) {
    sound_rate = rate;
    sound_samples = samples;
    set_vm_screen_size(SCREEN_WIDTH, SCREEN_HEIGHT, WINDOW_WIDTH, WINDOW_HEIGHT, WINDOW_WIDTH_ASPECT, WINDOW_HEIGHT_ASPECT);

    SDL_AudioSpec want, have;
    SDL_zero(want);
    want.freq = rate;
    want.format = AUDIO_S16SYS;
    want.channels = 2;
    want.samples = 1024;
    g_audio_dev = SDL_OpenAudioDevice(NULL, 0, &want, &have, 0);
    if (g_audio_dev != 0) {
        sound_available = true;
        SDL_PauseAudioDevice(g_audio_dev, 0);
    }
}

void OSD::release() {
    if (g_audio_dev != 0) {
        SDL_CloseAudioDevice(g_audio_dev);
        g_audio_dev = 0;
    }
    if (vm_screen_buffer.lpBmp) {
        free(vm_screen_buffer.lpBmp);
        vm_screen_buffer.lpBmp = NULL;
    }
}

void OSD::set_vm_screen_size(int screen_width, int screen_height, int window_width, int window_height, int window_width_aspect, int window_height_aspect) {
    vm_screen_width = screen_width;
    vm_screen_height = screen_height;
    vm_window_width = window_width;
    vm_window_height = window_height;
    vm_window_width_aspect = window_width_aspect;
    vm_window_height_aspect = window_height_aspect;

    if (vm_screen_buffer.width != screen_width || vm_screen_buffer.height != screen_height || !vm_screen_buffer.lpBmp) {
        if (vm_screen_buffer.lpBmp) free(vm_screen_buffer.lpBmp);
        vm_screen_buffer.width = screen_width;
        vm_screen_buffer.height = screen_height;
        vm_screen_buffer.lpBmp = (scrntype_t*)calloc(screen_width * screen_height, sizeof(scrntype_t));
    }
}

scrntype_t* OSD::get_vm_screen_buffer(int y) {
    if (!vm_screen_buffer.lpBmp || y < 0 || y >= vm_screen_buffer.height) return NULL;
    return vm_screen_buffer.get_buffer(y);
}

int OSD::draw_screen() {
    if (vm) vm->draw_screen();
    return 1;
}

void OSD::update_input() {
    if (lost_focus) {
        memset(key_status, 0, sizeof(key_status));
        lost_focus = false;
    }
    for (int i = 0; i < 256; i++) {
        if (key_status[i] & 0x80) {
            key_status[i] = KEY_KEEP_FRAMES | 0x80;
        } else if (key_status[i] > 0) {
            key_status[i]--;
        }
    }
}

void OSD::update_sound(int* extra_frames) {
    *extra_frames = 0;
    if (!vm || !sound_available || g_audio_dev == 0) return;
    uint32_t packet_bytes = sound_samples * 2 * sizeof(int16_t);
    // 再生キューが2パケット分未満になった時だけ vm->create_sound() を駆動する
    if (SDL_GetQueuedAudioSize(g_audio_dev) < packet_bytes * 2) {
        int16_t* sound_buffer = (int16_t*)vm->create_sound(extra_frames);
        if (sound_buffer && !sound_muted) {
            SDL_QueueAudio(g_audio_dev, sound_buffer, packet_bytes);
        }
    }
}
