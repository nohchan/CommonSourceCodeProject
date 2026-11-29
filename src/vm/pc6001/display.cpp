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
		d_vdp->set_vram_ptr(vram_ptr, 0x2000);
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
