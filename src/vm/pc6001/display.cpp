/*
	NEC PC-6001 Emulator 'yaPC-6001'

	Author : Takeda.Toshiya
	Date   : 2013.08.22-

	[ display ]
*/

#include "display.h"
#include "timer.h"
#include "../mc6847.h"

void DISPLAY::initialize()
{
}

void DISPLAY::reset()
{
	vram_ptr = ram_ptr + 0xe000;
	if(d_vdp) {
		d_vdp->set_vram_ptr(vram_ptr, 0x2000);
	}
}

void DISPLAY::write_io8(uint32_t addr, uint32_t data)
{
	unsigned int VRAMHead[4] = { 0xc000, 0xe000, 0x8000, 0xa000 };
	uint16_t port = (addr & 0x00ff);
	
	switch (port) {
	case 0xB0:
		vram_ptr = (ram_ptr + VRAMHead[(data & 0x06) >> 1]);
		if(d_vdp) {
			d_vdp->set_vram_ptr(vram_ptr, 0x2000);
		}
		d_timer->set_portB0(data);
		break;
	}
}

void DISPLAY::draw_screen()
{
	if(d_vdp) {
		uint8_t attr = vram_ptr[0];
		bool ag = ((attr & 0x80) != 0);
		
		// グラフィックモード時は mc6847.cpp 側が MC6847_VRAM_OFS を足さないため +0x200 する
		if(ag) {
			d_vdp->set_vram_ptr(vram_ptr + 0x0200, 0x1e00);
		} else {
			d_vdp->set_vram_ptr(vram_ptr, 0x2000);
		}
		
		// PC6001V (vdg.cpp) と同じビット配置で GM を計算
		uint8_t gm = ((attr >> 2) & 4) | ((attr >> 1) & 2) | ((attr >> 3) & 1);
		
		d_vdp->write_signal(SIG_MC6847_AG,     ag ? 1 : 0, 1);
		d_vdp->write_signal(SIG_MC6847_AS,     (attr & 0x40) ? 1 : 0, 1);
		d_vdp->write_signal(SIG_MC6847_INTEXT, (attr & 0x20) ? 1 : 0, 1);
		d_vdp->write_signal(SIG_MC6847_GM,     gm, 0x07);
		d_vdp->write_signal(SIG_MC6847_CSS,    (attr & 0x02) ? 1 : 0, 1);
		d_vdp->write_signal(SIG_MC6847_INV,    (attr & 0x01) ? 1 : 0, 1);
		d_vdp->draw_screen();
	}
}

#define STATE_VERSION	1

bool DISPLAY::process_state(FILEIO* state_fio, bool loading)
{
	if(!state_fio->StateCheckUint32(STATE_VERSION)) {
		return false;
	}
	if(!state_fio->StateCheckInt32(this_device_id)) {
		return false;
	}
	if(loading) {
		vram_ptr = ram_ptr + state_fio->FgetInt32_LE();
		if(d_vdp) {
			d_vdp->set_vram_ptr(vram_ptr, 0x2000);
		}
	} else {
		state_fio->FputInt32_LE((int)(vram_ptr - ram_ptr));
	}
	return true;
}
