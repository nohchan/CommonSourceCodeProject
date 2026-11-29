#include "display.h"
#include "timer.h"
#include "../mc6847.h"

#define COL_LIGHTGREEN	0
#define COL_YELLOW	1
#define COL_BLUE	2
#define COL_RED		3
#define COL_WHITE	4
#define COL_CYAN	5
#define COL_MAGENTA	6
#define COL_ORANGE	7
#define COL_BLACK	8
#define COL_GREEN	9
#define COL_BEIGE	10

static uint8_t sg4_pat[16 * 12];
static uint8_t sg6_pat[64 * 12];

void DISPLAY::initialize()
{
	for(int i = 0; i < 16; i++) {
		for(int j = 0; j < 6; j++) {
			*(sg4_pat + i * 12 + j) = ((i & 0x08) ? 0xf0 : 0) | ((i & 0x04) ? 0x0f : 0);
		}
		for(int j = 6; j < 12; j++) {
			*(sg4_pat + i * 12 + j) = ((i & 0x02) ? 0xf0 : 0) | ((i & 0x01) ? 0x0f : 0);
		}
	}
	for(int i = 0; i < 64; i++) {
		for(int j = 0; j < 4; j++) {
			*(sg6_pat + i * 12 + j) = ((i & 0x20) ? 0xf0 : 0) | ((i & 0x10) ? 0x0f : 0);
		}
		for(int j = 4; j < 8; j++) {
			*(sg6_pat + i * 12 + j) = ((i & 0x08) ? 0xf0 : 0) | ((i & 0x04) ? 0x0f : 0);
		}
		for(int j = 8; j < 12; j++) {
			*(sg6_pat + i * 12 + j) = ((i & 0x02) ? 0xf0 : 0) | ((i & 0x01) ? 0x0f : 0);
		}
	}

	*(palette_pc + COL_LIGHTGREEN) = RGB_COLOR(184, 255, 181);
	*(palette_pc + COL_YELLOW    ) = RGB_COLOR(252, 253, 153);
	*(palette_pc + COL_BLUE      ) = RGB_COLOR(116,  41, 255);
	*(palette_pc + COL_RED       ) = RGB_COLOR(254,  65, 105);
	*(palette_pc + COL_WHITE     ) = RGB_COLOR(241, 229, 232);
	*(palette_pc + COL_CYAN      ) = RGB_COLOR(124, 210, 213);
	*(palette_pc + COL_MAGENTA   ) = RGB_COLOR(254, 113, 255);
	*(palette_pc + COL_ORANGE    ) = RGB_COLOR(254, 112,  35);
	*(palette_pc + COL_BLACK     ) = RGB_COLOR(  0,   0,   0);
	*(palette_pc + COL_GREEN     ) = RGB_COLOR( 22, 134,  10);
	*(palette_pc + COL_BEIGE     ) = RGB_COLOR(255, 198, 170);

	memset(cgrom, 0, sizeof(cgrom));
	FILEIO* fio = new FILEIO();
	if(fio->Fopen(create_local_path(_T("CGROM60.60")), FILEIO_READ_BINARY)) {
		fio->Fread(cgrom, sizeof(cgrom), 1);
		fio->Fclose();
	}
	delete fio;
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
	static const unsigned int VRAMHead[4] = { 0xc000, 0xe000, 0x8000, 0xa000 };
	uint16_t port = (addr & 0x00ff);
	
	switch (port) {
	case 0xB0:
		vram_ptr = (ram_ptr + *(VRAMHead + ((data & 0x06) >> 1)));
		if(d_vdp) {
			d_vdp->set_vram_ptr(vram_ptr, 0x2000);
		}
		d_timer->set_portB0(data);
		break;
	}
}

