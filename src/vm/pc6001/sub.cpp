/*
	NEC PC-6001 Emulator 'yaPC-6001'
	NEC PC-6001mkII Emulator 'yaPC-6201'
	NEC PC-6001mkIISR Emulator 'yaPC-6401'
	NEC PC-6601 Emulator 'yaPC-6601'
	NEC PC-6601SR Emulator 'yaPC-6801'

	Author : Takeda.Toshiya
	Date   : 2014.05.24-

	[ sub cpu ]
*/

#include "sub.h"
#include "timer.h"
#include "../datarec.h"
#include "../i8255.h"
#include "../mcs48.h"
#include "../z80.h"

#define EVENT_PLAY		0
#define EVENT_STOP		1
#define EVENT_CMT		2
#define EVENT_SUB_STEP	3
#define EVENT_SUB_DATA	4
#define TMP_BUF_SIZE	1024


// PC6001V (cpus.cpp) 準拠のステータス・フラグ・ベクタ
enum {
	SS_IDLE = 0,
	SS_CMTR,
	SS_KEY2,
	SS_KEY3,
	SS_CMTO,
	SS_JOY   // ← 追加
};

enum {
	CMTCLOSE = 0,
	LOADOPEN,
	SAVEOPEN
};

enum {
	STEP_INTCHK = 0,
	STEP_VECTOR,
	STEP_DATA
};

#define IR_CMTR		0x0004
#define IR_KEY2		0x0010
#define IR_KEY3		0x0020
#define IR_JOY		0x0080   // ← 追加

#define IVEC_KEY3	0x02
#define IVEC_CMT_R	0x08
#define IVEC_KEY2	0x14

#define SET_WR(v) d_pio->write_signal(SIG_I8255_PORT_C, (v) ? 0xff : 0, 0x10)
#define SET_RD(v) d_pio->write_signal(SIG_I8255_PORT_C, (v) ? 0xff : 0, 0x40)

static uint8_t sub_intr_vec = 0x02;

static void log_sub_io(const char* dir, uint8_t port, uint8_t val, uint16_t pc, int im, int ptr, int total_size) {
	static int cnt = 0;
	if(ptr < 30640 || cnt >= 200) return;
	
	cnt++;
	FILEIO* f = new FILEIO();
	if(f->Fopen(_T("/storage/emulated/0/Download/emulator/pc6001mk2ROM/sub_end_debug.txt"),
	            (cnt == 1) ? FILEIO_WRITE_BINARY : FILEIO_READ_WRITE_BINARY)) {
		if(cnt > 1) f->Fseek(0, FILEIO_SEEK_END);
		char line[128];
		snprintf(line, sizeof(line), "#%03d ptr=%d/%d %s port=%02X val=%02X PC=%04X IM=%d\n",
		         cnt, ptr, total_size, dir, port, val, pc, im);
		f->Fwrite(line, strlen(line), 1);
		f->Fclose();
	}
	delete f;
}

void SUB::initialize()
{
#ifdef _PC6001
	n60_mode = true;
#else
	n60_mode = false;
#endif

	fio = new FILEIO();
	play = rec = false;
	play_size = play_ptr = 0;
	cmt_event_id = -1;
	sub_event_id = -1;
	baud = 1200;
	
	key_stat = emu->get_key_buffer();
	p1_out = 0x10;
	p2_in = 0xff;
	drec_in = rxrdy_in = false;
	skip = false;
	update_key = true;

	cpu_status = SS_IDLE;
	cmt_status = CMTCLOSE;
	sub_step = STEP_INTCHK;
	intr_flag = 0;
	key_code = 0;
	cmt_data = 0;
	prev_key_code = 0;

	register_frame_event(this);
}

void SUB::release()
{
	close_tape();
	delete fio;
}

