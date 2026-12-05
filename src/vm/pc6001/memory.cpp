/*
	NEC PC-6001 Emulator 'yaPC-6001'
	NEC PC-6001mkII Emulator 'yaPC-6201'
	NEC PC-6001mkIISR Emulator 'yaPC-6401'
	NEC PC-6601 Emulator 'yaPC-6601'
	NEC PC-6601SR Emulator 'yaPC-6801'

	[ memory ]
*/

#include "memory.h"
#include "timer.h"
#include "sub.h"

struct IoLog {
	uint8_t rw;   // 0:Write, 1:Read
	uint8_t port;
	uint8_t data;
	uint16_t pc;  // 追加: アクセスしたCPUのPC
};
static IoLog io90_log[32];
static int io90_idx = 0;

// メンバ関数にするか、pc を引数で受け取るように変更
static void record_io90(uint8_t rw, uint8_t port, uint8_t data, uint16_t pc) {
	io90_log[io90_idx & 31] = { rw, port, data, pc };
	io90_idx++;
}



#define RAM			(MEMORY_BASE + RAM_BASE)
#define BASICROM	(MEMORY_BASE + BASICROM_BASE)
#define EXTROM		(MEMORY_BASE + EXTROM_BASE)
#define CGROM1		(MEMORY_BASE + CGROM1_BASE)
#define KANJIROM	(MEMORY_BASE + KANJIROM_BASE)
#define VOICEROM	(MEMORY_BASE + VOICEROM_BASE)
#define SYSROM2		(MEMORY_BASE + SYSROM2_BASE)
#define EmptyRAM	(MEMORY_BASE + EmptyRAM_BASE)

void MEMORY::initialize()
{
	memset(RAM, 0, RAM_SIZE);
	memset(EmptyRAM, 0xff, EmptyRAM_SIZE);
	memset(MEMORY_BASE, 0xff, sizeof(MEMORY_BASE));
	FILEIO* fio = new FILEIO();

#if defined(_PC6001)
	if(fio->Fopen(create_local_path(_T("BASICROM.60")), FILEIO_READ_BINARY)) {
		fio->Fread(BASICROM, 0x4000, 1);
		fio->Fclose();
	}
	if(fio->Fopen(create_local_path(_T("CGROM60.60")), FILEIO_READ_BINARY)) {
		fio->Fread(CGROM1, 0x1000, 1);
		fio->Fclose();
	}
#elif defined(_PC6001MK2)
	if(fio->Fopen(create_local_path(_T("BASICROM.62")), FILEIO_READ_BINARY)) {
		fio->Fread(BASICROM, 0x8000, 1);
		fio->Fclose();
	}
	if(fio->Fopen(create_local_path(_T("CGROM60.62")), FILEIO_READ_BINARY)) {
		fio->Fread(CGROM1, 0x2000, 1);
		fio->Fclose();
	}
	if(fio->Fopen(create_local_path(_T("CGROM60m.62")), FILEIO_READ_BINARY)) {
		fio->Fread(CGROM1 + 0x2000, 0x2000, 1);
		fio->Fclose();
	}
	if(fio->Fopen(create_local_path(_T("KANJIROM.62")), FILEIO_READ_BINARY)) {
		fio->Fread(KANJIROM, 0x8000, 1);
		fio->Fclose();
	}
	if(fio->Fopen(create_local_path(_T("VOICEROM.62")), FILEIO_READ_BINARY)) {
		fio->Fread(VOICEROM, 0x4000, 1);
		fio->Fclose();
	}
#elif defined(_PC6601)
	if(fio->Fopen(create_local_path(_T("BASICROM.66")), FILEIO_READ_BINARY)) {
		fio->Fread(BASICROM, 0x8000, 1);
		fio->Fclose();
	}
	if(fio->Fopen(create_local_path(_T("CGROM60.66")), FILEIO_READ_BINARY)) {
		fio->Fread(CGROM1, 0x2000, 1);
		fio->Fclose();
	}
	if(fio->Fopen(create_local_path(_T("CGROM66.66")), FILEIO_READ_BINARY)) {
		fio->Fread(CGROM1 + 0x2000, 0x2000, 1);
		fio->Fclose();
	}
	if(fio->Fopen(create_local_path(_T("KANJIROM.66")), FILEIO_READ_BINARY)) {
		fio->Fread(KANJIROM, 0x8000, 1);
		fio->Fclose();
	}
	if(fio->Fopen(create_local_path(_T("VOICEROM.66")), FILEIO_READ_BINARY)) {
		fio->Fread(VOICEROM, 0x4000, 1);
		fio->Fclose();
	}
#elif defined(_PC6001MK2SR) || defined(_PC6601SR)
	if(fio->Fopen(create_local_path(_T("SYSTEMROM1.68")), FILEIO_READ_BINARY)) {
		fio->Fread(BASICROM, 0x10000, 1);
		fio->Fclose();
	}
	if(fio->Fopen(create_local_path(_T("SYSTEMROM2.68")), FILEIO_READ_BINARY)) {
		fio->Fread(SYSROM2, 0x10000, 1);
		fio->Fclose();
	}
	if(fio->Fopen(create_local_path(_T("CGROM68.68")), FILEIO_READ_BINARY)) {
		fio->Fread(CGROM1, 0x4000, 1);
		fio->Fclose();
	}
#endif
	delete fio;
	register_vline_event(this);
}