void DISPLAY::draw_screen()
{
	static const uint8_t text_col[4] = {
		COL_GREEN, COL_LIGHTGREEN, COL_RED, COL_BEIGE
	};
	static const uint8_t rg_col[4] = {
		COL_GREEN, COL_LIGHTGREEN, COL_BLACK, COL_WHITE
	};
	static const uint8_t bleed_even[4] = {
		COL_BLACK, COL_BLACK, COL_CYAN, COL_WHITE
	};
	static const uint8_t bleed_odd[4] = {
		COL_BLACK, COL_ORANGE, COL_BLACK, COL_WHITE
	};

	uint8_t scr_buf[192 * 256];

	for(int by = 0; by < 16; by++) {
		for(int bx = 0; bx < 32; bx++) {
			int char_ofs = by * 32 + bx;
			uint8_t attr = *(vram_ptr + char_ofs);
			bool ag     = ((attr & 0x80) != 0);
			bool as     = ((attr & 0x40) != 0);
			bool intext = ((attr & 0x20) != 0);
			uint8_t gm  = ((attr >> 4) & 1) | ((attr >> 2) & 2) | (attr & 4);
			bool css    = ((attr & 0x02) != 0);
			bool inv    = ((attr & 0x01) != 0);

			int base_x = bx * 8;
			int base_y = by * 12;

			if(!ag) {
				uint8_t data = *(vram_ptr + 0x0200 + char_ofs);
				if(!as) {
					const uint8_t *pat_ptr = cgrom + data * 16;
					int col_idx = (css ? 2 : 0) | (inv ? 1 : 0);
					uint8_t col_fore = *(text_col + col_idx);
					uint8_t col_back = *(text_col + (col_idx ^ 1));

					for(int l = 0; l < 12; l++) {
						uint8_t p = *(pat_ptr + l);
						uint8_t *dst = scr_buf + (base_y + l) * 256 + base_x;
						for(int b = 0; b < 8; b++) {
							*(dst + b) = (p & (0x80 >> b)) ? col_fore : col_back;
						}
					}
				} else {
					const uint8_t *pat_ptr;
					uint8_t col_fore;
					if(intext) {
						pat_ptr = sg6_pat + (data & 0x3f) * 12;
						col_fore = (css ? 4 : 0) | ((data >> 6) & 3);
					} else {
						pat_ptr = sg4_pat + (data & 0x0f) * 12;
						col_fore = (data >> 4) & 7;
					}
					for(int l = 0; l < 12; l++) {
						uint8_t p = *(pat_ptr + l);
						uint8_t *dst = scr_buf + (base_y + l) * 256 + base_x;
						for(int b = 0; b < 8; b++) {
							*(dst + b) = (p & (0x80 >> b)) ? col_fore : COL_BLACK;
						}
					}
				}
			} else {
				uint8_t cg_base = css ? 4 : 0;
				uint8_t rg_base = css ? 2 : 0;
				int ystep = (gm <= 2) ? 3 : ((gm <= 4) ? 2 : 1);
				int bytes_per_line = (gm == 0 || gm == 1 || gm == 3 || gm == 5) ? 16 : 32;

				for(int l = 0; l < 12; l += ystep) {
					int line = base_y + l;
					int vofs = 0x0200 + (line / ystep) * bytes_per_line + ((bytes_per_line == 16) ? (bx >> 1) : bx);
					uint8_t data = *(vram_ptr + (vofs & 0x1fff));
					uint8_t *dst = scr_buf + line * 256 + base_x;

					if(gm == 0) {
						uint8_t shift = (bx & 1) ? 0 : 4;
						uint8_t c0 = cg_base | ((data >> (shift + 2)) & 3);
						uint8_t c1 = cg_base | ((data >> shift) & 3);
						*(dst + 0) = *(dst + 1) = *(dst + 2) = *(dst + 3) = c0;
						*(dst + 4) = *(dst + 5) = *(dst + 6) = *(dst + 7) = c1;
					} else if(gm == 2 || gm == 4 || gm == 6) {
						*(dst + 0) = *(dst + 1) = cg_base | ((data >> 6) & 3);
						*(dst + 2) = *(dst + 3) = cg_base | ((data >> 4) & 3);
						*(dst + 4) = *(dst + 5) = cg_base | ((data >> 2) & 3);
						*(dst + 6) = *(dst + 7) = cg_base | ((data >> 0) & 3);
					} else if(gm == 1 || gm == 3 || gm == 5) {
						uint8_t shift = (bx & 1) ? 0 : 4;
						for(int b = 0; b < 4; b++) {
							uint8_t c = *(rg_col + (rg_base | ((data >> (shift + 3 - b)) & 1)));
							*(dst + b * 2) = *(dst + b * 2 + 1) = c;
						}
					} else {
						if(css) {
							*(dst + 0) = *(bleed_even + ((data >> 6) & 3));
							*(dst + 1) = *(bleed_odd  + ((data >> 6) & 3));
							*(dst + 2) = *(bleed_even + ((data >> 4) & 3));
							*(dst + 3) = *(bleed_odd  + ((data >> 4) & 3));
							*(dst + 4) = *(bleed_even + ((data >> 2) & 3));
							*(dst + 5) = *(bleed_odd  + ((data >> 2) & 3));
							*(dst + 6) = *(bleed_even + ((data >> 0) & 3));
							*(dst + 7) = *(bleed_odd  + ((data >> 0) & 3));
						} else {
							for(int b = 0; b < 8; b++) {
								*(dst + b) = *(rg_col + ((data >> (7 - b)) & 1));
							}
						}
					}
					for(int s = 1; s < ystep; s++) {
						memcpy(scr_buf + (line + s) * 256 + base_x, dst, 8);
					}
				}
			}
		}
	}

	for(int y = 0; y < 192; y++) {
		scrntype_t* dest = emu->get_screen_buffer(y);
		uint8_t* src = scr_buf + y * 256;
		for(int x = 0; x < 256; x++) {
			*(dest + x) = *(palette_pc + *(src + x));
		}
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
