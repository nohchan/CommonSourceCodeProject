#include "pc6001.h"
#include "../../emu.h"
#include "../../config.h"

#include "osd.h"
#include "config.h"
#include "p6vm.h"
#include "vdg.h"
#include "psgfm.h"
#include "tape.h"
#include "disk.h"
#include "keyboard.h"
#include "memory.h"
#include "voice.h"
#include "graph.h"

extern void OSD_SetConfigPath(const std::string& path);

// CSCP仮想キーコード(VK_*)からPC6001VXのPCKEYsymへの簡易変換テーブル
static PCKEYsym cscp_vk_to_pckey(int vk)
{
	if (vk >= 'A' && vk <= 'Z') return (PCKEYsym)(KVC_a + (vk - 'A'));
	if (vk >= '0' && vk <= '9') return (PCKEYsym)(KVC_0 + (vk - '0'));
	switch (vk) {
	case 0x08: return KVC_BACKSPACE;
	case 0x09: return KVC_TAB;
	case 0x0D: return KVC_RETURN;
	case 0x10: return KVC_LSHIFT;
	case 0x11: return KVC_LCTRL;
	case 0x12: return KVC_LALT;
	case 0x1B: return KVC_ESCAPE;
	case 0x20: return KVC_SPACE;
	case 0x21: return KVC_PAGEUP;
	case 0x22: return KVC_PAGEDOWN;
	case 0x23: return KVC_END;
	case 0x24: return KVC_HOME;
	case 0x25: return KVC_LEFT;
	case 0x26: return KVC_UP;
	case 0x27: return KVC_RIGHT;
	case 0x28: return KVC_DOWN;
	case 0x2D: return KVC_INSERT;
	case 0x2E: return KVC_DELETE;
	case 0x70: return KVC_F1;
	case 0x71: return KVC_F2;
	case 0x72: return KVC_F3;
	case 0x73: return KVC_F4;
	case 0x74: return KVC_F5;
	case 0xBA: return KVC_COLON;
	case 0xBB: return KVC_SEMICOLON;
	case 0xBC: return KVC_COMMA;
	case 0xBD: return KVC_MINUS;
	case 0xBE: return KVC_PERIOD;
	case 0xBF: return KVC_SLASH;
	case 0xC0: return KVC_AT;
	case 0xDB: return KVC_LBRACKET;
	case 0xDC: return KVC_YEN;
	case 0xDD: return KVC_RBRACKET;
	case 0xDE: return KVC_CARET;
	case 0xE2: return KVC_UNDERSCORE;
	default:   return KVC_UNKNOWN;
	}
}

VM::VM(EMU* parent_emu) : VM_TEMPLATE(parent_emu)
{
	sound_rate = 44100;
	sound_samples = 735;
	memset(prev_key_status, 0, sizeof(prev_key_status));
	memset(prev_joy_status, 0, sizeof(prev_joy_status));

	// ROMディレクトリパスを設定
	const _TCHAR* app_path = get_application_path();
	std::string rom_dir = app_path ? app_path : "/storage/emulated/0/Download/emulator/pc6001mk2ROM/";
	OSD_SetConfigPath(rom_dir);
	OSD_Init();

	p6cfg = std::make_shared<CFG6>();
	p6cfg->Init();
	p6cfg->SetValue(CF_RomPath, rom_dir);
	p6cfg->SetValue(CF_TapePath, rom_dir);
	p6cfg->SetValue(CF_DiskPath, rom_dir);
	p6cfg->SetValue(CF_ExtRomPath, rom_dir);
	p6cfg->SetValue(CB_CheckCRC, false);
	p6cfg->SetValue(CB_TurboTAPE, false);
	p6cfg->SetValue(CB_BoostUp, false);
	p6cfg->SetValue(CV_SampleRate, sound_rate);

#if defined(_PC6001)
	p6cfg->SetValue(CV_Model, 60);
	p6cfg->SetValue(CV_FDDrive, 0);
	p6vm = std::make_shared<VM60>();
#elif defined(_PC6001MK2)
	p6cfg->SetValue(CV_Model, 62);
	p6cfg->SetValue(CV_FDDrive, 0);
	p6vm = std::make_shared<VM62>();
#elif defined(_PC6601)
	p6cfg->SetValue(CV_Model, 66);
	p6cfg->SetValue(CV_FDDrive, 1);
	p6vm = std::make_shared<VM66>();
#elif defined(_PC6001MK2SR)
	p6cfg->SetValue(CV_Model, 64);
	p6cfg->SetValue(CV_FDDrive, 0);
	p6vm = std::make_shared<VM64>();
#elif defined(_PC6601SR)
	p6cfg->SetValue(CV_Model, 68);
	p6cfg->SetValue(CV_FDDrive, 1);
	p6vm = std::make_shared<VM68>();
#else
	p6cfg->SetValue(CV_Model, 62);
	p6cfg->SetValue(CV_FDDrive, 0);
	p6vm = std::make_shared<VM62>();
#endif

	// カラーパレット初期化
	for (int i = 0; i < 256; i++) {
		COLOR24 c = p6cfg->GetColor(i);
		VSurface::SetColor(i, COL2DW(c));
	}

	p6vm->Init(p6cfg);
	p6vm->Reset();
}