void MEMORY::reset()
{
	if(!inserted) {
#ifdef _PC6001
		EXTROM1 = RAM + 0x4000;
		EXTROM2 = RAM + 0x6000;
#else
		EXTROM1 = EmptyRAM;
		EXTROM2 = EmptyRAM;
#endif
		FILEIO* fio = new FILEIO();
#if defined(_PC6001)
		const _TCHAR* ext_name = _T("EXTROM.60");
#elif defined(_PC6001MK2)
		const _TCHAR* ext_name = _T("EXTROM.62");
#elif defined(_PC6601)
		const _TCHAR* ext_name = _T("EXTROM.66");
#else
		const _TCHAR* ext_name = _T("EXTROM.68");
#endif
		if(fio->Fopen(create_local_path(ext_name), FILEIO_READ_BINARY)) {
			fio->Fread(EXTROM, 0x4000, 1);
			fio->Fclose();
			EXTROM1 = EXTROM;
			EXTROM2 = EXTROM + 0x2000;
			inserted = true;
		}
		delete fio;
	}
	memset(RAM, 0, RAM_SIZE);
	memset(EmptyRAM, 0xff, EmptyRAM_SIZE);
	CGROM = CGROM1;
	VRAM = RAM;
	CGSW93 = CRTKILL = 0;

	portB0 = 0x00;
	portC0 = 0x00;
	portC1 = 0x00;
#ifdef _PC6001
	if(d_sub) d_sub->write_signal(SIG_SUB_N60_MODE, 1, 1);
#else
	if(d_sub) d_sub->write_signal(SIG_SUB_N60_MODE, 0, 1);
#endif

	portC2 = 0x00;
	portC3 = 0x00;
	portC8 = 0x00;
	portC9 = 0x00;
	portCA = 0x00;
//	portF0 = 0x11;
//	portF0 = 0x05;
//	portF1 = 0xdd;
//	portF2 = 0x00;
	portF0 = 0x71; // PC6001V INIT_RF0 準拠
	portF1 = 0xdd; // PC6001V INIT_RF1 準拠
	portF2 = 0x50; // PC6001V INIT_RF2 準拠
	portC8 = 0x00;
	portC9 = 0x00;
	portCA = 0x00;

	for(int i = 0; i < 16; i++) {
		port40[i] = i;
		port50[i] = 0;
		port60[i] = i;
	}
#if defined(_PC6001MK2SR) || defined(_PC6601SR)
	static_cast<VM*>(vm)->sr_mode = 1;
#else
	static_cast<VM*>(vm)->sr_mode = 0;
#endif
	update_bank();
	update_palette();
}