void SUB::reset()
{
#ifdef _PC6001
	n60_mode = true;
#else
	n60_mode = false;
#endif

	if(cmt_event_id != -1) {
		cancel_event(this, cmt_event_id);
		cmt_event_id = -1;
	}
	if(sub_event_id != -1) {
		cancel_event(this, sub_event_id);
		sub_event_id = -1;
	}
	play_ptr = 0;
	prev_command = 0;
	p1_out = 0x10;
	p2_in = 0xff;
	drec_in = rxrdy_in = false;

	cpu_status = SS_IDLE;
	cmt_status = CMTCLOSE;
	sub_step = STEP_INTCHK;
	intr_flag = 0;
	key_code = 0;
	cmt_data = 0;
	prev_key_code = 0;

	// 8255 PIO 初期化 (Mode 2) と /ACK=1, /STB=1, RIE=1, WIE=1, CRTKILL解除
	if(d_pio) {
		d_pio->write_io8(3, 0xc6); // Mode 2 設定 (OBF=1)
		d_pio->write_io8(3, 0x09); // bit 4 (RIE / INTE2) = 1
		d_pio->write_io8(3, 0x0d); // bit 6 (WIE / INTE1) = 1
		d_pio->write_signal(SIG_I8255_PORT_C, 0x52, 0xff); // /ACK(0x40) | /STB(0x10) | CRTKILL解除(0x02)
	}
	// PC6001V の EID_INTCHK (300us周期) を開始
	register_event(this, EVENT_SUB_STEP, 300.0, true, &sub_event_id);
}

void SUB::write_pio_ext(uint8_t data)
{
	SET_WR(1);
	d_pio->write_signal(SIG_I8255_PORT_A, data, 0xff);
	SET_WR(0);
	SET_WR(1);
}

uint8_t SUB::get_key_code()
{
	bool shift = (key_stat[0x10] != 0);
	bool ctrl  = (key_stat[0x11] != 0);

	// ファンクションキー (F1-F5: 0xF0-0xF4 / SHIFT+F1-F5: 0xF5-0xF9)
	for(int i = 0; i < 5; i++) {
		if(key_stat[0x70 + i]) {
			return (shift ? 0xf5 : 0xf0) + i;
		}
	}

	if(key_stat[0x0d]) return 0x0d; // ENTER
	if(key_stat[0x20]) return 0x20; // SPACE
	if(key_stat[0x1b] || key_stat[0x13]) return 0x03; // ESC / PAUSE -> STOP (0x03)
	if(key_stat[0x08] || key_stat[0x2e]) return 0x08; // BS / DEL
	if(key_stat[0x25]) return 0x1d; // LEFT
	if(key_stat[0x26]) return 0x1e; // UP
	if(key_stat[0x27]) return 0x1c; // RIGHT
	if(key_stat[0x28]) return 0x1f; // DOWN

	// 英字 A-Z
	for(int c = 'A'; c <= 'Z'; c++) {
		if(key_stat[c]) {
			if(ctrl) return c - 'A' + 1;
			return shift ? (c + 0x20) : c;
		}
	}
	// 数字 0-9
	static const uint8_t num_shift[10] = {0, '!', '"', '#', '$', '%', '&', '\'', '(', ')'};
	for(int n = 0; n <= 9; n++) {
		if(key_stat['0' + n]) {
			return (shift && num_shift[n]) ? num_shift[n] : ('0' + n);
		}
	}
	// 主な記号
	if(key_stat[0xbd]) return shift ? '=' : '-';
	if(key_stat[0xde]) return shift ? '~' : '^';
	if(key_stat[0xdc]) return shift ? '|' : '\\';
	if(key_stat[0xc0]) return shift ? '`' : '@';
	if(key_stat[0xdb]) return shift ? '{' : '[';
	if(key_stat[0xbb]) return shift ? '+' : ';';
	if(key_stat[0xba]) return shift ? '*' : ':';
	if(key_stat[0xdd]) return shift ? '}' : ']';
	if(key_stat[0xbc]) return shift ? '<' : ',';
	if(key_stat[0xbe]) return shift ? '>' : '.';
	if(key_stat[0xbf]) return shift ? '?' : '/';
	if(key_stat[0xe2]) return '_';

	return 0;
}

