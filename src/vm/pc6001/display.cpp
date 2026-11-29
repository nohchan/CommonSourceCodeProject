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
	memset(extfont, 0, sizeof(extfont));
	FILEIO* fio = new FILEIO();
	if(fio->Fopen(create_local_path(_T("CGROM60.60")), FILEIO_READ_BINARY)) {
		fio->Fread(extfont, sizeof(extfont), 1);
		fio->Fclose();
	}
	delete fio;
}

void DISPLAY::reset()
{
	vram_ptr = ram_ptr + 0xe000;
}

void DISPLAY::write_io8(uint32_t addr, uint32_t data)
{
	unsigned int VRAMHead[4] = { 0xc000, 0xe000, 0x8000, 0xa000 };
	uint16_t port = (addr & 0x00ff);
	
	switch (port) {
	case 0xB0:
		vram_ptr = (ram_ptr + VRAMHead[(data & 0x06) >> 1]);
		d_timer->set_portB0(data);
		break;
	}
}

void DISPLAY::draw_screen()
{
	static const scrntype_t pal[11] = {
		RGB_COLOR(184, 255, 181), // 0: LIGHTGREEN
		RGB_COLOR(252, 253, 153), // 1: YELLOW
		RGB_COLOR(116,  41, 255), // 2: BLUE
		RGB_COLOR(254,  65, 105), // 3: RED
		RGB_COLOR(241, 229, 232), // 4: WHITE
		RGB_COLOR(124, 210, 213), // 5: CYAN
		RGB_COLOR(254, 113, 255), // 6: MAGENTA
		RGB_COLOR(254, 112,  35), // 7: ORANGE
		RGB_COLOR(  0,   0,   0), // 8: BLACK
		RGB_COLOR( 22, 134,  10), // 9: GREEN
		RGB_COLOR(255, 198, 170)  // 10: BEIGE
	};

	uint8_t* data_ptr = vram_ptr + 0x200;
	int vaddr = 0;      // PC6001V の VAddr 相当 (32バイト単位の行カウンタ)
	int row_cnt_a = 0;  // テキスト用ラインカウンタ (0..11)
	int row_cnt_g = 0;  // グラフィック用ラインカウンタ

	for(int y = 0; y < 192; y++) {
		// PC6001 実機仕様：各ライン3バイト目のアトリビュートでそのラインのモードが決まる
		uint8_t row_attr = vram_ptr[(vaddr * 32 + 2) & 0x1ff];
		bool is_ag = ((row_attr & 0x80) != 0);

		if(is_ag) {
			uint8_t gm = ((row_attr & 0x10) >> 4) | ((row_attr & 0x08) >> 2) | (row_attr & 0x04);
			bool css = ((row_attr & 0x02) != 0);
			int line_ofs = vaddr * 32;

			if(gm == 7) {
				// 256x192 2-color (RG6)
				uint8_t fg = css ? 4 : 0;
				uint8_t bg = css ? 8 : 9;
				for(int bx = 0; bx < 32; bx++) {
					uint8_t d = data_ptr[line_ofs + bx];
					uint8_t* dest = &screen[y][bx * 8];
					for(int b = 0; b < 8; b++) {
						dest[b] = (d & (0x80 >> b)) ? fg : bg;
					}
				}
				vaddr++;
			} else if(gm == 5) {
				// 128x192 2-color (RG3)
				uint8_t fg = css ? 4 : 0;
				uint8_t bg = css ? 8 : 9;
				for(int bx = 0; bx < 16; bx++) {
					uint8_t d = data_ptr[line_ofs + bx];
					uint8_t* dest = &screen[y][bx * 16];
					for(int b = 0; b < 8; b++) {
						uint8_t c = (d & (0x80 >> b)) ? fg : bg;
						dest[b * 2] = dest[b * 2 + 1] = c;
					}
				}
				vaddr++;
			} else if(gm == 3 || gm == 4) {
				// 128x96 (2ライン同一)
				uint8_t c_base = css ? 4 : 0;
				for(int bx = 0; bx < 32; bx++) {
					uint8_t d = data_ptr[line_ofs + bx];
					uint8_t* dest = &screen[y][bx * 8];
					dest[0] = dest[1] = c_base | ((d >> 6) & 3);
					dest[2] = dest[3] = c_base | ((d >> 4) & 3);
					dest[4] = dest[5] = c_base | ((d >> 2) & 3);
					dest[6] = dest[7] = c_base | ((d >> 0) & 3);
				}
				if(++row_cnt_g == 2) {
					vaddr++;
					row_cnt_g = 0;
				}
			} else if(gm == 0) {
				// 64x64 4-color (CG1)
				uint8_t c_base = css ? 4 : 0;
				for(int bx = 0; bx < 16; bx++) {
					uint8_t d = data_ptr[line_ofs + bx];
					uint8_t* dest = &screen[y][bx * 16];
					dest[ 0] = dest[ 1] = dest[ 2] = dest[ 3] = c_base | ((d >> 6) & 3);
					dest[ 4] = dest[ 5] = dest[ 6] = dest[ 7] = c_base | ((d >> 4) & 3);
					dest[ 8] = dest[ 9] = dest[10] = dest[11] = c_base | ((d >> 2) & 3);
					dest[12] = dest[13] = dest[14] = dest[15] = c_base | ((d >> 0) & 3);
				}
				if(++row_cnt_g == 3) {
					vaddr++;
					row_cnt_g = 0;
				}
			} else {
				// 128x192 4-color (CG6: gm == 6 等)
				uint8_t c_base = css ? 4 : 0;
				for(int bx = 0; bx < 32; bx++) {
					uint8_t d = data_ptr[line_ofs + bx];
					uint8_t* dest = &screen[y][bx * 8];
					dest[0] = dest[1] = c_base | ((d >> 6) & 3);
					dest[2] = dest[3] = c_base | ((d >> 4) & 3);
					dest[4] = dest[5] = c_base | ((d >> 2) & 3);
					dest[6] = dest[7] = c_base | ((d >> 0) & 3);
				}
				vaddr++;
			}
			row_cnt_a = 0;
		} else {
			// テキスト / セミグラフィックモード (32桁)
			for(int col = 0; col < 32; col++) {
				int ofs = (vaddr * 32 + col) & 0x1ff;
				uint8_t attr = vram_ptr[ofs];
				uint8_t ch = data_ptr[ofs];
				bool as = ((attr & 0x40) != 0);
				bool intext = ((attr & 0x20) != 0);
				bool css = ((attr & 0x02) != 0);
				bool inv = ((attr & 0x01) != 0);

				uint8_t fg, bg, pat;
				if(!as) {
					// アルファニューメリック
					static const uint8_t col_tbl[4] = { 0, 9, 10, 3 };
					int ci = (css ? 2 : 0) | (inv ? 1 : 0);
					fg = col_tbl[ci];
					bg = col_tbl[ci ^ 1];
					pat = extfont[ch * 16 + row_cnt_a];
				} else if(intext) {
					// セミグラフィック6 (外部CGROM後半 0x0800～0x0FFF)
					fg = (css ? 4 : 0) | ((ch >> 6) & 3);
					bg = 8; // BLACK
					pat = extfont[0x0800 + (ch & 0x3f) * 16 + row_cnt_a];
				} else {
					// セミグラフィック4
					fg = (ch >> 4) & 7;
					bg = 8; // BLACK
					int bit_l = (row_cnt_a < 6) ? ((ch & 0x08) ? 0xf0 : 0) : ((ch & 0x02) ? 0xf0 : 0);
					int bit_r = (row_cnt_a < 6) ? ((ch & 0x04) ? 0x0f : 0) : ((ch & 0x01) ? 0x0f : 0);
					pat = bit_l | bit_r;
				}

				uint8_t* dest = &screen[y][col * 8];
				for(int b = 0; b < 8; b++) {
					dest[b] = (pat & (0x80 >> b)) ? fg : bg;
				}
			}
			if(++row_cnt_a == 12) {
				vaddr++;
				row_cnt_a = 0;
			}
			row_cnt_g = 0;
		}
	}

	for(int y = 0; y < 192; y++) {
		scrntype_t* dest = emu->get_screen_buffer(y);
		if(dest) {
			for(int x = 0; x < 256; x++) {
				dest[x] = pal[screen[y][x]];
			}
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
	} else {
		state_fio->FputInt32_LE((int)(vram_ptr - ram_ptr));
	}
	return true;
}