VM::~VM()
{
	p6vm.reset();
	p6cfg.reset();
	OSD_Quit();
}

void VM::reset()
{
	if (p6vm) {
		p6vm->Reset();
	}
}

void VM::sync_input()
{
	if (!p6vm || !p6vm->key || !emu) return;

	// キーボード同期
	const uint8_t* key_buf = emu->get_key_buffer();
	if (key_buf) {
		bool shift = (key_buf[0x10] != 0);
		bool ctrl  = (key_buf[0x11] != 0);
		bool graph = (key_buf[0x12] != 0);
		for (int vk = 1; vk < 256; vk++) {
			uint8_t cur = key_buf[vk] ? 1 : 0;
			if (cur != prev_key_status[vk]) {
				prev_key_status[vk] = cur;
				PCKEYsym sym = cscp_vk_to_pckey(vk);
				if (sym != KVC_UNKNOWN) {
					p6vm->key->UpdateKey(sym, cur != 0, shift, ctrl, graph);
				}
			}
		}
	}

	// ジョイスティック同期 (Port 1 & 2)
	const uint32_t* joy_buf = emu->get_joy_buffer();
	if (joy_buf) {
		for (int port = 0; port < 2; port++) {
			uint32_t j = joy_buf[port];
			if (j != prev_joy_status[port]) {
				prev_joy_status[port] = j;
				BYTE dir = 0;
				if (j & 0x01) dir |= 0x01; // UP
				if (j & 0x02) dir |= 0x02; // DOWN
				if (j & 0x04) dir |= 0x04; // LEFT
				if (j & 0x08) dir |= 0x08; // RIGHT
				if (j & 0x10) dir |= 0x10; // TRIG A (Z)
				if (j & 0x20) dir |= 0x20; // TRIG B (X)
				p6vm->key->SetJoyState(port, dir);
			}
		}
	}
}

void VM::run()
{
	if (!p6vm) return;

	sync_input();

	// 1フレーム分のクロック実行 (約 3.9936MHz / 60fps = 66560 clocks)
	int target_clocks = p6vm->GetCPUClock() / FRAMES_PER_SEC;
	int executed = 0;
	while (executed < target_clocks) {
		int clk = p6vm->Emu();
		if (clk <= 0) clk = 4;
		p6vm->EventUpdate(clk);
		executed += clk;
	}
	p6vm->EventOnVSYNC();
}

double VM::get_frame_rate()
{
	return FRAMES_PER_SEC;
}

void VM::draw_screen()
{
	if (!p6vm || !p6vm->vdg || !emu) return;

	int src_w = p6vm->vdg->Width();
	int src_h = p6vm->vdg->Height();
	int pitch = p6vm->vdg->Pitch();
	const std::vector<BYTE>& pix = p6vm->vdg->GetPixels();

	if (pix.empty() || src_w <= 0 || src_h <= 0) return;

	for (int y = 0; y < SCREEN_HEIGHT; y++) {
		scrntype_t* dst = emu->get_screen_buffer(y);
		if (!dst) continue;

		int sy = (y * src_h) / SCREEN_HEIGHT;
		if (sy >= src_h) sy = src_h - 1;
		const BYTE* src_line = &pix[sy * pitch];

		for (int x = 0; x < SCREEN_WIDTH; x++) {
			int sx = (x * src_w) / SCREEN_WIDTH;
			if (sx >= src_w) sx = src_w - 1;
			DWORD col = VSurface::GetColor(src_line[sx]);
			// ARGB -> CSCP scrntype_t (RGBA / RGB)
			uint8_t r = (col >> 16) & 0xff;
			uint8_t g = (col >> 8) & 0xff;
			uint8_t b = col & 0xff;
			dst[x] = RGB_COLOR(r, g, b);
		}
	}
}