void MEMORY::update_bank()
{
#if defined(_PC6001)
	const uint8_t* init_banks[4] = {
		BASICROM,
		BASICROM + 0x2000,
		EXTROM1,
		(CGSW93 && !inserted) ? CGROM1 : EXTROM2
	};
	for(int i = 0; i < 4; i++) {
		read_bank[i] = const_cast<uint8_t*>(init_banks[i]);
	}
	for(int i = 4; i < 8; i++) {
		read_bank[i] = RAM + i * 0x2000;
	}
	for(int i = 0; i < 8; i++) {
		write_bank[i] = RAM + i * 0x2000;
		write_enable[i] = (i >= 4) || (i >= 2 && !inserted);
	}
#else
#if defined(_PC6001MK2SR) || defined(_PC6601SR)
	if(static_cast<VM*>(vm)->sr_mode) {
		for(int blk = 0; blk < 4; blk++) {
			int b0 = blk * 2;
			int b1 = blk * 2 + 1;
			read_bank[b0] = BASICROM + ((port60[b0] & 0x0f) * 0x2000);
			read_bank[b1] = BASICROM + ((port60[b1] & 0x0f) * 0x2000);
			write_bank[b0] = RAM + b0 * 0x2000;
			write_bank[b1] = RAM + b1 * 0x2000;
			write_enable[b0] = true;
			write_enable[b1] = true;
		}
		return;
	}
#endif
	uint8_t* kptr0 = (portC2 & 0x01) ? (KANJIROM + ((portC2 & 0x02) ? 0x4000 : 0x0000)) : VOICEROM;
	uint8_t* kptr1 = kptr0 + 0x2000;
	uint8_t* erom0 = inserted ? EXTROM2 : EmptyRAM;
	uint8_t* erom1 = inserted ? EXTROM1 : EmptyRAM;

	uint8_t nibbles[4] = {
		(uint8_t)(portF0 & 0x0f),
		(uint8_t)((portF0 >> 4) & 0x0f),
		(uint8_t)(portF1 & 0x0f),
		(uint8_t)((portF1 >> 4) & 0x0f)
	};

	for(int blk = 0; blk < 4; blk++) {
		int b0 = blk * 2;
		int b1 = blk * 2 + 1;
		uint8_t* brom0 = (blk & 1) ? (BASICROM + 0x4000) : BASICROM;
		uint8_t* brom1 = brom0 + 0x2000;

		switch(nibbles[blk]) {
		case 0x00: read_bank[b0] = EmptyRAM;         read_bank[b1] = EmptyRAM;         break;
		case 0x01: read_bank[b0] = brom0;            read_bank[b1] = brom1;            break;
		case 0x02: read_bank[b0] = kptr0;            read_bank[b1] = kptr1;            break;
		case 0x03: read_bank[b0] = erom0;            read_bank[b1] = erom0;            break;
		case 0x04: read_bank[b0] = erom1;            read_bank[b1] = erom1;            break;
		case 0x05: read_bank[b0] = kptr0;            read_bank[b1] = brom1;            break;
		case 0x06: read_bank[b0] = brom0;            read_bank[b1] = kptr1;            break;
		case 0x07: read_bank[b0] = erom1;            read_bank[b1] = erom0;            break;
		case 0x08: read_bank[b0] = erom0;            read_bank[b1] = erom1;            break;
		case 0x09: read_bank[b0] = erom0;            read_bank[b1] = brom1;            break;
		case 0x0a: read_bank[b0] = brom0;            read_bank[b1] = erom0;            break;
		case 0x0b: read_bank[b0] = erom1;            read_bank[b1] = kptr1;            break;
		case 0x0c: read_bank[b0] = kptr0;            read_bank[b1] = erom1;            break;
		case 0x0d: read_bank[b0] = RAM + b0 * 0x2000; read_bank[b1] = RAM + b1 * 0x2000; break;
		case 0x0e: read_bank[b0] = RAM + b0 * 0x2000; read_bank[b1] = RAM + b1 * 0x2000; break;
		case 0x0f: read_bank[b0] = EmptyRAM;         read_bank[b1] = EmptyRAM;         break;
		}
	}

	if(CGSW93 && !(portF0 & 0x0c)) {
		read_bank[3] = CGROM1;
	}

	// Write bank selection (port F2) — PC6001V (MEM62::SetMemBlockW) 準拠
	for(int blk = 0; blk < 4; blk++) {
		uint8_t wsel = (portF2 >> (blk * 2)) & 0x03;
		int b0 = blk * 2;
		int b1 = blk * 2 + 1;
		if(wsel & 0x01) {
			// 1 (01): 内部RAM書き込み可 / 3 (11): 内部・外部RAM両方書き込み可
			write_bank[b0] = RAM + b0 * 0x2000;
			write_bank[b1] = RAM + b1 * 0x2000;
			write_enable[b0] = true;
			write_enable[b1] = true;
		} else {
			// 0 (00): 書き込み禁止 / 2 (10): 外部カートリッジRAMのみ（未装着時は禁止）
			write_bank[b0] = EmptyRAM;
			write_bank[b1] = EmptyRAM;
			write_enable[b0] = false;
			write_enable[b1] = false;
		}
	}
#if 0
	for(int blk = 0; blk < 4; blk++) {
		uint8_t wsel = (portF2 >> (blk * 2)) & 0x03;
		int b0 = blk * 2;
		int b1 = blk * 2 + 1;
		if(wsel == 1 || wsel == 3) {
			write_bank[b0] = RAM + b0 * 0x2000;
			write_bank[b1] = RAM + b1 * 0x2000;
			write_enable[b0] = true;
			write_enable[b1] = true;
		} else {
			write_bank[b0] = EmptyRAM;
			write_bank[b1] = EmptyRAM;
			write_enable[b0] = false;
			write_enable[b1] = false;
		}
	}
#endif
#endif
}

void MEMORY::update_palette()
{
	// Standard 15-color PC-6001mkII / 6601 palette (RGB)
	static const uint8_t pal_rgb[16][3] = {
		{   0,   0,   0 }, // 0: Black / Transparent
		{ 255, 170,   0 }, // 1: Orange
		{   0, 255, 170 }, // 2: Blue-Green
		{ 170, 255,   0 }, // 3: Yellow-Green
		{   0,   0, 255 }, // 4: Blue
		{ 255,   0, 170 }, // 5: Violet
		{   0, 170, 255 }, // 6: Sky Blue
		{ 170, 170, 170 }, // 7: Gray
		{   0,   0,   0 }, // 8: Black
		{ 255,   0,   0 }, // 9: Red
		{   0, 255,   0 }, // 10: Green
		{ 255, 255,   0 }, // 11: Yellow
		{   0,   0, 170 }, // 12: Dark Blue
		{ 255,   0, 255 }, // 13: Magenta
		{   0, 255, 255 }, // 14: Cyan
		{ 255, 255, 255 }, // 15: White
	};

	for(int i = 0; i < 16; i++) {
		int c = port40[i] & 0x0f;
		palette_pc[i] = RGB_COLOR(pal_rgb[c][0], pal_rgb[c][1], pal_rgb[c][2]);
	}
}

void MEMORY::write_data8(uint32_t addr, uint32_t data)
{
	int bank = (addr >> 13) & 7;
	if(write_enable[bank]) {
		write_bank[bank][addr & 0x1fff] = data;
	}
}

uint32_t MEMORY::read_data8(uint32_t addr)
{
	int bank = (addr >> 13) & 7;
	return read_bank[bank][addr & 0x1fff];
}

void MEMORY::write_data8w(uint32_t addr, uint32_t data, int *wait)
{
	*wait = addr < 0x8000 ? 1 : 0;
	write_data8(addr, data);
}

uint32_t MEMORY::read_data8w(uint32_t addr, int *wait)
{
	*wait = addr < 0x8000 ? 1 : 0;
	return read_data8(addr);
}

uint32_t MEMORY::fetch_op(uint32_t addr, int *wait)
{
	*wait = 1;
	return read_data8(addr);
}

