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
	int vaddr = 0;
	int row_cnt_a = 0;
	int row_cnt_g = 0;

	for(int y = 0; y < 192; y++) {
		int haddr = 0;

		// ライン先頭でのアトリビュートラッチ (PC6001V Draw1line1 準拠)
		uint8_t attr0 = vram_ptr[(vaddr * 32 + haddr) & 0x1ff];
		bool at_ag  = ((attr0 & 0x80) != 0);
		bool at_as  = ((attr0 & 0x40) != 0);
		bool at_ie  = ((attr0 & 0x20) != 0);
		uint8_t at_gm = ((attr0 & 0x04) | ((attr0 & 0x08) >> 2) | ((attr0 & 0x10) >> 4));
		bool at_css = ((attr0 & 0x02) != 0);
		bool at_inv = ((attr0 & 0x01) != 0);

		int x = 0;
		while(x < 256) {
			uint16_t a_ofs = (vaddr * 32 + haddr) & 0x1ff;
			uint16_t d_ofs = vaddr * 32 + haddr;

			if(!at_ag) {
				// テキスト / セミグラフィック時は1バイトごとにアトリビュートを再ラッチ
				uint8_t attr = vram_ptr[a_ofs];
				at_ag  = ((attr & 0x80) != 0);
				at_as  = ((attr & 0x40) != 0);
				at_ie  = ((attr & 0x20) != 0);
				at_gm  = ((attr & 0x04) | ((attr & 0x08) >> 2) | ((attr & 0x10) >> 4));
				at_css = ((attr & 0x02) != 0);
				at_inv = ((attr & 0x01) != 0);
			}

			if(at_ag) {
				// グラフィックモード時も2バイトごとにAG/GMを再ラッチ
				uint8_t attr = vram_ptr[a_ofs];
				at_ag = ((attr & 0x80) != 0);
				at_gm = ((attr & 0x04) | ((attr & 0x08) >> 2) | ((attr & 0x10) >> 4));
				at_css = ((attr & 0x02) != 0);

				uint8_t d = data_ptr[d_ofs];
				uint8_t* dest = &screen[y][x];

				if(at_gm == 7) {
					// 256x192 2-color (RG6)
					uint8_t fg = at_css ? 4 : 0;
					uint8_t bg = at_css ? 8 : 9;
					for(int b = 0; b < 8; b++) {
						dest[b] = (d & (0x80 >> b)) ? fg : bg;
					}
					x += 8;
					haddr++;
				} else if(at_gm == 5 || at_gm == 3 || at_gm == 1) {
					// 128ドット 2-color (RG1/2/3)
					uint8_t fg = at_css ? 4 : 0;
					uint8_t bg = at_css ? 8 : 9;
					for(int b = 0; b < 8; b++) {
						uint8_t c = (d & (0x80 >> b)) ? fg : bg;
						dest[b * 2] = dest[b * 2 + 1] = c;
					}
					x += 16;
					haddr++;
				} else if(at_gm == 0) {
					// 64x64 4-color (CG1)
					uint8_t c_base = at_css ? 4 : 0;
					dest[ 0] = dest[ 1] = dest[ 2] = dest[ 3] = c_base | ((d >> 6) & 3);
					dest[ 4] = dest[ 5] = dest[ 6] = dest[ 7] = c_base | ((d >> 4) & 3);
					dest[ 8] = dest[ 9] = dest[10] = dest[11] = c_base | ((d >> 2) & 3);
					dest[12] = dest[13] = dest[14] = dest[15] = c_base | ((d >> 0) & 3);
					x += 16;
					haddr++;
				} else {
					// 128x192 / 128x96 / 128x64 4-color (CG2/3/6)
					uint8_t c_base = at_css ? 4 : 0;
					dest[0] = dest[1] = c_base | ((d >> 6) & 3);
					dest[2] = dest[3] = c_base | ((d >> 4) & 3);
					dest[4] = dest[5] = c_base | ((d >> 2) & 3);
					dest[6] = dest[7] = c_base | ((d >> 0) & 3);
					x += 8;
					haddr++;
				}
			} else {
				// テキスト / セミグラフィックモード
				uint8_t ch = data_ptr[d_ofs];
				uint8_t fg, bg, pat;

				if(!at_as) {
					// アルファニューメリック
					static const uint8_t col_tbl[4] = { 0, 9, 10, 3 };
					int ci = (at_css ? 2 : 0) | (at_inv ? 1 : 0);
					fg = col_tbl[ci];
					bg = col_tbl[ci ^ 1];
					pat = extfont[ch * 16 + row_cnt_a];
				} else if(at_ie) {
					// セミグラフィック6 (PC-6001 CGROM60.60 の 0x0400～0x07FF 領域を使用)
					fg = (at_css ? 4 : 0) | ((ch >> 6) & 3);
					bg = 8; // BLACK
					pat = extfont[0x0400 + (ch & 0x3f) * 16 + row_cnt_a];
				} else {
					// セミグラフィック4
					fg = (ch >> 4) & 7;
					bg = 8; // BLACK
					int bit_l = (row_cnt_a < 6) ? ((ch & 0x08) ? 0xf0 : 0) : ((ch & 0x02) ? 0xf0 : 0);
					int bit_r = (row_cnt_a < 6) ? ((ch & 0x04) ? 0x0f : 0) : ((ch & 0x01) ? 0x0f : 0);
					pat = bit_l | bit_r;
				}

				uint8_t* dest = &screen[y][x];
				for(int b = 0; b < 8; b++) {
					dest[b] = (pat & (0x80 >> b)) ? fg : bg;
				}
				x += 8;
				haddr++;
			}
		}

		// ライン終了後の垂直アドレス更新 (PC6001V Draw1line1 準拠)
		if(!at_ag) {
			row_cnt_g = 0;
			if(++row_cnt_a == 12) {
				vaddr++;
				row_cnt_a = 0;
			}
		} else {
			row_cnt_a = 0;
			if(at_gm == 0 || at_gm == 1 || at_gm == 2) {
				if(++row_cnt_g == 3) {
					vaddr++;
					row_cnt_g = 0;
				}
			} else if(at_gm == 3 || at_gm == 4) {
				if(++row_cnt_g == 2) {
					vaddr++;
					row_cnt_g = 0;
				}
			} else {
				vaddr++;
				row_cnt_g = 0;
			}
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

