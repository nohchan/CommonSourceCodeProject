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
// にじみ中間色
#define COL_DARKRED	11
#define COL_LIGHTRED	12
#define COL_DARKBLUE	13
#define COL_LIGHTBLUE	14

static uint8_t sg4_pat[16 * 12];
static uint8_t sg6_pat[64 * 12];

// PC6001V NJM_TBL (文字の視認性優先テーブル)
static const uint8_t NJM_TBL[64 * 2] = {
	0,0, 0,0, 0,7, 0,7,
	5,4, 5,4, 5,4, 5,4,
	6,7, 6,7, 6,2, 6,7,
	6,4, 6,4, 6,3, 6,3,
	5,0, 5,0, 5,7, 5,7,
	1,4, 1,1, 5,4, 5,4,
	6,7, 6,7, 6,7, 6,7,
	3,4, 3,4, 3,3, 3,3,
	0,0, 0,0, 0,7, 0,7,
	5,4, 5,4, 5,4, 5,4,
	6,7, 6,7, 2,2, 2,7,
	6,4, 6,4, 6,3, 6,3,
	5,0, 5,0, 5,7, 5,7,
	5,4, 5,1, 5,4, 5,4,
	6,7, 6,7, 6,7, 6,7,
	3,4, 3,4, 3,3, 3,3
};

// にじみカラーセット (Mode4 Set1 / Set2)
static const uint8_t NJM_COL[2 * 8] = {
	COL_BLACK, COL_DARKRED,  COL_LIGHTRED,  COL_WHITE, COL_DARKBLUE, COL_LIGHTBLUE, COL_BLUE,   COL_RED,
	COL_BLACK, COL_MAGENTA,  COL_ORANGE,    COL_WHITE, COL_GREEN,    COL_LIGHTGREEN,COL_CYAN,   COL_YELLOW
};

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
	*(palette_pc + COL_DARKRED   ) = RGB_COLOR(160,  30,  60);
	*(palette_pc + COL_LIGHTRED  ) = RGB_COLOR(255, 130, 150);
	*(palette_pc + COL_DARKBLUE  ) = RGB_COLOR( 50,  30, 180);
	*(palette_pc + COL_LIGHTBLUE ) = RGB_COLOR(130, 150, 255);

	memset(cgrom, 0, sizeof(cgrom));
	memset(scr_buf, COL_BLACK, sizeof(scr_buf));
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
	vline = 0;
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

void DISPLAY::write_signal(int id, uint32_t data, uint32_t mask)
{
}