void MEMORY::write_io8(uint32_t addr, uint32_t data)
{
#ifdef _PC6001
	if((addr & 0xff) == 0x00) {
		// PC-6001 Memory Map Control
		update_bank();
	}
	return;
#else
	uint8_t port = addr & 0xff;

	if(port >= 0x40 && port <= 0x4f) {
		port40[port & 0x0f] = data;
		update_palette();
		return;
	}
	if(port >= 0x50 && port <= 0x5f) {
		port50[port & 0x0f] = data;
		return;
	}
	if(port >= 0x60 && port <= 0x6f) {
		port60[port & 0x0f] = data;
		update_bank();
		return;
	}

	switch(port) {
	case 0x90:
	case 0x91:
	case 0x92:
	case 0x93:
		record_io90(0, port, data, d_cpu ? (uint16_t)d_cpu->get_pc() : 0xffff);
		break;
	case 0xb0:
		portB0 = data;
		if(d_timer) {
			d_timer->set_portB0(data);
		}
		if(d_sub) {
			static_cast<SUB*>(d_sub)->set_relay((data & 0x08) != 0);
		}
		break;
	case 0xc0:
		portC0 = data;
		break;
	case 0xc1:
		portC1 = data;
		if(d_sub) {
			d_sub->write_signal(SIG_SUB_N60_MODE, (data & 0x02) ? 1 : 0, 1);
		}
#if defined(_PC6001MK2SR) || defined(_PC6601SR)
		static_cast<VM*>(vm)->sr_mode = (data & 0x08) ? 0 : 1;
		update_bank();
#endif
		break;
	case 0xc2:
		portC2 = data;
		update_bank();
		break;
	case 0xc3:
		portC3 = data;
		break;
	case 0xc8:
		portC8 = data;
		break;
	case 0xc9:
		portC9 = data;
		break;
	case 0xca:
		portCA = data;
		break;
	case 0xf0:
		portF0 = data;
		update_bank();
		if(data == 0xdd && d_cpu && d_cpu->get_pc() >= 0xf990 && d_cpu->get_pc() < 0xfe00) {
			static int f0_cnt = 0;
			if(f0_cnt < 2) {
				f0_cnt++;
				FILEIO* f = new FILEIO();
				if(f->Fopen(_T("/storage/emulated/0/Download/emulator/pc6001mk2ROM/boot_jump.txt"),
				            (f0_cnt == 1) ? FILEIO_WRITE_BINARY : FILEIO_READ_WRITE_BINARY)) {
					if(f0_cnt > 1) f->Fseek(0, FILEIO_SEEK_END);
					char line[2048];
					uint16_t start_addr = RAM[0xf8e3] | (RAM[0xf8e4] << 8);
					uint16_t end_addr   = RAM[0xf8e5] | (RAM[0xf8e6] << 8);
					uint16_t exec_addr  = RAM[0xf8e7] | (RAM[0xf8e8] << 8);
					int pos = snprintf(line, sizeof(line),
						"#%d PC=%04X start=%04X end=%04X exec=%04X\nCODE @exec:",
						f0_cnt, (uint16_t)d_cpu->get_pc(), start_addr, end_addr, exec_addr);
					for(int i = 0; i < 64 && pos < (int)sizeof(line) - 8; i++) {
						pos += snprintf(line + pos, sizeof(line) - pos, " %02X", RAM[(exec_addr + i) & 0xffff]);
					}
					pos += snprintf(line + pos, sizeof(line) - pos, "\n");
					f->Fwrite(line, strlen(line), 1);
					f->Fclose();
				}
				delete f;
			}
		}
		break;
	case 0xf1:
		portF1 = data;
		update_bank();
		break;
	case 0xf2:
		portF2 = data;
		update_bank();
		break;
	}
#endif
}

uint32_t MEMORY::read_io8(uint32_t addr)
{
	uint8_t port = addr & 0xff;
	if(port >= 0x40 && port <= 0x4f) return port40[port & 0x0f];
	if(port >= 0x60 && port <= 0x6f) return port60[port & 0x0f];

	switch(port) {
#if defined(_PC6001MK2)
	case 0x90:
	case 0x91:
	case 0x93:
		record_io90(1, port, 0xff, d_cpu ? (uint16_t)d_cpu->get_pc() : 0xffff);
		return 0xff;
	case 0x92:
		record_io90(1, port, 0xa8, d_cpu ? (uint16_t)d_cpu->get_pc() : 0xffff);
		return 0xa8;
#endif
	case 0xb0: return portB0;
	case 0xc0: return portC0;
	case 0xc1: return portC1;
	case 0xc2: return portC2;
	case 0xc3: return portC3;
	case 0xf0: return portF0;
	case 0xf1: return portF1;
	case 0xf2: return portF2;
	}
	return 0xff;
}

void MEMORY::write_io8w(uint32_t addr, uint32_t data, int* wait)
{
	*wait = (addr & 0xf0) == 0xa0 ? 1 : 0;
	write_io8(addr, data);
}

uint32_t MEMORY::read_io8w(uint32_t addr, int* wait)
{
	*wait = (addr & 0xf0) == 0xa0 ? 1 : 0;
	return read_io8(addr);
}

#define EVENT_HBLANK	1

