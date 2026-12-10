#include "x68000.h"
#include "xm6/xm6_bridge.h"
#include "../../emu.h"
#include "../../config.h"
#include <vector>

static std::vector<int16_t> s_frame_snd;
static int s_frame_snd_samples = 0;

VM::VM(EMU* parent_emu) : VM_TEMPLATE(parent_emu)
{
	sound_rate = 44100;
	sound_samples = 735;
	s_sound_ptr = 0;
	cur_w = SCREEN_WIDTH;
	cur_h = SCREEN_HEIGHT;
	const _TCHAR* app_path = get_application_path();
	xm6 = xm6_create(app_path, sound_rate);
}

VM::~VM()
{
	if (xm6) {
		xm6_destroy(xm6);
		xm6 = nullptr;
	}
}

void VM::reset()
{
	if (xm6) xm6_reset(xm6);
}

void VM::run()
{
	if (!xm6) return;
	s_frame_snd.resize(2048 * 2);
	int got = 0;
	xm6_run_frame(xm6, sound_rate, s_frame_snd.data(), 2048, &got);
	s_frame_snd_samples = got;
}

double VM::get_frame_rate()
{
	return FRAMES_PER_SEC;
}

void VM::key_down(int code, bool repeat)
{
	if (!repeat && xm6) xm6_key_down(xm6, code);
}

void VM::key_up(int code)
{
	if (xm6) xm6_key_up(xm6, code);
}

void VM::draw_screen()
{
	if (!emu || !xm6) return;
	static std::vector<uint32_t> argb_buf(1024 * 1024, 0);
	int w = 768, h = 512;
	xm6_render_screen(xm6, argb_buf.data(), &w, &h);

	if (w != cur_w || h != cur_h) {
		cur_w = w;
		cur_h = h;
		emu->set_vm_screen_size(w, h, w, h, w, (int)(w * 3 / 4));
	}

	for (int y = 0; y < h; y++) {
		scrntype_t* dst = emu->get_screen_buffer(y);
		if (!dst) continue;
		const uint32_t* src = &argb_buf[y * w];
		for (int x = 0; x < w; x++) {
			uint32_t c = src[x];
			uint8_t r = (c >> 16) & 0xff;
			uint8_t g = (c >> 8) & 0xff;
			uint8_t b = c & 0xff;
			dst[x] = RGB_COLOR(r, g, b);
		}
	}
}

void VM::initialize_sound(int rate, int samples)
{
	sound_rate = (rate > 0) ? rate : 44100;
	sound_samples = (samples > 0) ? samples : 735;
}

uint16_t* VM::create_sound(int* extra_frames)
{
	static std::vector<uint16_t> out_ring;
	if (extra_frames) *extra_frames = 0;
	int n = (s_frame_snd_samples > 0) ? s_frame_snd_samples : sound_samples;
	if (n <= 0) return nullptr;
	out_ring.resize(n * 2);
	if (s_frame_snd_samples > 0) {
		memcpy(out_ring.data(), s_frame_snd.data(), n * 2 * sizeof(int16_t));
	} else {
		memset(out_ring.data(), 0, n * 2 * sizeof(uint16_t));
	}
	s_sound_ptr = (s_sound_ptr + n) % (n * 2);
	return out_ring.data();
}

int VM::get_sound_buffer_ptr()
{
	return s_sound_ptr;
}

void VM::set_sound_device_volume(int ch, int decibel_l, int decibel_r) {}

void VM::open_floppy_disk(int drv, const _TCHAR* file_path, int bank) { if (xm6) xm6_open_fdd(xm6, drv, file_path, bank); }
void VM::close_floppy_disk(int drv) { if (xm6) xm6_close_fdd(xm6, drv); }
bool VM::is_floppy_disk_inserted(int drv) { return xm6 ? xm6_is_fdd_inserted(xm6, drv) : false; }
void VM::is_floppy_disk_protected(int drv, bool value) { if (xm6) xm6_set_fdd_protect(xm6, drv, value); }
bool VM::is_floppy_disk_protected(int drv) { return xm6 ? xm6_is_fdd_protect(xm6, drv) : false; }
uint32_t VM::is_floppy_disk_accessed() { return xm6 ? xm6_get_fdd_access(xm6) : 0; }

void VM::open_hard_disk(int drv, const _TCHAR* file_path) { if (xm6) xm6_open_hdd(xm6, drv, file_path); }
void VM::close_hard_disk(int drv) { if (xm6) xm6_close_hdd(xm6, drv); }
bool VM::is_hard_disk_inserted(int drv) { return xm6 ? xm6_is_hdd_inserted(xm6, drv) : false; }
uint32_t VM::is_hard_disk_accessed() { return xm6 ? xm6_get_hdd_access(xm6) : 0; }

void VM::open_compact_disc(int drv, const _TCHAR* file_path) { if (xm6 && drv == 0) xm6_open_cd(xm6, file_path); }
void VM::close_compact_disc(int drv) { if (xm6 && drv == 0) xm6_close_cd(xm6); }
bool VM::is_compact_disc_inserted(int drv) { return (xm6 && drv == 0) ? xm6_is_cd_inserted(xm6) : false; }
uint32_t VM::is_compact_disc_accessed() { return 0; }

bool VM::is_frame_skippable() { return false; }
void VM::update_config() {}
bool VM::process_state(FILEIO* state_fio, bool loading) { return true; }
