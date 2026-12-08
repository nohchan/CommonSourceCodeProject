#include "pc6001.h"
#include "../../emu.h"
#include "../../config.h"

#include "pc6001v.h"
#include "osd.h"
#include "config.h"
#include "p6vm.h"
#include "vdg.h"
#include "psgfm.h"
#include "tape.h"
#include "disk.h"
#include "keyboard.h"
#include "keydef.h"
#include "memory.h"
#include "voice.h"
#include "graph.h"
#include "schedule.h"
#include "error.h"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <fstream>
#include <thread>

static bool s_cart_inserted = false;
#if defined(_PC6001)
static bool s_ext_ram_enabled = false;
#endif
static bool s_tape_recording = false;

struct DskMountInfo {
	bool active = false;
	std::string orig_dsk_path;
	std::string temp_d88_path;
	int tracks = 35;
	int heads = 1;
};
static DskMountInfo s_dsk_info[2];

static bool is_dsk_extension(const std::string& path)
{
	if (path.size() < 4) return false;
	std::string ext = path.substr(path.size() - 4);
	for (char& c : ext) c = (char)std::tolower((unsigned char)c);
	return (ext == ".dsk");
}

static bool convert_dsk_to_d88(const std::string& dsk_path, const std::string& d88_path, int& out_tracks, int& out_heads)
{
	std::ifstream ifs(dsk_path, std::ios::binary | std::ios::ate);
	if (!ifs) return false;
	std::streamsize file_size = ifs.tellg();
	ifs.seekg(0, std::ios::beg);

	// ファイルサイズから1D/2Dおよびトラック数を自動判定
	if (file_size == 143360) {        // 35 tracks * 1 head * 16 sectors * 256 bytes (PC-6601標準 1D)
		out_tracks = 35; out_heads = 1;
	} else if (file_size == 163840) { // 40 tracks * 1 head * 16 sectors * 256 bytes (拡張 1D)
		out_tracks = 40; out_heads = 1;
	} else if (file_size == 327680) { // 40 tracks * 2 heads * 16 sectors * 256 bytes (2D)
		out_tracks = 40; out_heads = 2;
	} else if (file_size == 286720) { // 35 tracks * 2 heads * 16 sectors * 256 bytes (2D)
		out_tracks = 35; out_heads = 2;
	} else {
		return false; // PC-6601非対応のDSKサイズ
	}

	std::vector<uint8_t> dsk_data((size_t)file_size);
	if (!ifs.read(reinterpret_cast<char*>(dsk_data.data()), file_size)) return false;

	const int total_tracks = out_tracks * out_heads;
	const int sectors_per_track = 16;
	const int sector_size = 256;
	const uint32_t track_bytes = sectors_per_track * (16 + sector_size); // 16 * 272 = 4352 bytes
	const uint32_t header_size = 0x2B0; // 688 bytes
	const uint32_t d88_total_size = header_size + (uint32_t)total_tracks * track_bytes;

	std::vector<uint8_t> d88_data(d88_total_size, 0);

	// D88 ヘッダ構築 (0x000 - 0x2AF)
	const char* disk_name = "DSK_AUTO_CONV";
	memcpy(&d88_data[0x00], disk_name, strlen(disk_name));
	d88_data[0x1A] = 0x00; // Write protect: OFF
	d88_data[0x1B] = (out_heads == 1) ? 0x00 : 0x10; // 0x00: 1D, 0x10: 2D
	d88_data[0x1C] = (uint8_t)(d88_total_size & 0xFF);
	d88_data[0x1D] = (uint8_t)((d88_total_size >> 8) & 0xFF);
	d88_data[0x1E] = (uint8_t)((d88_total_size >> 16) & 0xFF);
	d88_data[0x1F] = (uint8_t)((d88_total_size >> 24) & 0xFF);

	// トラックオフセットテーブル (最大164トラック分、0x020〜)
	for (int t = 0; t < total_tracks; t++) {
		uint32_t offset = header_size + (uint32_t)t * track_bytes;
		size_t pos = 0x20 + t * 4;
		d88_data[pos + 0] = (uint8_t)(offset & 0xFF);
		d88_data[pos + 1] = (uint8_t)((offset >> 8) & 0xFF);
		d88_data[pos + 2] = (uint8_t)((offset >> 16) & 0xFF);
		d88_data[pos + 3] = (uint8_t)((offset >> 24) & 0xFF);
	}

	// 各トラック・各セクタのデータ格納
	size_t src_pos = 0;
	for (int t = 0; t < total_tracks; t++) {
		int cyl = (out_heads == 1) ? t : (t / 2);
		int head = (out_heads == 1) ? 0 : (t % 2);
		size_t dst_track_pos = header_size + (size_t)t * track_bytes;

		for (int s = 0; s < sectors_per_track; s++) {
			size_t sec_hdr = dst_track_pos + (size_t)s * (16 + sector_size);
			d88_data[sec_hdr + 0] = (uint8_t)cyl;               // C
			d88_data[sec_hdr + 1] = (uint8_t)head;              // H
			d88_data[sec_hdr + 2] = (uint8_t)(s + 1);           // R (1..16)
			d88_data[sec_hdr + 3] = 0x01;                       // N (1 = 256 bytes)
			d88_data[sec_hdr + 4] = (uint8_t)(sectors_per_track & 0xFF);
			d88_data[sec_hdr + 5] = 0x00;
			d88_data[sec_hdr + 6] = 0x00;                       // Density (0x00 = Double)
			d88_data[sec_hdr + 7] = 0x00;                       // Deleted flag
			d88_data[sec_hdr + 8] = 0x00;                       // Status (0x00 = Normal)
			d88_data[sec_hdr + 14] = (uint8_t)(sector_size & 0xFF);
			d88_data[sec_hdr + 15] = (uint8_t)((sector_size >> 8) & 0xFF);

			memcpy(&d88_data[sec_hdr + 16], &dsk_data[src_pos], sector_size);
			src_pos += sector_size;
		}
	}

	std::ofstream ofs(d88_path, std::ios::binary | std::ios::trunc);
	if (!ofs) return false;
	ofs.write(reinterpret_cast<const char*>(d88_data.data()), d88_data.size());
	return ofs.good();
}

