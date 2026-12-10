#include "os.h"
#include "xm6.h"
#include "vm.h"
#include "config.h"
#include "filepath.h"
#include "render.h"
#include "opmif.h"
#include "opm.h"
#include "adpcm.h"
#include "fdd.h"
#include "sasi.h"
#include "scsi.h"
#include "keyboard.h"
#include "mouse.h"
#include "sram.h"
#include "memory.h"
#include "xm6_bridge.h"
#include <vector>

struct XM6Instance {
	VM* vm;
	Config cfg;
	FM::OPM* opm_engine;
	Render* render;
	OPMIF* opmif;
	ADPCM* adpcm;
	FDD* fdd;
	SASI* sasi;
	SCSI* scsi;
	Keyboard* kbd;
	Mouse* mouse;
	SRAM* sram;
	Memory* mem;
	std::vector<DWORD> mix_buf;
	std::vector<DWORD> snd_mix_buf;
	int cur_w;
	int cur_h;
	bool valid;
};

static void init_default_config(Config& cfg, int sound_rate)
{
	memset(&cfg, 0, sizeof(cfg));
	cfg.system_clock = 0;      // 10MHz
	cfg.ram_size = 0;          // 2MB
	cfg.ram_sramsync = TRUE;
	cfg.mpu_fullspeed = FALSE;
	cfg.vm_fullspeed = FALSE;

	cfg.sound_device = 1;
	cfg.sample_rate = (sound_rate == 48000) ? 2 : 1; // 1:44.1kHz, 2:48kHz
	cfg.primary_buffer = 100;
	cfg.polling_buffer = 20;
	cfg.adpcm_interp = TRUE;
	cfg.aspect_stretch = TRUE;

	cfg.master_volume = 100;
	cfg.fm_enable = TRUE;
	cfg.fm_volume = 80;
	cfg.adpcm_enable = TRUE;
	cfg.adpcm_volume = 80;

	cfg.kbd_connect = TRUE;
	cfg.mouse_speed = 5;
	cfg.mouse_port = 0;
	cfg.joy_type[0] = 1;
	cfg.joy_type[1] = 1;

	cfg.sasi_drives = 2;
	cfg.sasi_sramsync = TRUE;
	cfg.sasi_parity = TRUE;
	cfg.sxsi_drives = 0;

	cfg.mem_type = Memory::SASI;
	cfg.scsi_ilevel = 2;
	cfg.scsi_drives = 2;
	cfg.scsi_sramsync = TRUE;

	cfg.floppy_speed = FALSE;
	cfg.floppy_led = TRUE;
	cfg.rend_thres = 1;
	cfg.rend_refresh = FALSE;
	cfg.update_boot = TRUE;
}

void* xm6_create(const char* rom_dir, int sound_rate)
{
	XM6Instance* inst = new XM6Instance();
	inst->valid = false;
	inst->cur_w = 768;
	inst->cur_h = 512;
	inst->mix_buf.assign(1024 * 1024, 0);

	if (rom_dir && rom_dir[0]) {
		Filepath::SetSystemDir(rom_dir);
		Filepath::SetDefaultDir(rom_dir);
	}

	init_default_config(inst->cfg, sound_rate);

	inst->vm = new VM();
	inst->vm->SetVersion(2, 5);
	if (!inst->vm->Init()) {
		return inst; // ROM未配置時は valid=false のまま安全に待機
	}

	inst->render = (Render*)inst->vm->SearchDevice(MAKEID('R', 'E', 'N', 'D'));
	inst->opmif  = (OPMIF*)inst->vm->SearchDevice(MAKEID('O', 'P', 'M', ' '));
	inst->adpcm  = (ADPCM*)inst->vm->SearchDevice(MAKEID('A', 'D', 'P', 'C'));
	inst->fdd    = (FDD*)inst->vm->SearchDevice(MAKEID('F', 'D', 'D', ' '));
	inst->sasi   = (SASI*)inst->vm->SearchDevice(MAKEID('S', 'A', 'S', 'I'));
	inst->scsi   = (SCSI*)inst->vm->SearchDevice(MAKEID('S', 'C', 'S', 'I'));
	inst->kbd    = (Keyboard*)inst->vm->SearchDevice(MAKEID('K', 'E', 'Y', 'B'));
	inst->mouse  = (Mouse*)inst->vm->SearchDevice(MAKEID('M', 'O', 'U', 'S'));
	inst->sram   = (SRAM*)inst->vm->SearchDevice(MAKEID('S', 'R', 'A', 'M'));
	inst->mem    = (Memory*)inst->vm->SearchDevice(MAKEID('M', 'E', 'M', ' '));

	inst->opm_engine = new FM::OPM();
	DWORD rate = (sound_rate > 0) ? (DWORD)sound_rate : 44100;
	inst->opm_engine->Init(4000000, rate, false);
	if (inst->opmif) {
		inst->opmif->SetEngine(inst->opm_engine);
		inst->opmif->InitBuf(rate);
		inst->opmif->EnableFM(TRUE);
	}
	if (inst->adpcm) {
		inst->adpcm->InitBuf(rate);
		inst->adpcm->EnableADPCM(TRUE);
	}
	if (inst->render) {
		inst->render->SetMixBuf(inst->mix_buf.data(), 1024, 1024);
		inst->render->EnableAct(TRUE);
	}

	inst->vm->ApplyCfg(&inst->cfg);
	inst->vm->Reset();
	inst->valid = true;
	return inst;
}