void MEMORY::event_vline(int v, int clock)
{
	if(!CRTKILL) {
		if(v < 200) {
			d_cpu->write_signal(SIG_CPU_BUSREQ, 1, 1);
			register_event_by_clock(this, EVENT_HBLANK, (uint64_t)((double)CPU_CLOCKS / FRAMES_PER_SEC / LINES_PER_FRAME * 296 / 455), false, NULL);
		}
	}
#if defined(_PC6601) || defined(_PC6001MK2SR) || defined(_PC6601SR)
	if(v == 200 && d_timer) {
		d_timer->write_signal(SIG_TIMER_IRQ_VRTC, 1, 1);
	}
#endif
}

void MEMORY::event_callback(int event_id, int err)
{
	if(event_id == EVENT_HBLANK) {
		d_cpu->write_signal(SIG_CPU_BUSREQ, 0, 0);
	}
}

void MEMORY::write_signal(int id, uint32_t data, uint32_t mask)
{
	if(id == SIG_MEMORY_PIO_PORT_C) {
		CGSW93 = (data & 4) ? 0 : 1;
		CRTKILL = (data & 2) ? 0 : 1;
		if(CRTKILL) {
			d_cpu->write_signal(SIG_CPU_BUSREQ, 0, 0);
		}
#ifndef _PC6001
		update_bank();
#endif
	}
}

void MEMORY::open_cart(const _TCHAR* file_path)
{
	FILEIO* fio = new FILEIO();
	if(fio->Fopen(file_path, FILEIO_READ_BINARY)) {
		memset(EXTROM, 0xff, 0x4000);
		int size = fio->Fread(EXTROM, 1, 0x4000);
		if(size > 0 && size <= 0x2000) {
			memcpy(EXTROM + 0x2000, EXTROM, 0x2000);
		}
		fio->Fclose();
		EXTROM1 = EXTROM;
		EXTROM2 = EXTROM + 0x2000;
		inserted = true;
	} else {
#ifdef _PC6001
		EXTROM1 = RAM + 0x4000;
		EXTROM2 = RAM + 0x6000;
#else
		EXTROM1 = EmptyRAM;
		EXTROM2 = EmptyRAM;
#endif
		inserted = false;
	}
	delete fio;
	update_bank();
}

void MEMORY::close_cart()
{
#ifdef _PC6001
	EXTROM1 = RAM + 0x4000;
	EXTROM2 = RAM + 0x6000;
#else
	EXTROM1 = EmptyRAM;
	EXTROM2 = EmptyRAM;
#endif
	inserted = false;
	update_bank();
}