static void sync_d88_back_to_dsk(const DskMountInfo& info)
{
	if (!info.active || info.orig_dsk_path.empty() || info.temp_d88_path.empty()) return;

	std::ifstream ifs(info.temp_d88_path, std::ios::binary | std::ios::ate);
	if (!ifs) return;
	std::streamsize d88_size = ifs.tellg();
	ifs.seekg(0, std::ios::beg);

	const int total_tracks = info.tracks * info.heads;
	const int sectors_per_track = 16;
	const int sector_size = 256;
	const uint32_t track_bytes = sectors_per_track * (16 + sector_size);
	const uint32_t header_size = 0x2B0;
	const uint32_t expected_size = header_size + (uint32_t)total_tracks * track_bytes;

	if (d88_size < (std::streamsize)expected_size) return;

	std::vector<uint8_t> d88_data((size_t)d88_size);
	if (!ifs.read(reinterpret_cast<char*>(d88_data.data()), d88_size)) return;

	std::vector<uint8_t> dsk_data((size_t)total_tracks * sectors_per_track * sector_size);
	size_t dst_pos = 0;

	for (int t = 0; t < total_tracks; t++) {
		size_t src_track_pos = header_size + (size_t)t * track_bytes;
		for (int s = 0; s < sectors_per_track; s++) {
			size_t sec_hdr = src_track_pos + (size_t)s * (16 + sector_size);
			memcpy(&dsk_data[dst_pos], &d88_data[sec_hdr + 16], sector_size);
			dst_pos += sector_size;
		}
	}

	std::ofstream ofs(info.orig_dsk_path, std::ios::binary | std::ios::trunc);
	if (ofs) {
		ofs.write(reinterpret_cast<const char*>(dsk_data.data()), dsk_data.size());
	}
}