void xm6_destroy(void* handle)
{
	XM6Instance* inst = (XM6Instance*)handle;
	if (!inst) return;
	if (inst->vm) {
		inst->vm->Cleanup();
		delete inst->vm;
	}
	if (inst->opm_engine) {
		delete inst->opm_engine;
	}
	delete inst;
}

void xm6_reset(void* handle)
{
	XM6Instance* inst = (XM6Instance*)handle;
	if (!inst || !inst->valid) return;
	inst->vm->ApplyCfg(&inst->cfg);
	inst->vm->Reset();
}

void xm6_run_frame(void* handle, int sound_rate, int16_t* sound_buf, int max_samples, int* out_samples)
{
	if (out_samples) *out_samples = 0;
	XM6Instance* inst = (XM6Instance*)handle;
	if (!inst || !inst->valid) return;

	// 1フレーム = 約18,031us (36,062 half-us @ 55.46Hz)
	inst->vm->Exec(36062);

	DWORD rate = (sound_rate > 0) ? (DWORD)sound_rate : 44100;
	int req = (int)(rate / 55);
	if (req > max_samples) req = max_samples;
	if (req > 0 && sound_buf && inst->opmif && inst->adpcm) {
		inst->opmif->ProcessBuf();
		inst->snd_mix_buf.assign(req * 2, 0);
		inst->opmif->GetBuf(inst->snd_mix_buf.data(), req);
		inst->adpcm->GetBuf(inst->snd_mix_buf.data(), req);
		for (int i = 0; i < req * 2; i++) {
			int32_t s = (int32_t)inst->snd_mix_buf[i];
			if (s > 32767) s = 32767;
			else if (s < -32768) s = -32768;
			sound_buf[i] = (int16_t)s;
		}
		if (out_samples) *out_samples = req;
	}
}

void xm6_render_screen(void* handle, uint32_t* out_argb, int* out_w, int* out_h)
{
	XM6Instance* inst = (XM6Instance*)handle;
	if (!inst || !inst->valid || !inst->render) {
		if (out_w) *out_w = 768;
		if (out_h) *out_h = 512;
		return;
	}

	Render::render_t* wk = inst->render->GetWorkAddr();
	int w = wk->mixwidth;
	int h = wk->mixheight;
	if (w < 256 || w > 1024) w = 768;
	if (h < 200 || h > 1024) h = 512;
	inst->cur_w = w;
	inst->cur_h = h;
	if (out_w) *out_w = w;
	if (out_h) *out_h = h;

	if (out_argb) {
		const DWORD* src = inst->mix_buf.data();
		for (int y = 0; y < h; y++) {
			memcpy(out_argb + y * w, src + y * 1024, w * sizeof(DWORD));
		}
	}
	inst->render->Complete();
}

void xm6_open_fdd(void* handle, int drv, const char* path, int bank)
{
	XM6Instance* inst = (XM6Instance*)handle;
	if (!inst || !inst->valid || !inst->fdd || drv < 0 || drv >= 2) return;
	Filepath fp;
	fp.SetPath(path);
	inst->fdd->Open(drv, fp, bank);
}

void xm6_close_fdd(void* handle, int drv)
{
	XM6Instance* inst = (XM6Instance*)handle;
	if (!inst || !inst->valid || !inst->fdd || drv < 0 || drv >= 2) return;
	inst->fdd->Eject(drv, TRUE);
}

bool xm6_is_fdd_inserted(void* handle, int drv)
{
	XM6Instance* inst = (XM6Instance*)handle;
	if (!inst || !inst->valid || !inst->fdd || drv < 0 || drv >= 2) return false;
	return (inst->fdd->GetStatus(drv) & FDST_INSERT) != 0;
}