void MEMORY::draw_screen()
{
#ifndef _PC6001
	static const uint16_t vram_head_n60[] = { 0xc000, 0xe000, 0x8000, 0xa000 };
	static const uint16_t vram_head_mk2[] = { 0x0000, 0x4000, 0x8000, 0xc000 };

	// PC-6001mkII ポート0xC1 正確なビット定義:
	// bit 0 (0x01): 1 = 80桁 / 640ドット, 0 = 40桁 / 320ドット
	// bit 1 (0x02): 1 = N60互換モード, 0 = N60m(mkII)モード
	// bit 2 (0x04): 1 = テキストモード, 0 = グラフィックモード (N60m時)
	// bit 3 (0x08): 1 = 縦20行(320ライン), 0 = 縦25行(400ライン)
	bool w80_mode = (portC1 & 0x01) ? true : false;
	bool n60_mode = (portC1 & 0x02) ? true : false;
	bool gfx_mode = (portC1 & 0x04) ? false : true;
	bool row25_mode = (portC1 & 0x08) ? false : true;

	// 429行目付近：元の VDG6 準拠の page 計算に戻す
	// B0=0x04 -> page=0 (0x0000), B0=0xF0 -> page=2 (0x8000), B0=0xF2 -> page=3 (0xC000)
	int page = (((~portB0 & 0x04) | (portB0 & 0x02)) >> 1) & 3;

#if defined(_PC6001MK2SR) || defined(_PC6601SR)
	if(static_cast<VM*>(vm)->sr_mode) {
		uint32_t sr_vram_ofs = ((portC8 & 0x0f) << 12);
		bool sr_gfx = (portC8 & 0x80) ? true : false;
		if(sr_gfx) {
			// SR 640x200 16-color bitmap mode (2 pixels per byte)
			for(int y = 0; y < 200; y++) {
				scrntype_t* d0 = emu->get_screen_buffer(y * 2);
				scrntype_t* d1 = emu->get_screen_buffer(y * 2 + 1);
				if(!d0 || !d1) continue;
				uint8_t* src = RAM + ((sr_vram_ofs + y * 320) & 0xffff);
				for(int x = 0; x < 320; x++) {
					uint8_t b = src[x];
					scrntype_t c0 = palette_pc[(b >> 4) & 0x0f];
					scrntype_t c1 = palette_pc[b & 0x0f];
					d0[x * 2]     = d1[x * 2]     = c0;
					d0[x * 2 + 1] = d1[x * 2 + 1] = c1;
				}
			}
			return;
		}
	}
#endif

	if(n60_mode) {
		// N60 Compatible Mode: portB0 の bit2, bit1 で 8KB 単位のページを選択
		// B0=0xF0 -> 0xC000, B0=0xF2 -> 0xE000, B0=0xF4 -> 0x8000, B0=0xF6 -> 0xA000 (または 0x0000/0x2000)
		static const uint16_t vram_head_n60_tbl[] = { 0xc000, 0xe000, 0x8000, 0xa000 };
		int n60_page = (portB0 >> 1) & 3;
		uint8_t* vbase = RAM + vram_head_n60_tbl[n60_page];
		uint8_t mode_attr = vbase[0];
		bool is_ag = (mode_attr & 0x80) ? true : false;
		uint8_t css = (mode_attr & 0x02) ? 1 : 0;

		for(int y = 0; y < SCREEN_HEIGHT; y++) {
			scrntype_t* dest = emu->get_screen_buffer(y);
			if(dest) memset(dest, 0, SCREEN_WIDTH * sizeof(scrntype_t));
		}

		if(!is_ag) {
			// N60 Text / Semi-graphics (32x16 chars, 8x12 font -> 16x24 on 640x400)
			const uint8_t* font = CGROM1;
			for(int row = 0; row < 16; row++) {
				for(int col = 0; col < 32; col++) {
					uint8_t attr = vbase[row * 32 + col];
					uint8_t ch = vbase[0x200 + row * 32 + col];
					bool inv = (attr & 0x01) ? true : false;
					scrntype_t fg = palette_pc[css ? 10 : 15];
					scrntype_t bg = palette_pc[0];
					if(inv) { scrntype_t tmp = fg; fg = bg; bg = tmp; }

					for(int py = 0; py < 12; py++) {
						uint8_t pat = font[ch * 16 + py];
						int sy = 8 + (row * 12 + py) * 2;
						scrntype_t* d0 = emu->get_screen_buffer(sy);
						scrntype_t* d1 = emu->get_screen_buffer(sy + 1);
						if(!d0 || !d1) continue;
						for(int px = 0; px < 8; px++) {
							scrntype_t c = (pat & (0x80 >> px)) ? fg : bg;
							int sx = 64 + (col * 8 + px) * 2;
							d0[sx] = d0[sx + 1] = d1[sx] = d1[sx + 1] = c;
						}
					}
				}
			}
		} else {
			// N60 Graphics (256x192 2-color or 128x192 4-color)
			bool is_2col = ((mode_attr & 0x1c) == 0x1c);
			uint8_t* gbase = vbase + 0x200;
			for(int y = 0; y < 192; y++) {
				int sy = 8 + y * 2;
				scrntype_t* d0 = emu->get_screen_buffer(sy);
				scrntype_t* d1 = emu->get_screen_buffer(sy + 1);
				if(!d0 || !d1) continue;
				for(int bx = 0; bx < 32; bx++) {
					uint8_t b = gbase[y * 32 + bx];
					if(is_2col) {
						scrntype_t fg = palette_pc[css ? 15 : 10];
						scrntype_t bg = palette_pc[0];
						for(int px = 0; px < 8; px++) {
							scrntype_t c = (b & (0x80 >> px)) ? fg : bg;
							int sx = 64 + (bx * 8 + px) * 2;
							d0[sx] = d0[sx + 1] = d1[sx] = d1[sx + 1] = c;
						}
					} else {
						static const uint8_t ctab[2][4] = { { 10, 11, 4, 9 }, { 15, 14, 13, 1 } };
						for(int px = 0; px < 4; px++) {
							uint8_t ci = (b >> (6 - px * 2)) & 3;
							scrntype_t c = palette_pc[ctab[css][ci]];
							int sx = 64 + (bx * 8 + px * 2) * 2;
							d0[sx] = d0[sx + 1] = d0[sx + 2] = d0[sx + 3] = c;
							d1[sx] = d1[sx + 1] = d1[sx + 2] = d1[sx + 3] = c;
						}
					}
				}
			}
		}
	} else {
		// N60m (mk2) Mode — PC6001V (VDG62 / PCZ80_07) 準拠
		bool char_mode  = (portC1 & 0x04) ? true : false; // bit 2: 1=テキスト, 0=グラフィック
		bool graph_mode = (portC1 & 0x08) ? true : false; // bit 3: 1=160x200(15色), 0=320x200(4色)
		uint8_t css1 =  portC0       & 1;
		uint8_t css2 = (portC0 >> 1) & 1;
		uint8_t css3 = (portC0 >> 2) & 1;

		// B0=0x04 (bit7=0) -> 0x0000, B0=0xF0/0xF4 (bit7=1, bit1=0) -> 0x8000, B0=0xF2/0xF6 (bit7=1, bit1=1) -> 0xC000
		uint16_t attr_base = (((~portB0 & 0x04) | (portB0 & 0x02)) << 13) & 0xffff;
		if((portB0 & 0x80) && attr_base == 0x0000) {
			attr_base = 0x8000;
		}

		static const uint8_t col_cg2[2][16] = {
			{  0,  4,  1,  5,  2,  6,  3,  7,  8, 12,  9, 13, 10, 14, 11, 15 },
			{ 10, 11, 12,  9, 15, 14, 13,  1, 10, 11, 12,  9, 15, 14, 13,  1 }
		};

		if(char_mode) {
			// N60m キャラクタモード: 40桁 x 20行、フォント 8x10ドット (640x400に2倍拡大)
			const uint8_t* font = CGROM1 + 0x2000;
			uint16_t txt_base = (attr_base + 0x0400) & 0xffff;
			uint16_t atr_base = attr_base;

			for(int y = 0; y < SCREEN_HEIGHT; y++) {
				scrntype_t* dest = emu->get_screen_buffer(y);
				if(dest) memset(dest, 0, SCREEN_WIDTH * sizeof(scrntype_t));
			}

			for(int row = 0; row < 20; row++) {
				for(int col = 0; col < 40; col++) {
					uint8_t ch   = RAM[(txt_base + row * 40 + col) & 0xffff];
					uint8_t attr = RAM[(atr_base + row * 40 + col) & 0xffff];
					uint8_t fg_idx = attr & 0x0f;
					uint8_t bg_idx = ((attr >> 4) & 0x07) | (css2 << 3);
					if((fg_idx == 0 || fg_idx == 8) && (bg_idx == 0 || bg_idx == 8)) {
						fg_idx = 15;
					}
					scrntype_t fg = palette_pc[fg_idx];
					scrntype_t bg = palette_pc[bg_idx];

					uint16_t fofs = (ch + ((attr & 0x80) ? 256 : 0)) * 16;
					for(int py = 0; py < 10; py++) {
						uint8_t pat = font[fofs + py];
						int sy = (row * 10 + py) * 2;
						scrntype_t* d0 = emu->get_screen_buffer(sy);
						scrntype_t* d1 = emu->get_screen_buffer(sy + 1);
						if(!d0 || !d1) continue;
						for(int px = 0; px < 8; px++) {
							scrntype_t c = (pat & (0x80 >> px)) ? fg : bg;
							int sx = (col * 8 + px) * 2;
							d0[sx] = d0[sx + 1] = d1[sx] = d1[sx + 1] = c;
						}
					}
				}
			}
		} else {
			// N60m グラフィックモード: ATTR = attr_base, VRAM = attr_base + 0x2000
			uint16_t vram_base = (attr_base + 0x2000) & 0xffff;
			if(graph_mode) {
				// グラフィック モード3: 160x200 15色
				for(int y = 0; y < 200; y++) {
					scrntype_t* d0 = emu->get_screen_buffer(y * 2);
					scrntype_t* d1 = emu->get_screen_buffer(y * 2 + 1);
					if(!d0 || !d1) continue;
					for(int bx = 0; bx < 40; bx++) {
						uint8_t attr = RAM[(attr_base + y * 40 + bx) & 0xffff];
						uint8_t data = RAM[(vram_base + y * 40 + bx) & 0xffff];
						for(int i = 6, px = 0; i >= 0; i -= 2, px++) {
							uint8_t ci = (((data << 2) >> i) & 0x0c) | ((attr >> i) & 3);
							scrntype_t c = palette_pc[col_cg2[css3][ci]];
							int sx = (bx * 4 + px) * 4;
							d0[sx] = d0[sx + 1] = d0[sx + 2] = d0[sx + 3] = c;
							d1[sx] = d1[sx + 1] = d1[sx + 2] = d1[sx + 3] = c;
						}
					}
				}
			} else {
				// グラフィック モード4: 320x200 4色
				uint8_t c_base = (css2 << 3) | (css1 << 2);
				for(int y = 0; y < 200; y++) {
					scrntype_t* d0 = emu->get_screen_buffer(y * 2);
					scrntype_t* d1 = emu->get_screen_buffer(y * 2 + 1);
					if(!d0 || !d1) continue;
					for(int bx = 0; bx < 40; bx++) {
						uint8_t attr = RAM[(attr_base + y * 40 + bx) & 0xffff];
						uint8_t data = RAM[(vram_base + y * 40 + bx) & 0xffff];
						for(int i = 7, px = 0; i >= 0; i--, px++) {
							uint8_t ci = c_base | (((data << 1) >> i) & 2) | ((attr >> i) & 1);
							scrntype_t c = palette_pc[col_cg2[css3][ci]];
							int sx = (bx * 8 + px) * 2;
							d0[sx] = d0[sx + 1] = d1[sx] = d1[sx + 1] = c;
						}
					}
				}
			}
		}
	}
#if 1
	static int dbg_count = 0;
	static uint8_t prev_sig[6] = { 0xff, 0xff, 0xff, 0xff, 0xff, 0xff };
	uint8_t io92 = 0xa8;
	uint8_t cur_sig[6] = { portB0, portC1, portF0, portF1, portF2, io92 };
	bool changed = false;
	for(int i = 0; i < 6; i++) {
		if(cur_sig[i] != prev_sig[i]) {
			changed = true;
			prev_sig[i] = cur_sig[i];
		}
	}
	if(dbg_count < 50 && (dbg_count == 0 || changed)) {
		dbg_count++;
		uint8_t found[4] = { 0xff, 0xff, 0xff, 0xff };
		for(int i = 0; i < 0xfffd; i++) {
			if(RAM[i] == 0x48 && RAM[i + 1] == 0x6f && RAM[i + 2] == 0x77) {
				found[0] = (uint8_t)((i >> 8) & 0xff);
				found[1] = (uint8_t)(i & 0xff);
				found[2] = RAM[i + 3];
				found[3] = RAM[i + 4];
				break;
			}
		}
		uint16_t pc = d_cpu ? (uint16_t)d_cpu->get_pc() : 0xffff;
		char buf[4096];
		int pos = snprintf(buf, sizeof(buf),
			"SNAP #%d\n"
			"REGS PC=%04X B0=%02X C1=%02X F0=%02X F1=%02X F2=%02X IO92=%02X\n"
			"IO90 (cnt=%d):",
			dbg_count,
			pc, portB0, portC1, portF0, portF1, portF2, io92,
			io90_idx
		);
		int start = (io90_idx > 32) ? (io90_idx - 32) : 0;
		for(int i = start; i < io90_idx && pos < (int)sizeof(buf) - 24; i++) {
			IoLog& e = io90_log[i & 31];
			pos += snprintf(buf + pos, sizeof(buf) - pos, " %c%02X:%02X@%04X", e.rw ? 'R' : 'W', e.port, e.data, e.pc);
		}
		pos += snprintf(buf + pos, sizeof(buf) - pos, "\n");

		// draw_screen() の snprintf の後に追加すると、PC周辺の機械語がそのままログに出ます
		pos += snprintf(buf + pos, sizeof(buf) - pos, "CODE @%04X:", pc);
		for(int i = -8; i < 16; i++) {
			pos += snprintf(buf + pos, sizeof(buf) - pos, " %02X", read_data8((pc + i) & 0xffff));
		}
		pos += snprintf(buf + pos, sizeof(buf) - pos, "\n");

		if(d_cpu) {
			_TCHAR reg_buf[512] = {0};
			d_cpu->get_debug_regs_info(reg_buf, sizeof(reg_buf) / sizeof(_TCHAR));
			pos += snprintf(buf + pos, sizeof(buf) - pos, "CPU:\n%s\n", (const char*)reg_buf);
			// "SP=" と "SP:" のどちらの表記にも対応してSPの値を取得
			const char* sp_ptr = strstr((const char*)reg_buf, "SP=");
			if(!sp_ptr) sp_ptr = strstr((const char*)reg_buf, "SP:");
			if(sp_ptr) {
				uint16_t sp = (uint16_t)strtoul(sp_ptr + 3, NULL, 16);
				pos += snprintf(buf + pos, sizeof(buf) - pos, "STACK @%04X:", sp);
				for(int i = 0; i < 16; i++) {
					pos += snprintf(buf + pos, sizeof(buf) - pos, " %02X", read_data8((sp + i) & 0xffff));
				}
				pos += snprintf(buf + pos, sizeof(buf) - pos, "\n");
			}
		}

		// memory.cpp の draw_screen() のデバッグ出力（SNAP）に追加
		uint16_t txt_addr = 0xffff;
		for(int i = 0; i < 0xfff0; i++) {
			if((RAM[i] == 'P' && RAM[i+1] == 'C' && RAM[i+2] == '-') ||
			   (RAM[i] == 'S' && RAM[i+1] == 'E' && RAM[i+2] == 'L') ||
			   (RAM[i] == 'H' && RAM[i+1] == 'o' && RAM[i+2] == 'w')) {
				txt_addr = (uint16_t)i;
				break;
			}
		}
		pos += snprintf(buf + pos, sizeof(buf) - pos, "TXT_ADDR=%04X portB0=%02X portC1=%02X\n", txt_addr, portB0, portC1);

		if(txt_addr != 0xffff) {
			pos += snprintf(buf + pos, sizeof(buf) - pos, "VRAM_DUMP @0400:\n");
			for(int r = 0; r < 16 && pos < (int)sizeof(buf) - 64; r++) {
				pos += snprintf(buf + pos, sizeof(buf) - pos, "%04X:", 0x0400 + r * 32);
				for(int c = 0; c < 32; c++) {
					uint8_t ch = RAM[0x0400 + r * 32 + c];
					pos += snprintf(buf + pos, sizeof(buf) - pos, "%c", (ch >= 0x20 && ch <= 0x7e) ? ch : '.');
				}
				pos += snprintf(buf + pos, sizeof(buf) - pos, "\n");
			}
		}

		FILEIO* dfio = new FILEIO();
		uint32_t mode = (dbg_count == 1) ? FILEIO_WRITE_BINARY : FILEIO_READ_WRITE_BINARY;
		if(dfio->Fopen(_T("/storage/emulated/0/Download/emulator/pc6001mk2ROM/mk2_debug.txt"), mode)) {
			if(dbg_count > 1) {
				dfio->Fseek(0, FILEIO_SEEK_END);
			}
			dfio->Fwrite(buf, strlen(buf), 1);
			dfio->Fclose();
		}
		delete dfio;
	}
	#endif
}
#endif

#define STATE_VERSION	2

bool MEMORY::process_state(FILEIO* state_fio, bool loading)
{
	if(!state_fio->StateCheckUint32(STATE_VERSION)) return false;
	if(!state_fio->StateCheckInt32(this_device_id)) return false;
	state_fio->StateArray(RAM, RAM_SIZE, 1);
	state_fio->StateValue(CGSW93);
	state_fio->StateValue(CRTKILL);
	state_fio->StateValue(inserted);
	state_fio->StateValue(portB0);
	state_fio->StateValue(portC0);
	state_fio->StateValue(portC1);
	state_fio->StateValue(portC2);
	state_fio->StateValue(portC3);
	state_fio->StateValue(portC8);
	state_fio->StateValue(portC9);
	state_fio->StateValue(portCA);
	state_fio->StateValue(portF0);
	state_fio->StateValue(portF1);
	state_fio->StateValue(portF2);
	state_fio->StateArray(port40, sizeof(port40), 1);
	state_fio->StateArray(port50, sizeof(port50), 1);
	state_fio->StateArray(port60, sizeof(port60), 1);
	if(loading) {
		update_bank();
		update_palette();
	}
	return true;
}