static bool s_need_reset = false;
static int  s_tape_progress = 0;
static int  s_sound_ptr = 0;
static int  s_key_hold_frames[256] = {0};
static bool s_key_pending_up[256] = {false};

extern void OSD_SetConfigPath(const std::string& path);

// CSCP仮想キーコード(VK_*)からPC6001VXのP6KEYsymへの直接変換
static P6KEYsym cscp_vk_to_p6key(int vk)
{
	if (vk >= 'A' && vk <= 'Z') return (P6KEYsym)(KP6_A + (vk - 'A'));
	if (vk >= '1' && vk <= '9') return (P6KEYsym)(KP6_1 + (vk - '1'));
	if (vk == '0') return KP6_0;

	switch (vk) {
	case 0x08: return KP6_DEL;        // BackSpace -> DEL
	case 0x09: return KP6_TAB;
	case 0x0D: return KP6_RETURN;
	case 0x10: return KP6_SHIFT;
	case 0x11: return KP6_CTRL;
	case 0x12: return KP6_GRAPH;
	case 0x13: return KP6_STOP;
	case 0x14: return KP6_CAPS;
	case 0x1B: return KP6_ESC;
	case 0x20: return KP6_SPACE;
	case 0x21: return KP6_PAGE;
	case 0x22: return KP6_MODE;
	case 0x24: return KP6_HOME;
	case 0x25: return KP6_LEFT;
	case 0x26: return KP6_UP;
	case 0x27: return KP6_RIGHT;
	case 0x28: return KP6_DOWN;
	case 0x2D: return KP6_INS;
	case 0x2E: return KP6_DEL;
	case 0x70: return KP6_F1;
	case 0x71: return KP6_F2;
	case 0x72: return KP6_F3;
	case 0x73: return KP6_F4;
	case 0x74: return KP6_F5;
	case 0xBA: return KP6_COLON;
	case 0xBB: return KP6_SEMICOLON;
	case 0xBC: return KP6_COMMA;
	case 0xBD: return KP6_MINUS;
	case 0xBE: return KP6_PERIOD;
	case 0xBF: return KP6_SLASH;
	case 0xC0: return KP6_AT;
	case 0xDB: return KP6_LBRACKET;
	case 0xDC: return KP6_YEN;
	case 0xDD: return KP6_RBRACKET;
	case 0xDE: return KP6_CARET;
	case 0xE2: return KP6_UNDERSCORE;
	default:   return KP6_UNKNOWN;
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
	if (!rom_dir.empty() && rom_dir.back() != '/') rom_dir += '/';

	OSD_SetConfigPath(rom_dir);
	OSD_Init();

	p6cfg = std::make_shared<CFG6>();
	p6cfg->Init();
	p6cfg->SetValue(CF_RomPath, rom_dir);
	p6cfg->SetValue(CF_TapePath, rom_dir);
	p6cfg->SetValue(CF_DiskPath, rom_dir);
	p6cfg->SetValue(CF_ExtRomPath, rom_dir);
	p6cfg->SetValue(CB_CheckCRC, false);
	p6cfg->SetValue(CB_TurboTAPE, true);
	p6cfg->SetValue(CB_BoostUp, true);
	p6cfg->SetValue(CV_SampleRate, sound_rate);
	p6cfg->SetValue(CV_MasterVol, 100);
	p6cfg->SetValue(CV_PsgVolume, 100);
	p6cfg->SetValue(CV_VoiceVolume, 100);
	p6cfg->SetValue(CV_TapeVolume, 50);
#if defined(_PC6001)
	s_ext_ram_enabled = ((config.dipswitch & 1) != 0);
	if (s_ext_ram_enabled) {
		p6cfg->SetValue(CV_ExCartridge, EXC6006);
	}
#endif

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

	if (p6vm->Init(p6cfg)) {
		// サウンドデバイスの初期サンプルレートとバッファを事前確保
		int pclock = (p6vm->GetCPUClock() > 4000000) ? 4055040 : 3993600;
		if (p6vm->psg) {
			p6vm->psg->Init(pclock, sound_rate);
			p6vm->psg->SetSampleRate(sound_rate, sound_samples * 4);
			p6vm->psg->SetVolume(100);
		}
		if (p6vm->cmtl) {
			p6vm->cmtl->SetSampleRate(sound_rate, sound_samples * 4);
			bool tape_snd = (config.sound_tape_signal || config.sound_tape_voice || config.sound_noise_cmt);
			p6vm->cmtl->SetVolume(tape_snd ? 50 : 0);
		}
		if (p6vm->voice) {
			p6vm->voice->SetSampleRate(sound_rate, sound_samples * 4);
			p6vm->voice->SetVolume(100);
		}
		p6vm->Reset();
	}
}

VM::~VM()
{
	for (int drv = 0; drv < 2; drv++) {
		close_floppy_disk(drv);
	}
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
		for (int vk = 1; vk < 256; vk++) {
			uint8_t cur = key_buf[vk] ? 1 : 0;
			if (cur != 0) {
				s_key_hold_frames[vk] = 3;
				s_key_pending_up[vk] = false;
			} else if (s_key_hold_frames[vk] > 0) {
				cur = 1;
			}

			if (cur != prev_key_status[vk]) {
				prev_key_status[vk] = cur;
				P6KEYsym sym = cscp_vk_to_p6key(vk);
				if (sym != KP6_UNKNOWN) {
					p6vm->key->UpdateMatrixP6Key(sym, cur != 0);
				}
			}
		}
	}

	// ジョイスティック同期 (PC6001VX仕様: 1=OFF, 0=ON)
	const uint32_t* joy_buf = emu->get_joy_buffer();
	BYTE joy_out[2] = { 0xff, 0xff };
	if (joy_buf) {
		for (int port = 0; port < 2; port++) {
			uint32_t j = joy_buf[port];
			if (j & 0x02) joy_out[port] &= ~0x01; // DOWN -> bit0
			if (j & 0x01) joy_out[port] &= ~0x02; // UP   -> bit1
			if (j & 0x04) joy_out[port] &= ~0x04; // LEFT -> bit2
			if (j & 0x08) joy_out[port] &= ~0x08; // RIGHT-> bit3
			if (j & 0x10) joy_out[port] &= ~0x10; // TRIG1-> bit4
			if (j & 0x20) joy_out[port] &= ~0x20; // TRIG2-> bit5
		}
	}
	p6vm->key->UpdateMatrixJoy(joy_out[0], joy_out[1]);

	// マトリクス変化をスキャンしてサブCPU(8049)へキー割込みを発行
	p6vm->key->ScanMatrix();
}