void xm6_set_fdd_protect(void* handle, int drv, bool protect)
{
	XM6Instance* inst = (XM6Instance*)handle;
	if (!inst || !inst->valid || !inst->fdd || drv < 0 || drv >= 2) return;
	inst->fdd->WriteP(drv, protect ? TRUE : FALSE);
}

bool xm6_is_fdd_protect(void* handle, int drv)
{
	XM6Instance* inst = (XM6Instance*)handle;
	if (!inst || !inst->valid || !inst->fdd || drv < 0 || drv >= 2) return false;
	return inst->fdd->IsWriteP(drv) != FALSE;
}

uint32_t xm6_get_fdd_access(void* handle)
{
	XM6Instance* inst = (XM6Instance*)handle;
	if (!inst || !inst->valid || !inst->fdd) return 0;
	uint32_t mask = 0;
	if (inst->fdd->GetStatus(0) & FDST_ACCESS) mask |= 1;
	if (inst->fdd->GetStatus(1) & FDST_ACCESS) mask |= 2;
	return mask;
}

void xm6_open_hdd(void* handle, int drv, const char* path)
{
	XM6Instance* inst = (XM6Instance*)handle;
	if (!inst || !inst->valid || !inst->sasi || drv < 0 || drv >= 2) return;
	strncpy(inst->cfg.sasi_file[drv], path ? path : "", FILEPATH_MAX - 1);
	inst->cfg.sasi_file[drv][FILEPATH_MAX - 1] = '\0';
	inst->sasi->ApplyCfg(&inst->cfg);
	inst->sasi->Construct();
}

void xm6_close_hdd(void* handle, int drv)
{
	xm6_open_hdd(handle, drv, "");
}

bool xm6_is_hdd_inserted(void* handle, int drv)
{
	XM6Instance* inst = (XM6Instance*)handle;
	if (!inst || !inst->valid || drv < 0 || drv >= 2) return false;
	return inst->cfg.sasi_file[drv][0] != '\0';
}

uint32_t xm6_get_hdd_access(void* handle)
{
	XM6Instance* inst = (XM6Instance*)handle;
	if (!inst || !inst->valid || !inst->sasi) return 0;
	return inst->sasi->IsBusy() ? 1 : 0;
}

void xm6_open_cd(void* handle, const char* path)
{
	XM6Instance* inst = (XM6Instance*)handle;
	if (!inst || !inst->valid || !inst->scsi) return;
	Filepath fp;
	fp.SetPath(path);
	inst->scsi->Open(fp, FALSE);
}

void xm6_close_cd(void* handle)
{
	XM6Instance* inst = (XM6Instance*)handle;
	if (!inst || !inst->valid || !inst->scsi) return;
	inst->scsi->Eject(TRUE, FALSE);
}

bool xm6_is_cd_inserted(void* handle)
{
	XM6Instance* inst = (XM6Instance*)handle;
	if (!inst || !inst->valid || !inst->scsi) return false;
	return inst->scsi->IsValid(FALSE) != FALSE;
}

void xm6_key_down(void* handle, int scancode)
{
	XM6Instance* inst = (XM6Instance*)handle;
	if (!inst || !inst->valid || !inst->kbd) return;
	inst->kbd->MakeKey((DWORD)scancode);
}

void xm6_key_up(void* handle, int scancode)
{
	XM6Instance* inst = (XM6Instance*)handle;
	if (!inst || !inst->valid || !inst->kbd) return;
	inst->kbd->BreakKey((DWORD)scancode);
}

void xm6_mouse_move(void* handle, int dx, int dy, bool left_btn, bool right_btn)
{
	XM6Instance* inst = (XM6Instance*)handle;
	if (!inst || !inst->valid || !inst->mouse) return;
	inst->mouse->SetMouse(dx, dy, left_btn ? TRUE : FALSE, right_btn ? TRUE : FALSE);
}

void xm6_clear_sram(void* handle)
{
	XM6Instance* inst = (XM6Instance*)handle;
	if (!inst || !inst->valid || !inst->sram) return;
	// SRAMファイルを削除して Init() を呼ぶことで標準値に再初期化
	if (inst->sram) {
    	// 既存の sram.dat がある場合は消去してから再初期化
    	inst->sram->WriteEnable(TRUE);
    	for (DWORD addr = 0xed0000; addr < 0xed0000 + (DWORD)(inst->sram->GetSize() * 1024); addr += 2) {
        	inst->sram->WriteWord(addr, 0x0000);
    	}
    	inst->sram->WriteEnable(FALSE);
    	inst->sram->Init();
	}
}