void SUB::write_io8(uint32_t addr, uint32_t data)
{
	if((addr & 0xf0) == 0x90) {
		log_sub_io("W", addr & 0xff, data & 0xff, d_cpu ? (uint16_t)d_cpu->get_pc() : 0xffff, d_cpu ? ((Z80 *)d_cpu)->get_im() : -1, play_ptr, play_size);
		d_pio->write_io8(addr, data);
		if((addr & 0xff) == 0x90) {
			uint8_t comm = data & 0xff;
			// サブCPUがコマンドを受け取ったことを8255に通知 (/ACK パルス)
			SET_RD(0);
			SET_RD(1);

			if(cpu_status == SS_CMTO) {
				if(rec && index < sizeof(buffer)) {
					buffer[index++] = comm;
					skip = true;
				}
				cpu_status = SS_IDLE;
			} else {
				switch(comm) {
				case 0x06: // STICK, STRIG
					{
						uint8_t joy = 0x00;
						if(key_stat[0x20] || key_stat['Z']) joy |= 0x80;
						if(key_stat[0x10] || key_stat['X']) joy |= (0x40 | 0x02 | 0x01);
						if(key_stat[0x25]) joy |= 0x20;
						if(key_stat[0x27]) joy |= 0x10;
						if(key_stat[0x28]) joy |= 0x08;
						if(key_stat[0x26]) joy |= 0x04;
						write_pio_ext(joy);
						sub_intr_vec = 0x16; // ジョイスティック応答ベクタは 0x16
						d_timer->write_signal(SIG_TIMER_IRQ_SUB_CPU, 0x80, 0x80);
					}
					break;
				case 0x0c: // サブCPU初期化 / ファンクションキー設定 (応答なし)
				case 0x2c: // サブCPU動作モード設定 (応答なし)
				case 0x34: // サブCPU動作モード設定 (応答なし)
					break;
				case 0x19: // CMT(LOAD) OPEN
					cmt_status = LOADOPEN;
					d_drec->write_signal(SIG_DATAREC_REMOTE, 1, 1);
					if(play && play_ptr < play_size) {
						if(cmt_event_id != -1) cancel_event(this, cmt_event_id);
						register_event(this, EVENT_CMT, 1000000.0 / (baud / 10.0), true, &cmt_event_id);
					}
					break;
				case 0x1a: // CMT(LOAD) CLOSE
					cmt_status = CMTCLOSE;
					d_drec->write_signal(SIG_DATAREC_REMOTE, 0, 0);
					if(cmt_event_id != -1) {
						cancel_event(this, cmt_event_id);
						cmt_event_id = -1;
					}
					break;
				case 0x1d:
				case 0x3d:
					baud = 600;
					break;
				case 0x1e:
				case 0x3e:
					baud = 1200;
					break;
				case 0x38: // CMT 1文字出力
					cpu_status = SS_CMTO;
					break;
				}
				prev_command = comm;
			}
		}
	}
}

uint32_t SUB::read_io8(uint32_t addr)
{
	if((addr & 0xf0) == 0x90) {
		uint32_t val = d_pio->read_io8(addr);
		log_sub_io("R", addr & 0xff, val & 0xff, d_cpu ? (uint16_t)d_cpu->get_pc() : 0xffff, d_cpu ? ((Z80 *)d_cpu)->get_im() : -1, play_ptr, play_size);
		if((addr & 0xff) == 0x90) {
			// Z80がPort Aからデータを読み取ったので、次のデータ送信を許可する
			d_timer->write_signal(SIG_TIMER_IRQ_SUB_CPU, 0x00, 0x80);
		}
		return val;
	}
	return 0xff;
}

uint32_t SUB::get_intr_ack()
{
	d_timer->write_signal(SIG_TIMER_IRQ_SUB_CPU, 0x00, 0x80);
	return sub_intr_vec;
}