void VM::key_down(int code, bool repeat)
{
	if (!p6vm || !p6vm->key) return;
	if (code > 0 && code < 256) {
		prev_key_status[code] = 1;
		s_key_hold_frames[code] = 3;
		s_key_pending_up[code] = false;
	}
	P6KEYsym sym = cscp_vk_to_p6key(code);
	if (sym != KP6_UNKNOWN) {
		p6vm->key->UpdateMatrixP6Key(sym, true);
		p6vm->key->ScanMatrix();
	}
}

void VM::key_up(int code)
{
	if (!p6vm || !p6vm->key) return;
	if (code > 0 && code < 256) {
		if (s_key_hold_frames[code] > 0) {
			s_key_pending_up[code] = true;
			return;
		}
		prev_key_status[code] = 0;
	}
	P6KEYsym sym = cscp_vk_to_p6key(code);
	if (sym != KP6_UNKNOWN) {
		p6vm->key->UpdateMatrixP6Key(sym, false);
		p6vm->key->ScanMatrix();
	}
}

void VM::run()
{
	if (!p6vm || !p6vm->evsc) return;

	using clock = std::chrono::steady_clock;
	static auto last_frame_end = clock::now();

	// カートリッジ装着・取り外し直後の安全なリセット実行
	if (s_need_reset) {
		s_need_reset = false;
		memset(prev_key_status, 0, sizeof(prev_key_status));
		memset(prev_joy_status, 0, sizeof(prev_joy_status));
		memset(s_key_hold_frames, 0, sizeof(s_key_hold_frames));
		memset(s_key_pending_up, 0, sizeof(s_key_pending_up));
		p6vm->Reset();
		if (p6vm->key) {
			p6vm->key->UpdateMatrixJoy(0xff, 0xff);
			p6vm->key->ScanMatrix();
		}
		last_frame_end = clock::now();
	}

	// 1フレーム分のクロックを4分割して実行し、キー入力ポーリングの応答性を高める
	int cpu_clock = p6vm->GetCPUClock();
	int target_clocks = cpu_clock / FRAMES_PER_SEC;
	int step_clocks = target_clocks / 4;
	int executed = 0;
	int slice = 0;

	sync_input();
	while (!p6vm->evsc->IsVSYNC() && executed < target_clocks * 2) {
		int clk = p6vm->Emu();
		if (clk <= 0) clk = 1;
		p6vm->EventUpdate(clk);
		executed += clk;
		if (slice < 3 && executed >= step_clocks * (slice + 1)) {
			slice++;
			sync_input();
		}
	}
	p6vm->evsc->ReVSYNC();

	// 毎フレーム(1/60秒ごと)にPSG・CMT・音声合成を同期更新する
	if (p6vm->psg) {
		int size = p6vm->psg->SoundUpdate(0);
		if (size > 0) {
			if (p6vm->cmtl) {
				p6vm->cmtl->SoundUpdate(size);
			}
			if (p6vm->voice) {
				p6vm->voice->SoundUpdate(size);
			}
		}
	}

	// キーの最小保持フレーム数をカウントダウンし、期限が来たら離す
	for (int vk = 1; vk < 256; vk++) {
		if (s_key_hold_frames[vk] > 0) {
			s_key_hold_frames[vk]--;
			if (s_key_hold_frames[vk] == 0 && s_key_pending_up[vk]) {
				s_key_pending_up[vk] = false;
				prev_key_status[vk] = 0;
				P6KEYsym sym = cscp_vk_to_p6key(vk);
				if (sym != KP6_UNKNOWN && p6vm->key) {
					p6vm->key->UpdateMatrixP6Key(sym, false);
					p6vm->key->ScanMatrix();
				}
			}
		}
	}

	if (p6vm->cmtl && p6vm->cmtl->IsMount()) {
		DWORD total = p6vm->cmtl->GetBetaSize();
		int count = p6vm->cmtl->GetCount();
		if (total > 0) {
			int pct = (int)((int64_t)count * 100 / (int64_t)total);
			s_tape_progress = std::max(0, std::min(99, pct));
		} else {
			s_tape_progress = 0;
		}
	} else {
		s_tape_progress = 0;
	}

	// 前回フレーム完了時刻(描画時間込み)から 16,200us になるよう待機し、main.cpp側の描画スキップを防ぐ
	auto now = clock::now();
	auto elapsed = std::chrono::duration_cast<std::chrono::microseconds>(now - last_frame_end);
	const auto frame_period = std::chrono::microseconds(16200);
	if (elapsed < frame_period) {
		std::this_thread::sleep_for(frame_period - elapsed);
	}
	last_frame_end = clock::now();
}

