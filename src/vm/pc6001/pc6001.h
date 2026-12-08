#ifndef _PC6001_H_
#define _PC6001_H_

#if defined(_PC6001)
#define DEVICE_NAME		"PC-6001"
#define CONFIG_NAME		"pc6001"
#elif defined(_PC6001MK2)
#define DEVICE_NAME		"PC-6001mkII"
#define CONFIG_NAME		"pc6001mk2"
#elif defined(_PC6001MK2SR)
#define DEVICE_NAME		"PC-6001mkIISR"
#define CONFIG_NAME		"pc6001mk2sr"
#elif defined(_PC6601)
#define DEVICE_NAME		"PC-6601"
#define CONFIG_NAME		"pc6601"
#elif defined(_PC6601SR)
#define DEVICE_NAME		"PC-6601SR"
#define CONFIG_NAME		"pc6601sr"
#endif

// device informations for virtual machine
#define FRAMES_PER_SEC		60
#define LINES_PER_FRAME		262
#define CPU_CLOCKS		3993600
#define SCREEN_WIDTH		640
#define SCREEN_HEIGHT		400
#define WINDOW_HEIGHT_ASPECT	480
#define MAX_DRIVE		2
#define HAS_AY_3_8910
#define SUPPORT_MEDIA_TYPE_1DD

// device informations for win32
#define USE_CART		1
#define USE_TAPE		1
#define USE_FLOPPY_DISK		2
#define USE_AUTO_KEY		6
#define USE_AUTO_KEY_RELEASE	10
#define USE_AUTO_KEY_CAPS
#define USE_SOUND_VOLUME	4
#define USE_JOYSTICK
#define USE_DEBUGGER
#define USE_STATE
#if defined(_PC6001)
#define USE_DIPSWITCH
#endif


#include "../../common.h"
#include "../../fileio.h"
#include "../vm_template.h"

class EMU;
class VM6;
class CFG6;

class VM : public VM_TEMPLATE
{
protected:
	std::shared_ptr<VM6> p6vm;
	std::shared_ptr<CFG6> p6cfg;
	int sound_rate;
	int sound_samples;
	uint8_t prev_key_status[256];
	uint32_t prev_joy_status[2];

	void sync_input();

public:
	VM(EMU* parent_emu);
	~VM();

	// drive virtual machine
	void reset();
	void run();
	double get_frame_rate();

	void key_down(int code, bool repeat) override;
	void key_up(int code) override;

	// debugger
	DEVICE* get_cpu(int index) { return nullptr; }

	// draw screen
	void draw_screen();

	// sound generation
	void initialize_sound(int rate, int samples);
	uint16_t* create_sound(int* extra_frames);
	int get_sound_buffer_ptr();
	void set_sound_device_volume(int ch, int decibel_l, int decibel_r);

	// user interface
	void open_cart(int drv, const _TCHAR* file_path);
	void close_cart(int drv);
	bool is_cart_inserted(int drv);
	void play_tape(int drv, const _TCHAR* file_path);
	void rec_tape(int drv, const _TCHAR* file_path);
	void close_tape(int drv);
	bool is_tape_inserted(int drv);
	bool is_tape_playing(int drv);
	bool is_tape_recording(int drv);
	int get_tape_position(int drv);
	const _TCHAR* get_tape_message(int drv);
	void push_play(int drv);
	void push_stop(int drv);
	void push_fast_forward(int drv);
	void push_fast_rewind(int drv);
	void push_apss_forward(int drv) {}
	void push_apss_rewind(int drv) {}
	void open_floppy_disk(int drv, const _TCHAR* file_path, int bank);
	void close_floppy_disk(int drv);
	bool is_floppy_disk_inserted(int drv);
	void is_floppy_disk_protected(int drv, bool value);
	bool is_floppy_disk_protected(int drv);
	uint32_t is_floppy_disk_accessed();
	bool is_frame_skippable();

	void update_config();
	bool process_state(FILEIO* state_fio, bool loading);

	// devices
	DEVICE* get_device(int id) { return nullptr; }
};

#endif