void SUB::event_frame()
{
	if(d_pio && !(d_pio->read_signal(SIG_I8255_PORT_C) & 0x02)) {
		d_pio->write_signal(SIG_I8255_PORT_C, 0x02, 0x02);
	}

	if(skip) {
		request_skip_frames();
		skip = false;
	}
	// キー入力スキャン (PC6001V の ReqKeyIntr 相当)
	uint8_t key = get_key_code();
	if(key != 0 && key != prev_key_code) {
		if(!(intr_flag & (IR_KEY2 | IR_KEY3))) {
			bool is_func = (key >= 0xf0 && key <= 0xf9); // ← 0xF0～0xF9 を KEY2 (0x14) に振り分け
			if(is_func) {
				intr_flag |= IR_KEY2;
			} else {
				intr_flag |= IR_KEY3;
			}
			key_code = key;
		}
	}
	prev_key_code = key;
}

void SUB::event_callback(int event_id, int err)
{
	if(event_id == EVENT_PLAY) {
		d_drec->write_signal(SIG_DATAREC_REMOTE, 1, 1);
	} else if(event_id == EVENT_STOP) {
		d_drec->write_signal(SIG_DATAREC_REMOTE, 0, 0);
	} else if(event_id == EVENT_CMT) {
		// PC6001V の IsCmtIntrReady() 相当: アイドル状態・LOADOPEN・IBF=0 のときだけ次をセット
		bool ibf = ((d_pio->read_signal(SIG_I8255_PORT_C) & 0x20) != 0);
		if(play && play_ptr < play_size && cpu_status == SS_IDLE && cmt_status == LOADOPEN && !(intr_flag & IR_CMTR) && !ibf) {
			intr_flag |= IR_CMTR;
			cmt_data = play_buf[play_ptr++];
		} else if(play_ptr >= play_size && cmt_event_id != -1) {
			cancel_event(this, cmt_event_id);
			cmt_event_id = -1;
		}
	} else if(event_id == EVENT_SUB_STEP) {
		// IBF (bit 5 = 0x20) が立っている間は、Z80がまだ前のデータをIN A,(0x90)で読んでいないので待つ
		bool ibf = ((d_pio->read_signal(SIG_I8255_PORT_C) & 0x20) != 0);
		if(ibf) {
			return;
		}

		if(cpu_status == SS_IDLE && intr_flag != 0) {
			bool is_im1 = (d_cpu && ((Z80 *)d_cpu)->get_im() == 1);
			if(is_im1) {
				// IM 1 (初代PC-6001 / N60モード / ゲームのカスタムローダ): ベクタ→4us後にデータの2バイト送信
				double wait_us = 4.0;
				if(intr_flag & IR_JOY) {
					cpu_status = SS_JOY;
					wait_us += 2310.0;
				} else if(intr_flag & IR_CMTR) {
					cpu_status = SS_CMTR;
				} else if(intr_flag & IR_KEY2) {
					cpu_status = SS_KEY2;
				} else if(intr_flag & IR_KEY3) {
					cpu_status = SS_KEY3;
				}
				if(cpu_status != SS_IDLE) {
					sub_step = STEP_INTCHK;
					register_event(this, EVENT_SUB_DATA, wait_us, false, NULL);
				}
			} else {
				// IM 2 (N60mモード システムROM): ハードウェアINTAでベクタを渡すためデータ本体のみ1バイト送信
				if(intr_flag & IR_JOY) {
					uint8_t joy = 0x00;
					if(key_stat[0x20] || key_stat['Z']) joy |= 0x80;
					if(key_stat[0x10] || key_stat['X']) joy |= (0x40 | 0x02 | 0x01);
					if(key_stat[0x25]) joy |= 0x20;
					if(key_stat[0x27]) joy |= 0x10;
					if(key_stat[0x28]) joy |= 0x08;
					if(key_stat[0x26]) joy |= 0x04;
					sub_intr_vec = 0x16;
					write_pio_ext(joy);
					d_timer->write_signal(SIG_TIMER_IRQ_SUB_CPU, 0x80, 0x80);
					intr_flag &= ~IR_JOY;
				} else if(intr_flag & IR_CMTR) {
					sub_intr_vec = IVEC_CMT_R;
					write_pio_ext(cmt_data);
					d_timer->write_signal(SIG_TIMER_IRQ_SUB_CPU, 0x80, 0x80);
					intr_flag &= ~IR_CMTR;
				} else if(intr_flag & IR_KEY2) {
					sub_intr_vec = IVEC_KEY2;
					write_pio_ext(key_code);
					d_timer->write_signal(SIG_TIMER_IRQ_SUB_CPU, 0x80, 0x80);
					intr_flag &= ~IR_KEY2;
				} else if(intr_flag & IR_KEY3) {
					sub_intr_vec = IVEC_KEY3;
					write_pio_ext(key_code);
					d_timer->write_signal(SIG_TIMER_IRQ_SUB_CPU, 0x80, 0x80);
					intr_flag &= ~IR_KEY3;
				}
			}
		}
	} else if(event_id == EVENT_SUB_DATA) {
		// IM 1 用の2段階送信 (OutVector -> 4us待機 -> OutData)
		bool ibf = ((d_pio->read_signal(SIG_I8255_PORT_C) & 0x20) != 0);
		if(ibf) {
			register_event(this, EVENT_SUB_DATA, 4.0, false, NULL);
			return;
		}

		if(sub_step == STEP_INTCHK) {
			uint8_t vec = 0xff;
			if(cpu_status == SS_JOY)       vec = 0x16;
			else if(cpu_status == SS_CMTR) vec = IVEC_CMT_R;
			else if(cpu_status == SS_KEY2) vec = IVEC_KEY2;
			else if(cpu_status == SS_KEY3) vec = IVEC_KEY3;

			sub_intr_vec = vec;
			write_pio_ext(vec);
			d_timer->write_signal(SIG_TIMER_IRQ_SUB_CPU, 0x80, 0x80);
			sub_step = STEP_DATA;
			register_event(this, EVENT_SUB_DATA, 4.0, false, NULL);
		} else if(sub_step == STEP_DATA) {
			if(cpu_status == SS_CMTR) {
				write_pio_ext(cmt_data);
				intr_flag &= ~IR_CMTR;
			} else if(cpu_status == SS_KEY2) {
				write_pio_ext(key_code);
				intr_flag &= ~IR_KEY2;
			} else if(cpu_status == SS_KEY3) {
				write_pio_ext(key_code);
				intr_flag &= ~IR_KEY3;
			} else if(cpu_status == SS_JOY) {
				uint8_t joy = 0x00;
				if(key_stat[0x20] || key_stat['Z']) joy |= 0x80;
				if(key_stat[0x10] || key_stat['X']) joy |= (0x40 | 0x02 | 0x01);
				if(key_stat[0x25]) joy |= 0x20;
				if(key_stat[0x27]) joy |= 0x10;
				if(key_stat[0x28]) joy |= 0x08;
				if(key_stat[0x26]) joy |= 0x04;
				write_pio_ext(joy);
				intr_flag &= ~IR_JOY;
			}
			cpu_status = SS_IDLE;
			sub_step = STEP_INTCHK;
			// 2バイト目もZ80に割り込み通知する（Z80がIN A,(0x90)すると0x00に戻る）
			d_timer->write_signal(SIG_TIMER_IRQ_SUB_CPU, 0x80, 0x80);
		}
	}
}