double VM::get_frame_rate()
{
	return 59.0;
}

void VM::draw_screen()
{
	if (!p6vm || !p6vm->vdg || !emu) return;

	p6vm->vdg->UpdateBackBuf();

	int src_w = p6vm->vdg->Width();
	int src_h = p6vm->vdg->Height();
	int pitch = p6vm->vdg->Pitch();
	const std::vector<BYTE>& pix = p6vm->vdg->GetPixels();

	if (pix.empty() || src_w <= 0 || src_h <= 0) return;

	// PC6001VXのオーバースキャン枠(360x230等)から中央の有効画面(320x200 / 640x400)を切り出して整数倍拡大する
	int crop_x = 0;
	int crop_y = 0;
	int crop_w = src_w;
	int crop_h = src_h;

	if (src_w >= 320 && src_w < 640 && src_h >= 200 && src_h < 400) {
		crop_w = 320;
		crop_h = 200;
		crop_x = (src_w - crop_w) / 2;
		crop_y = (src_h - crop_h) / 2;
	} else if (src_w >= 640 && src_h >= 400) {
		crop_w = 640;
		crop_h = 400;
		crop_x = (src_w - crop_w) / 2;
		crop_y = (src_h - crop_h) / 2;
	}
	for (int y = 0; y < SCREEN_HEIGHT; y++) {
		scrntype_t* dst = emu->get_screen_buffer(y);
		if (!dst) continue;

		int sy = crop_y + (y * crop_h) / SCREEN_HEIGHT;
		if (sy >= src_h) sy = src_h - 1;
		const BYTE* src_line = &pix[sy * pitch];

		for (int x = 0; x < SCREEN_WIDTH; x++) {
			int sx = crop_x + (x * crop_w) / SCREEN_WIDTH;
			if (sx >= src_w) sx = src_w - 1;
			DWORD col = VSurface::GetColor(src_line[sx]);
			uint8_t r = (col >> 16) & 0xff;
			uint8_t g = (col >> 8) & 0xff;
			uint8_t b = col & 0xff;
			dst[x] = RGB_COLOR(r, g, b);
		}
	}
}

