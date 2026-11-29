#ifndef _DISPLAY_H_
#define _DISPLAY_H_

#include "../vm.h"
#include "../../emu.h"
#include "../device.h"

class TIMER;
class MC6847;

class DISPLAY : public DEVICE
{
private:
	MC6847 *d_vdp;
	TIMER *d_timer;
	
	uint8_t *vram_ptr;
	uint8_t *ram_ptr;
	uint8_t cgrom[0x1000];
	scrntype_t palette_pc[16];
	
public:
	DISPLAY(VM_TEMPLATE* parent_vm, EMU* parent_emu) : DEVICE(parent_vm, parent_emu)
	{
		set_device_name(_T("Display"));
	}
	~DISPLAY() {}
	
	void initialize();
	void reset();
	void write_io8(uint32_t addr, uint32_t data);
	bool process_state(FILEIO* state_fio, bool loading);
	
	void set_context_vdp(MC6847* device)
	{
		d_vdp = device;
	}
	void set_context_timer(TIMER* device)
	{
		d_timer = device;
	}
	void set_vram_ptr(uint8_t* ptr)
	{
		ram_ptr = ptr;
	}
	void draw_screen();
};

#endif