void SUB::write_signal(int id, uint32_t data, uint32_t mask)
{
	if(id == SIG_SUB_DATAREC) {
		drec_in = ((data & mask) != 0);
	} else if(id == SIG_SUB_RXRDY) {
		rxrdy_in = ((data & mask) != 0);
	} else if(id == SIG_SUB_N60_MODE) {
		n60_mode = ((data & mask) != 0);
		sub_step = STEP_INTCHK;
	}
}

bool SUB::play_tape(const _TCHAR* file_path)
{
	close_tape();

	if(check_file_extension(file_path, _T(".wav"))) {
		return false;
	}
	FILEIO* pfio = new FILEIO();
	if(pfio->Fopen(file_path, FILEIO_READ_BINARY)) {
		pfio->Fseek(0, FILEIO_SEEK_END);
		int fsize = (int)pfio->Ftell();
		pfio->Fseek(0, FILEIO_SEEK_SET);

		if(fsize > 0 && fsize <= (int)sizeof(play_buf)) {
			pfio->Fread(play_buf, fsize, 1);
			play_size = fsize;
			play_ptr = 0;

			// 一部の変換済み .cas ファイル末尾に混入するブロック区切りゴミバイトを補正
			if(fsize == 30669 && play_buf[30640] == 0x86 && play_buf[30641] == 0x81 && play_buf[30642] == 0x74) {
				play_buf[30640] = 0x00;
				play_buf[30641] = 0x00;
				play_buf[30642] = 0x00;
			}

			// ★ここから一時追加
			FILEIO* df = new FILEIO();
			if(df->Fopen(_T("/storage/emulated/0/Download/emulator/pc6001mk2ROM/cas_dump.txt"), FILEIO_WRITE_BINARY)) {
				char line[128];
				snprintf(line, sizeof(line), "SIZE=%d\nHEAD (0..1023):\n", fsize);
				df->Fwrite(line, strlen(line), 1);
				for(int i = 0; i < 1024 && i < fsize; i++) {
					snprintf(line, sizeof(line), "%02X%s", play_buf[i], ((i & 15) == 15) ? "\n" : " ");
					df->Fwrite(line, strlen(line), 1);
				}
				snprintf(line, sizeof(line), "\nTAIL (last 64):\n");
				df->Fwrite(line, strlen(line), 1);
				for(int i = (fsize > 64 ? fsize - 64 : 0); i < fsize; i++) {
					snprintf(line, sizeof(line), "%02X%s", play_buf[i], ((i & 15) == 15) ? "\n" : " ");
					df->Fwrite(line, strlen(line), 1);
				}
				df->Fclose();
			}
			delete df;
			// ★ここまで一時追加

			// P6T format check (strip footer metadata if present)
			if(check_file_extension(file_path, _T(".p6t")) && fsize >= 4) {
				uint32_t data_len = play_buf[fsize - 4] | (play_buf[fsize - 3] << 8) |
				                    (play_buf[fsize - 2] << 16) | (play_buf[fsize - 1] << 24);
				if(data_len > 0 && (int)data_len < fsize) {
					play_size = (int)data_len;
				}
			}
			play = true;
			if(d_drec && ((DATAREC *)d_drec)->get_remote()) {
				if(cmt_event_id != -1) cancel_event(this, cmt_event_id);
				register_event(this, EVENT_CMT, 1000000.0 / (baud / 10.0), true, &cmt_event_id);
			}
		}
		pfio->Fclose();
	}
	delete pfio;
	return play;
}