void VM::initialize_sound(int rate, int samples)
{
	sound_rate = (rate > 0) ? rate : 44100;
	sound_samples = (samples > 0) ? samples : 735;

	if (p6cfg) {
		p6cfg->SetValue(CV_SampleRate, sound_rate);
		p6cfg->SetValue(CV_MasterVol, 100);
		p6cfg->SetValue(CV_PsgVolume, 100);
		p6cfg->SetValue(CV_VoiceVolume, 100);
		p6cfg->SetValue(CV_TapeVolume, 50);
	}
	if (p6vm) {
		int pclock = (p6vm->GetCPUClock() > 4000000) ? 4055040 : 3993600;
		int buf_samples = std::max(sound_samples * 4, 4096);
		if (p6vm->psg) {
			p6vm->psg->Init(pclock, sound_rate);
			p6vm->psg->SetSampleRate(sound_rate, buf_samples);
			p6vm->psg->SetVolume(100);
		}
		if (p6vm->cmtl) {
			p6vm->cmtl->SetSampleRate(sound_rate, buf_samples);
			bool tape_snd = (config.sound_tape_signal || config.sound_tape_voice || config.sound_noise_cmt);
			p6vm->cmtl->SetVolume(tape_snd ? 50 : 0);
		}
		if (p6vm->voice) {
			p6vm->voice->SetSampleRate(sound_rate, buf_samples);
			p6vm->voice->SetVolume(100);
		}
	}
}

