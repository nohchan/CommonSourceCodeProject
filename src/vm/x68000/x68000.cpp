#include "x68000.h"
#include "../../emu.h"
#include "../../config.h"
#include <vector>
#include <chrono>
#include <thread>

VM::VM(EMU* parent_emu) : VM_TEMPLATE(parent_emu)
{
	sound_rate = 44100;
	sound_samples = 735;
	s_sound_ptr = 0;
}

VM::~VM()
{
}

void VM::reset()
{
}

void VM::run()
{
	using clock = std::chrono::steady_clock;
	static auto last_frame_end = clock::now();
	auto now = clock::now();
	auto elapsed = std::chrono::duration_cast<std::chrono::microseconds>(now - last_frame_end);
	const auto frame_period = std::chrono::microseconds(18000);
	if (elapsed < frame_period) {
		std::this_thread::sleep_for(frame_period - elapsed);
	}
	last_frame_end = clock::now();
}

double VM::get_frame_rate()
{
	return FRAMES_PER_SEC;
}

void VM::key_down(int code, bool repeat)
{
}

void VM::key_up(int code)
{
}

void VM::draw_screen()
{
	if (!emu) return;
	for (int y = 0; y < SCREEN_HEIGHT; y++) {
		scrntype_t* dst = emu->get_screen_buffer(y);
		if (!dst) continue;
		for (int x = 0; x < SCREEN_WIDTH; x++) {
			dst[x] = RGB_COLOR(0, 32, 64);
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
	static std::vector<uint16_t> snd_buf;
	if (extra_frames) *extra_frames = 0;
	if (sound_samples <= 0) return nullptr;
	snd_buf.assign(sound_samples * 2, 0);
	s_sound_ptr = (s_sound_ptr + sound_samples) % (sound_samples * 2);
	return snd_buf.data();
}

int VM::get_sound_buffer_ptr()
{
	return s_sound_ptr;
}

void VM::set_sound_device_volume(int ch, int decibel_l, int decibel_r)
{
}

void VM::open_floppy_disk(int drv, const _TCHAR* file_path, int bank) {}
void VM::close_floppy_disk(int drv) {}
bool VM::is_floppy_disk_inserted(int drv) { return false; }
void VM::is_floppy_disk_protected(int drv, bool value) {}
bool VM::is_floppy_disk_protected(int drv) { return false; }
uint32_t VM::is_floppy_disk_accessed() { return 0; }

void VM::open_hard_disk(int drv, const _TCHAR* file_path) {}
void VM::close_hard_disk(int drv) {}
bool VM::is_hard_disk_inserted(int drv) { return false; }
uint32_t VM::is_hard_disk_accessed() { return 0; }

void VM::open_compact_disc(int drv, const _TCHAR* file_path) {}
void VM::close_compact_disc(int drv) {}
bool VM::is_compact_disc_inserted(int drv) { return false; }
uint32_t VM::is_compact_disc_accessed() { return 0; }

bool VM::is_frame_skippable() { return false; }
void VM::update_config() {}
bool VM::process_state(FILEIO* state_fio, bool loading) { return true; }