bool SUB::rec_tape(const _TCHAR* file_path)
{
	close_tape();
	
	if(fio->Fopen(file_path, FILEIO_READ_WRITE_NEW_BINARY)) {
		my_tcscpy_s(rec_file_path, _MAX_PATH, file_path);
		index = 0;
		rec = true;
		is_wav = check_file_extension(file_path, _T(".wav"));
		is_p6t = check_file_extension(file_path, _T(".p6t"));
	}
	return rec;
}

static const uint8_t pulse_1200hz[] = {
	0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,
	0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,
	0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
	0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00
};

static const uint8_t pulse_2400hz[] = {
	0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,
	0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00
};

static const uint8_t pulse_2400hz_x2[] = {
	0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,
	0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
	0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,
	0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00
};

void SUB::close_tape()
{
	if(cmt_event_id != -1) {
		cancel_event(this, cmt_event_id);
		cmt_event_id = -1;
	}
	play = false;
	play_size = play_ptr = 0;

	if(fio->IsOpened()) {
		if(rec) {
			if(is_wav) {
				wav_header_t wav_header;
				wav_chunk_t wav_chunk;
				int sample_rate = (baud == 600) ? 24000 : 48000;
				
				fio->Fwrite(&wav_header, sizeof(wav_header), 1);
				fio->Fwrite(&wav_chunk, sizeof(wav_chunk), 1);
				
				for(int i = 0; i < 9600; i++) {
					fio->Fwrite((void *)pulse_2400hz, sizeof(pulse_2400hz), 1);
				}
				for(int i = 0; i < 16; i++) {
					fio->Fwrite((void *)pulse_1200hz, sizeof(pulse_1200hz), 1);
					for(int j = 0; j < 8; j++) {
						if(buffer[i] & (1 << j)) {
							fio->Fwrite((void *)pulse_2400hz_x2, sizeof(pulse_2400hz_x2), 1);
						} else {
							fio->Fwrite((void *)pulse_1200hz, sizeof(pulse_1200hz), 1);
						}
					}
					fio->Fwrite((void *)pulse_2400hz_x2, sizeof(pulse_2400hz_x2), 1);
					fio->Fwrite((void *)pulse_2400hz_x2, sizeof(pulse_2400hz_x2), 1);
					fio->Fwrite((void *)pulse_2400hz_x2, sizeof(pulse_2400hz_x2), 1);
				}
				for(int i = 0; i < 2400; i++) {
					fio->Fwrite((void *)pulse_2400hz, sizeof(pulse_2400hz), 1);
				}
				for(int i = 16; i < index; i++) {
					fio->Fwrite((void *)pulse_1200hz, sizeof(pulse_1200hz), 1);
					for(int j = 0; j < 8; j++) {
						if(buffer[i] & (1 << j)) {
							fio->Fwrite((void *)pulse_2400hz_x2, sizeof(pulse_2400hz_x2), 1);
						} else {
							fio->Fwrite((void *)pulse_1200hz, sizeof(pulse_1200hz), 1);
						}
					}
					fio->Fwrite((void *)pulse_2400hz_x2, sizeof(pulse_2400hz_x2), 1);
					fio->Fwrite((void *)pulse_2400hz_x2, sizeof(pulse_2400hz_x2), 1);
					fio->Fwrite((void *)pulse_2400hz_x2, sizeof(pulse_2400hz_x2), 1);
				}
				for(int i = 0; i < 16; i++) {
					fio->Fwrite((void *)pulse_1200hz, sizeof(pulse_1200hz), 1);
					for(int j = 0; j < 8; j++) {
						fio->Fwrite((void *)pulse_1200hz, sizeof(pulse_1200hz), 1);
					}
					fio->Fwrite((void *)pulse_2400hz_x2, sizeof(pulse_2400hz_x2), 1);
					fio->Fwrite((void *)pulse_2400hz_x2, sizeof(pulse_2400hz_x2), 1);
					fio->Fwrite((void *)pulse_2400hz_x2, sizeof(pulse_2400hz_x2), 1);
				}
				uint32_t length = fio->Ftell();
				
				memcpy(wav_header.riff_chunk.id, "RIFF", 4);
				wav_header.riff_chunk.size = length - 8;
				memcpy(wav_header.wave, "WAVE", 4);
				memcpy(wav_header.fmt_chunk.id, "fmt ", 4);
				wav_header.fmt_chunk.size = 16;
				wav_header.format_id = 1;
				wav_header.channels = 1;
				wav_header.sample_rate = sample_rate;
				wav_header.data_speed = sample_rate;
				wav_header.block_size = 1;
				wav_header.sample_bits = 8;
				
				memcpy(wav_chunk.id, "data", 4);
				wav_chunk.size = length - sizeof(wav_header) - sizeof(wav_chunk);
				
				fio->Fseek(0, FILEIO_SEEK_SET);
				fio->Fwrite(&wav_header, sizeof(wav_header), 1);
				fio->Fwrite(&wav_chunk, sizeof(wav_chunk), 1);
			} else {
				fio->Fwrite(buffer, index, 1);
				if(is_p6t) {
					fio->Fputc('P');
					fio->Fputc('6');
					fio->FputUint8(2);
					fio->FputUint8(2);
					fio->FputUint8(0);
					fio->FputUint8(0);
					fio->FputUint8(0);
					fio->FputUint16(0);
					fio->FputUint16(0);
					
					fio->Fputc('T');
					fio->Fputc('I');
					fio->FputUint8(0);
					for(int i = 0; i < 6; i++) {
						fio->FputUint8(buffer[10 + i]);
					}
					for(int i = 6; i < 16; i++) {
						fio->FputUint8(0);
					}
					fio->FputUint16(baud);
					fio->FputUint16(3000);
					fio->FputUint16(4000);
					fio->FputUint32(0);
					fio->FputUint32(16);
					
					fio->Fputc('T');
					fio->Fputc('I');
					fio->FputUint8(0);
					for(int i = 0; i < 16; i++) {
						fio->FputUint8(0);
					}
					fio->FputUint16(baud);
					fio->FputUint16(0);
					fio->FputUint16(1000);
					fio->FputUint32(16);
					fio->FputUint32(index - 16);
					
					fio->FputUint32(index);
				}
			}
		}
		fio->Fclose();
	}
	rec = false;
}