uint16_t* VM::create_sound(int* extra_frames)
{
	static std::vector<uint16_t> snd_buf;

	if (extra_frames) *extra_frames = 0;
	if (!p6vm || !p6vm->psg || sound_samples <= 0) return nullptr;

	snd_buf.resize(sound_samples * 2);

	int ready = p6vm->psg->ReadySize();
	if (ready < sound_samples) {
		int need = sound_samples - ready;
		p6vm->psg->SoundUpdate(need);
		if (p6vm->cmtl) {
			p6vm->cmtl->SoundUpdate(need);
		}
		if (p6vm->voice) {
			p6vm->voice->SoundUpdate(need);
		}
	}

	for (int i = 0; i < sound_samples; i++) {
		int sample = (p6vm->psg->ReadySize() > 0) ? p6vm->psg->Get() : 0;
		if (p6vm->cmtl && p6vm->cmtl->ReadySize() > 0) {
			sample += p6vm->cmtl->Get();
		}
		if (p6vm->voice && p6vm->voice->ReadySize() > 0) {
			sample += p6vm->voice->Get();
		}
		if (sample > 32767) sample = 32767;
		if (sample < -32768) sample = -32768;
		uint16_t u16 = (uint16_t)(int16_t)sample;
		snd_buf[i * 2]     = u16;
		snd_buf[i * 2 + 1] = u16;
	}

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

void VM::open_cart(int drv, const _TCHAR* file_path)
{
	if (p6vm && p6vm->mem && p6cfg && file_path) {
		p6cfg->SetValue(CV_ExCartridge, EXC6005);
		p6cfg->SetValue(CF_ExtRom, std::string(file_path));
		if (p6vm->mem->MountExtCart(EXC6005, p6cfg->GetValue(CF_RomPath), false) &&
		    p6vm->mem->MountExtRom(file_path)) {
			if (p6vm->iom) {
				p6vm->iom->Connect(p6vm->mem, p6vm->mem->GetDeviceConnector());
			}
			s_cart_inserted = true;
			s_need_reset = true;
		}
	}
}

void VM::close_cart(int drv)
{
	if (!s_cart_inserted) return;
	if (p6vm && p6vm->mem && p6cfg) {
		p6cfg->SetValue(CV_ExCartridge, 0);
		p6cfg->SetValue(CF_ExtRom, std::string(""));
		p6vm->mem->UnmountExtRom();
		p6vm->mem->MountExtCart(0, p6cfg->GetValue(CF_RomPath), false);
		if (p6vm->iom) {
			p6vm->iom->Connect(p6vm->mem, p6vm->mem->GetDeviceConnector());
		}
		s_cart_inserted = false;
		s_need_reset = true;
	}
}

bool VM::is_cart_inserted(int drv)
{
	return s_cart_inserted;
}

void VM::play_tape(int drv, const _TCHAR* file_path)
{
	if (p6vm && p6vm->cmtl && p6cfg && file_path) {
		if (p6vm->cmtl->Mount(file_path)) {
			p6vm->cmtl->SetStopBit(p6cfg->GetValue(CV_StopBit));
			s_tape_progress = 0;
		}
	}
}

void VM::rec_tape(int drv, const _TCHAR* file_path)
{
	if (p6vm && p6vm->cmts) {
		if (p6vm->cmts->Mount()) {
			s_tape_recording = true;
		}
	}
}

void VM::close_tape(int drv)
{
	if (p6vm && p6vm->cmtl) {
		p6vm->cmtl->Unmount();
		s_tape_progress = 0;
	}
	if (p6vm && p6vm->cmts) {
		p6vm->cmts->Unmount();
		s_tape_recording = false;
	}
}

bool VM::is_tape_inserted(int drv)
{
	return (p6vm && p6vm->cmtl) ? p6vm->cmtl->IsMount() : false;
}

bool VM::is_tape_playing(int drv)
{
	return (p6vm && p6vm->cmtl) ? (p6vm->cmtl->IsMount() && p6vm->cmtl->IsRelay()) : false;
}

bool VM::is_tape_recording(int drv)
{
	return s_tape_recording;
}

int VM::get_tape_position(int drv)
{
	return (p6vm && p6vm->cmtl && p6vm->cmtl->IsMount()) ? s_tape_progress : 0;
}

const _TCHAR* VM::get_tape_message(int drv)
{
	return _T("");
}

void VM::push_play(int drv) {}
void VM::push_stop(int drv) {}
void VM::push_fast_forward(int drv) {}
void VM::push_fast_rewind(int drv)
{
	if (p6vm && p6vm->cmtl) {
		p6vm->cmtl->Rewind();
		s_tape_progress = 0;
	}
}

void VM::open_floppy_disk(int drv, const _TCHAR* file_path, int bank)
{
	if (p6vm && p6vm->disk && file_path && drv >= 0 && drv < 2) {
		close_floppy_disk(drv);

		if (p6cfg && p6cfg->GetValue(CV_FDDrive) == 0) {
			p6cfg->SetValue(CV_FDDrive, 1);
			p6vm->Init(p6cfg);
			p6vm->Reset();
		}

		std::string path_str(file_path);
		if (is_dsk_extension(path_str)) {
			const _TCHAR* app_path = get_application_path();
			std::string temp_dir = app_path ? app_path : "/storage/emulated/0/Download/emulator/pc6601ROM/";
			if (!temp_dir.empty() && temp_dir.back() != '/') temp_dir += '/';
			std::string temp_d88 = temp_dir + ".temp_conv_drv" + std::to_string(drv) + ".d88";

			int tracks = 35, heads = 1;
			if (convert_dsk_to_d88(path_str, temp_d88, tracks, heads)) {
				s_dsk_info[drv].active = true;
				s_dsk_info[drv].orig_dsk_path = path_str;
				s_dsk_info[drv].temp_d88_path = temp_d88;
				s_dsk_info[drv].tracks = tracks;
				s_dsk_info[drv].heads = heads;
				p6vm->disk->Mount(drv, temp_d88);
				return;
			}
		}

		p6vm->disk->Mount(drv, file_path);
	}
}

void VM::close_floppy_disk(int drv)
{
	if (p6vm && p6vm->disk && drv >= 0 && drv < 2) {
		p6vm->disk->Unmount(drv);
		if (s_dsk_info[drv].active) {
			sync_d88_back_to_dsk(s_dsk_info[drv]);
			std::remove(s_dsk_info[drv].temp_d88_path.c_str());
			s_dsk_info[drv] = DskMountInfo();
		}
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
	uint32_t status = 0;
	if (p6vm && p6vm->disk) {
		if (p6vm->disk->InAccess(0)) status |= 0x01;
		if (p6vm->disk->InAccess(1)) status |= 0x02;
	}
	return status;
}

bool VM::is_frame_skippable()
{
	return false;
}

void VM::update_config()
{
	if (p6vm && p6vm->cmtl) {
		bool tape_snd = (config.sound_tape_signal || config.sound_tape_voice || config.sound_noise_cmt);
		p6vm->cmtl->SetVolume(tape_snd ? 50 : 0);
	}
	if (p6cfg) {
		bool tape_snd = (config.sound_tape_signal || config.sound_tape_voice || config.sound_noise_cmt);
		p6cfg->SetValue(CV_TapeVolume, tape_snd ? 50 : 0);
	}

#if defined(_PC6001)
	bool want_ext_ram = ((config.dipswitch & 1) != 0);
	if (want_ext_ram != s_ext_ram_enabled) {
		s_ext_ram_enabled = want_ext_ram;
		if (p6vm && p6vm->mem && p6cfg) {
			if (s_ext_ram_enabled) {
				p6cfg->SetValue(CV_ExCartridge, EXC6006);
				p6cfg->SetValue(CF_ExtRom, std::string(""));
				p6vm->mem->UnmountExtRom();
				p6vm->mem->MountExtCart(EXC6006, p6cfg->GetValue(CF_RomPath), false);
			} else {
				p6cfg->SetValue(CV_ExCartridge, 0);
				p6cfg->SetValue(CF_ExtRom, std::string(""));
				p6vm->mem->UnmountExtRom();
				p6vm->mem->MountExtCart(0, p6cfg->GetValue(CF_RomPath), false);
			}
			if (p6vm->iom) {
				p6vm->iom->Connect(p6vm->mem, p6vm->mem->GetDeviceConnector());
			}
			s_cart_inserted = false;
			s_need_reset = true;
		}
	}
#endif
}

bool VM::process_state(FILEIO* state_fio, bool loading)
{
	return true;
}