void DISPLAY::draw_line(int y)
{
	static const uint8_t text_col[4] = {
		COL_GREEN, COL_LIGHTGREEN, COL_RED, COL_BEIGE
	};
	static const uint8_t rg_col[4] = {
		COL_GREEN, COL_LIGHTGREEN, COL_BLACK, COL_WHITE
	};

	// VAddr / RowCntA / RowCntG をフレーム先頭(y=0)からPC6001Vと完全に同じ手順で進める
	static uint16_t VAddr = 0;
	static int RowCntA = 0;
	static int RowCntG = 0;
	if(y == 0) {
		VAddr = 0;
		RowCntA = 0;
		RowCntG = 0;
	}

	uint8_t data = 0xff, prevdata = 0, nextdata = 0;
	uint8_t LAT_AG = 0, LAT_GM = 0;
	uint16_t HAddr = 0;
	uint8_t *dst = scr_buf + y * 256;

	for(int x = 0; x < 32; x++) {
		// PC6001V VDG60::GetAttr() と全く同じアドレス計算
		uint16_t attr_ofs = (VAddr * 32 + HAddr) & 0x01ff;
		uint8_t attr = *(vram_ptr + attr_ofs);
		uint8_t AT_AG  = (attr >> 7) & 1;
		uint8_t AT_AS  = (attr >> 6) & 1;
		uint8_t AT_IE  = (attr >> 5) & 1;
		uint8_t AT_GM  = ((attr >> 2) & 4) | ((attr >> 1) & 2) | ((attr >> 3) & 1);
		uint8_t AT_CSS = (attr >> 1) & 1;
		uint8_t AT_INV = attr & 1;

		prevdata = data;
		uint16_t vram_ofs = 0x0200 + ((VAddr * 32 + HAddr) & 0x1dff);
		data = *(vram_ptr + vram_ofs);
		HAddr++;
		nextdata = (x < 31) ? *(vram_ptr + (0x0200 + ((VAddr * 32 + HAddr) & 0x1dff))) : 0xff;

		LAT_AG |= AT_AG;
		if(x == 2) LAT_GM = AT_GM;

		// 初代PC-6001特有の1バイト先読みLatchGMODE()
		if(LAT_AG) {
			uint16_t attr_ofs2 = (VAddr * 32 + HAddr) & 0x01ff;
			uint8_t attr2 = *(vram_ptr + attr_ofs2);
			AT_AG = (attr2 >> 7) & 1;
			AT_GM = ((attr2 >> 2) & 4) | ((attr2 >> 1) & 2) | ((attr2 >> 3) & 1);
		}

		if(AT_AG) {
			uint8_t cg_base = AT_CSS ? 4 : 0;
			uint8_t rg_base = AT_CSS ? 2 : 0;

			switch(AT_GM) {
			case 0: // GM_CG1: 64x64 4色
				for(int i = 3; i >= 0; i--) {
					uint8_t c = cg_base | ((data >> (i * 2)) & 3);
					*dst++ = c; *dst++ = c; *dst++ = c; *dst++ = c;
				}
				x++;
				break;
			case 1: // GM_CG2: 128x64 4色
			case 2: // GM_CG3: 128x96 4色
			case 3: // GM_CG6: 128x192 4色
				for(int i = 6; i >= 0; i -= 2) {
					uint8_t c = cg_base | ((data >> i) & 3);
					*dst++ = c; *dst++ = c;
				}
				break;
			case 4: // GM_RG1: 128x64 2色
			case 5: // GM_RG2: 128x96 2色
			case 6: // GM_RG3: 128x192 2色
				for(int i = 7; i >= 0; i--) {
					uint8_t c = *(rg_col + (rg_base | ((data >> i) & 1)));
					*dst++ = c; *dst++ = c;
				}
				x++;
				break;
			case 7: // GM_RG6: 256x192 (カラーにじみ描画)
				{
					uint32_t data3 = ((uint32_t)prevdata << 16) | ((uint32_t)data << 8) | nextdata;
					const uint8_t *col_set = NJM_COL + AT_CSS * 8;
					for(int i = 6; i >= 0; i -= 2) {
						uint32_t idx = (data3 >> (i + 6)) & 0x3f;
						*dst++ = *(col_set + *(NJM_TBL + idx * 2 + 0));
						*dst++ = *(col_set + *(NJM_TBL + idx * 2 + 1));
					}
				}
				break;
			}
		} else {
			// アルファニューメリック / セミグラフィック
			if(!AT_AS) {
				const uint8_t *pat_ptr = cgrom + data * 16;
				int col_idx = (AT_CSS << 1) | AT_INV;
				uint8_t fg = *(text_col + col_idx);
				uint8_t bg = *(text_col + (col_idx ^ 1));
				uint8_t bdat = *(pat_ptr + RowCntA);
				for(int i = 7; i >= 0; i--) {
					*dst++ = ((bdat >> i) & 1) ? fg : bg;
				}
			} else {
				const uint8_t *pat_ptr;
				uint8_t fg;
				if(AT_IE) {
					pat_ptr = sg6_pat + (data & 0x3f) * 12;
					fg = (AT_CSS << 2) | ((data >> 6) & 3);
				} else {
					pat_ptr = sg4_pat + (data & 0x0f) * 12;
					fg = (data >> 4) & 7;
				}
				uint8_t bdat = *(pat_ptr + RowCntA);
				for(int i = 7; i >= 0; i--) {
					*dst++ = ((bdat >> i) & 1) ? fg : COL_BLACK;
				}
			}
		}
	}

	// PC6001V と全く同じ VAddr / RowCnt 更新ルール
	if(LAT_AG) {
		switch(LAT_GM) {
		case 0: // GM_CG1
		case 1: // GM_CG2
		case 4: // GM_RG1
			if(RowCntG++ == 2) {
				VAddr++;
				RowCntG = 0;
			}
			break;
		case 2: // GM_CG3
		case 5: // GM_RG2
			if(RowCntG++ == 1) {
				VAddr++;
				RowCntG = 0;
			}
			break;
		case 3: // GM_CG6
		case 6: // GM_RG3
		case 7: // GM_RG6
			VAddr++;
			break;
		}
		RowCntA = 0;
	} else {
		if(++RowCntA == 12) {
			VAddr++;
			RowCntA = 0;
		}
		RowCntG = 0;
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

	uint8_t attr0 = *(vram_ptr + 0);
	bool ag0      = ((attr0 & 0x80) != 0);
	uint8_t gm0   = ((attr0 >> 4) & 1) | ((attr0 >> 2) & 2) | (attr0 & 4);

	for(int y = 0; y < 192; y++) {
		int by = y / 12;
		int l  = y % 12;
		uint8_t prevdata = 0;

		for(int bx = 0; bx < 32; bx++) {
			// グラフィック時はライン単位、テキスト時は12ライン単位でアトリビュートを見る
			int attr_ofs = ag0 ? ((y * 32 + bx) & 0x01ff) : (by * 32 + bx);
			uint8_t attr = *(vram_ptr + attr_ofs);
			bool ag     = ((attr & 0x80) != 0);
			bool as     = ((attr & 0x40) != 0);
			bool intext = ((attr & 0x20) != 0);
			uint8_t gm  = ((attr >> 4) & 1) | ((attr >> 2) & 2) | (attr & 4);
			bool css    = ((attr & 0x02) != 0);
			bool inv    = ((attr & 0x01) != 0);

			int base_x = bx * 8;
			uint8_t *dst = scr_buf + y * 256 + base_x;

			if(!ag) {
				int char_ofs = by * 32 + bx;
				uint8_t data = *(vram_ptr + 0x0200 + char_ofs);
				if(!as) {
					const uint8_t *pat_ptr = cgrom + data * 16;
					int col_idx = (css ? 2 : 0) | (inv ? 1 : 0);
					uint8_t col_fore = *(text_col + col_idx);
					uint8_t col_back = *(text_col + (col_idx ^ 1));

					uint8_t p = *(pat_ptr + l);
					for(int b = 0; b < 8; b++) {
						*(dst + b) = (p & (0x80 >> b)) ? col_fore : col_back;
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
					uint8_t p = *(pat_ptr + l);
					for(int b = 0; b < 8; b++) {
						*(dst + b) = (p & (0x80 >> b)) ? col_fore : COL_BLACK;
					}
				}
			} else {
				uint8_t cg_base = css ? 4 : 0;
				uint8_t rg_base = css ? 2 : 0;
				int ystep = (gm <= 2) ? 3 : ((gm <= 4) ? 2 : 1);
				int bytes_per_line = (gm == 0 || gm == 1 || gm == 3 || gm == 5) ? 16 : 32;

				int vofs = 0x0200 + (y / ystep) * bytes_per_line + ((bytes_per_line == 16) ? (bx >> 1) : bx);
				uint8_t data = *(vram_ptr + (vofs & 0x1fff));
				uint8_t nextdata = (bx < 31) ? *(vram_ptr + ((vofs + 1) & 0x1fff)) : 0xff;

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
						uint32_t data3 = ((uint32_t)prevdata << 16) | ((uint32_t)data << 8) | nextdata;
						const uint8_t *col_set = NJM_COL + css * 8;
						for(int i = 6; i >= 0; i -= 2) {
							uint32_t idx = (data3 >> (i + 6)) & 0x3f;
							*dst++ = *(col_set + *(NJM_TBL + idx * 2 + 0));
							*dst++ = *(col_set + *(NJM_TBL + idx * 2 + 1));
						}
					} else {
						for(int b = 0; b < 8; b++) {
							*(dst + b) = *(rg_col + ((data >> (7 - b)) & 1));
						}
					}
				}
				prevdata = data;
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
	state_fio->StateValue(vline);
	return true;
}