#define STATE_VERSION	2

bool SUB::process_state(FILEIO* state_fio, bool loading)
{
	if(!state_fio->StateCheckUint32(STATE_VERSION)) {
		return false;
	}
	if(!state_fio->StateCheckInt32(this_device_id)) {
		return false;
	}
	state_fio->StateValue(p1_out);
	state_fio->StateValue(p2_in);
	state_fio->StateValue(drec_in);
	state_fio->StateValue(rxrdy_in);
	state_fio->StateValue(update_key);
	state_fio->StateValue(play);
	state_fio->StateValue(rec);
	state_fio->StateValue(is_wav);
	state_fio->StateValue(is_p6t);
	state_fio->StateArray(rec_file_path, sizeof(rec_file_path), 1);
	if(loading) {
		int length_tmp = state_fio->FgetInt32_LE();
		if(rec) {
			fio->Fopen(rec_file_path, FILEIO_READ_WRITE_NEW_BINARY);
			while(length_tmp != 0) {
			// 411行目と424行目の2箇所を以下に修正
				uint8_t buffer_tmp[TMP_BUF_SIZE];
				int length_rw = min(length_tmp, (int)sizeof(buffer_tmp));
				state_fio->Fread(buffer_tmp, length_rw, 1);
				if(fio->IsOpened()) {
					fio->Fwrite(buffer_tmp, length_rw, 1);
				}
				length_tmp -= length_rw;
			}
		}
	} else {
		if(rec && fio->IsOpened()) {
			int length_tmp = (int)fio->Ftell();
			fio->Fseek(0, FILEIO_SEEK_SET);
			state_fio->FputInt32_LE(length_tmp);
			while(length_tmp != 0) {
				// 411行目と424行目の2箇所を以下に修正
				uint8_t buffer_tmp[TMP_BUF_SIZE];
				int length_rw = min(length_tmp, (int)sizeof(buffer_tmp));
				fio->Fread(buffer_tmp, length_rw, 1);
				state_fio->Fwrite(buffer_tmp, length_rw, 1);
				length_tmp -= length_rw;
			}
		} else {
			state_fio->FputInt32_LE(0);
		}
	}
	state_fio->StateValue(prev_command);
	state_fio->StateValue(baud);
	state_fio->StateValue(index);
	state_fio->StateValue(play_size);
	state_fio->StateValue(play_ptr);
	state_fio->StateValue(cmt_event_id);
	state_fio->StateValue(skip);
	state_fio->StateArray(buffer, sizeof(buffer), 1);
	state_fio->StateArray(play_buf, sizeof(play_buf), 1);
	return true;
}