void VM::initialize_sound(int rate, int samples)
{
	sound_rate = rate;
	sound_samples = samples;
	if (p6vm && p6vm->psg) {
		int pclock = (p6vm->GetCPUClock() == CPUM_CLOCK66) ? PSG_CLOCK66 : PSG_CLOCK60;
		p6vm->psg->Init(pclock, rate);
	}
}

uint16_t* VM::create_sound(int* extra_frames)
{
	static std::vector<uint16_t> snd_buf;
	if (extra_frames) *extra_frames = 0;
	if (!p6vm || !p6vm->psg) return nullptr;

	snd_buf.resize(sound_samples * 2);
	p6vm->psg->SoundUpdate(sound_samples);
	for (int i = 0; i < sound_samples; i++) {
		int sample = (p6vm->psg->ReadySize() > 0) ? p6vm->psg->Get() : 0;
		if (sample > 32767) sample = 32767;
		if (sample < -32768) sample = -32768;
		uint16_t u16 = (uint16_t)(int16_t)sample;
		snd_buf[i * 2]     = u16;
		snd_buf[i * 2 + 1] = u16;
	}
	return snd_buf.data();
}

int VM::get_sound_buffer_ptr()
{
	return sound_samples;
}

void VM::set_sound_device_volume(int ch, int decibel_l, int decibel_r)
{
}

void VM::open_cart(int drv, const _TCHAR* file_path)
{
	if (p6vm && p6vm->mem && file_path) {
		p6vm->mem->MountExtRom(file_path);
	}
}

void VM::close_cart(int drv)
{
	if (p6vm && p6vm->mem) {
		p6vm->mem->UnmountExtRom();
	}
}

bool VM::is_cart_inserted(int drv)
{
	return (p6vm && p6vm->mem) ? p6vm->mem->IsMountExtRom() : false;
}

void VM::play_tape(int drv, const _TCHAR* file_path)
{
	if (p6vm && p6vm->cmtl && file_path) {
		p6vm->cmtl->Mount(file_path);
	}
}

void VM::rec_tape(int drv, const _TCHAR* file_path)
{
	if (p6vm && p6vm->cmts && file_path) {
		p6vm->cmts->Mount(file_path);
	}
}

void VM::close_tape(int drv)
{
	if (p6vm && p6vm->cmtl) p6vm->cmtl->Unmount();
	if (p6vm && p6vm->cmts) p6vm->cmts->Unmount();
}

bool VM::is_tape_inserted(int drv)
{
	return (p6vm && p6vm->cmtl) ? p6vm->cmtl->IsMount() : false;
}

bool VM::is_tape_playing(int drv)
{
	return (p6vm && p6vm->cmtl) ? p6vm->cmtl->IsMount() : false;
}

bool VM::is_tape_recording(int drv)
{
	return (p6vm && p6vm->cmts) ? p6vm->cmts->IsMount() : false;
}

int VM::get_tape_position(int drv)
{
	return 0;
}

const _TCHAR* VM::get_tape_message(int drv)
{
	return _T("");
}

void VM::push_play(int drv) {}
void VM::push_stop(int drv) {}
void VM::push_fast_forward(int drv) { if (p6vm && p6vm->cmtl) p6vm->cmtl->Forward(); }
void VM::push_fast_rewind(int drv) { if (p6vm && p6vm->cmtl) p6vm->cmtl->Rewind(); }

void VM::open_floppy_disk(int drv, const _TCHAR* file_path, int bank)
{
	if (p6vm && p6vm->disk && file_path) {
		// FDD未接続状態からディスク挿入時はドライブ有効化＆再接続
		if (p6cfg && p6cfg->GetValue(CV_FDDrive) == 0) {
			p6cfg->SetValue(CV_FDDrive, 1);
			p6vm->Init(p6cfg);
			p6vm->Reset();
		}
		p6vm->disk->Mount(drv, file_path);
	}
}

void VM::close_floppy_disk(int drv)
{
	if (p6vm && p6vm->disk) {
		p6vm->disk->Unmount(drv);
	}
}

bool VM::is_floppy_disk_inserted(int drv)
{
	return (p6vm && p6vm->disk) ? p6vm->disk->IsMount(drv) : false;
}

void VM::is_floppy_disk_protected(int drv, bool value) {}

bool VM::is_floppy_disk_protected(int drv)
{
	return (p6vm && p6vm->disk) ? p6vm->disk->IsProtect(drv) : false;
}

uint32_t VM::is_floppy_disk_accessed()
{
	return 0;
}

bool VM::is_frame_skippable()
{
	return true;
}

void VM::update_config() {}

bool VM::process_state(FILEIO* state_fio, bool loading)
{
	return true;
}
