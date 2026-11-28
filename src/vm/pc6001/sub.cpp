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

#define EVENT_PLAY	0
#define EVENT_STOP	1
#define EVENT_CMT	2
// ファイル上部の #define 付近に追加
#define TMP_BUF_SIZE	1024


static const uint8_t key_matrix[16][8] = {
	{0x00,	0x11,	0x10,	0x12,	0x00,	0x00,	0x00,	0x00},
	{0x31,	0x51,	0x41,	0x5a,	0x4b,	0x49,	0x38,	0xbc},
	{0x32,	0x57,	0x53,	0x58,	0x4c,	0x4f,	0x39,	0xbe},
	{0x33,	0x45,	0x44,	0x43,	0xbb,	0x50,	0x70,	0xbf},
	{0x34,	0x52,	0x46,	0x56,	0xba,	0xc0,	0x71,	0xe2},
	{0x35,	0x54,	0x47,	0x42,	0xdd,	0xdb,	0x72,	0x20},
	{0x36,	0x59,	0x48,	0x4e,	0xbd,	0xde,	0x73,	0x30},
	{0x37,	0x55,	0x4a,	0x4d,	0x00,	0xdc,	0x74,	0x00},
	{0x0d,	0x13,	0x26,	0x28,	0x27,	0x25,	0x09,	0x1b},
	{0x15,	0x2d,	0x2e,	0x23,	0x24,	0x00,	0x00,	0x00},
	{0x00,	0x00,	0x00,	0x00,	0x00,	0x00,	0x00,	0x00},
	{0x00,	0x00,	0x00,	0x00,	0x00,	0x00,	0x00,	0x00},
	{0x00,	0x00,	0x00,	0x00,	0x00,	0x00,	0x00,	0x00},
	{0x00,	0x00,	0x00,	0x00,	0x00,	0x00,	0x00,	0x00},
	{0x00,	0x00,	0x00,	0x00,	0x00,	0x00,	0x00,	0x00},
	{0x00,	0x00,	0x00,	0x00,	0x00,	0x00,	0x00,	0x00},
};

void SUB::initialize()
{
	fio = new FILEIO();
	play = rec = false;
	play_size = play_ptr = 0;
	cmt_event_id = -1;
	baud = 1200;
	
	key_stat = emu->get_key_buffer();
	p1_out = 0x10;
	p2_in = 0xff;
	drec_in = rxrdy_in = false;
	skip = false;
	update_key = true;

	cmt_remote = false;
	intr_vec = 0;
	data_to_z80 = 0xff;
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
	if(cmt_event_id != -1) {
		cancel_event(this, cmt_event_id);
		cmt_event_id = -1;
	}
	play_ptr = 0;
	prev_command = 0;
	p1_out = 0x10;
	p2_in = 0xff;
	drec_in = rxrdy_in = false;
	cmt_remote = false;
	intr_vec = 0;
	data_to_z80 = 0xff;
	prev_key_code = 0;

	// PC6001VX準拠：本来SUBCPU.60が起動時に行う8255 PIO初期化（Mode 2）とCRT有効化
	if(d_pio) {
		d_pio->write_io8(3, 0xc6); // Port A: Mode 2, Port B: Output, Port C: Control
		d_pio->write_io8(2, 0x02); // CRTKILL解除 (bit1 = 1)
	}
}

// PC6001のキーマトリクスから押されているキーコードを1つ取得（PC6001VX準拠）
uint8_t SUB::get_key_code()
{
	bool shift = (key_stat[0x10] != 0);
	bool ctrl  = (key_stat[0x11] != 0);
	bool graph = (key_stat[0x12] != 0);

	// ファンクションキー (F1-F5)
	for(int i = 0; i < 5; i++) {
		if(key_stat[0x70 + i]) {
			return (shift ? 0x10 : 0x05) + i;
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
			return shift ? (c + 0x20) : c; // PC-6001は通常大文字、Shiftで小文字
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

#define SET_WR(v) d_pio->write_signal(SIG_I8255_PORT_C, (v) ? 0xff : 0, 0x10)
#define SET_RD(v) d_pio->write_signal(SIG_I8255_PORT_C, (v) ? 0xff : 0, 0x40)

void SUB::write_io8(uint32_t addr, uint32_t data)
{
	if((addr & 0xf0) == 0x90) {
		if((addr & 0xff) == 0x90) {
			if(prev_command == 0x38) {
				if(rec && index < sizeof(buffer)) {
					buffer[index++] = data;
					skip = true;
				}
				prev_command = 0;
			} else {
				switch(data) {
				case 0x19: // CMT リード開始 (モーターON)
					cmt_remote = true;
					d_drec->write_signal(SIG_DATAREC_REMOTE, 1, 1);
					if(play && play_ptr < play_size) {
						if(cmt_event_id != -1) cancel_event(this, cmt_event_id);
						register_event(this, EVENT_CMT, 1000000.0 / (baud / 10.0), false, &cmt_event_id);
					}
					break;
				case 0x1a: // CMT リード停止 (モーターOFF)
					cmt_remote = false;
					d_drec->write_signal(SIG_DATAREC_REMOTE, 0, 0);
					if(cmt_event_id != -1) {
						cancel_event(this, cmt_event_id);
						cmt_event_id = -1;
					}
					break;
				case 0x1e:
				case 0x3e:
					baud = 1200;
					break;
				case 0x1d:
				case 0x3d:
					baud = 600;
					break;
				}
				prev_command = data;
			}
		}
		d_pio->write_io8(addr, data);
	}
}

uint32_t SUB::read_io8(uint32_t addr)
{
	if((addr & 0xf0) == 0x90) {
		if((addr & 0xff) == 0x90) {
			uint8_t val = data_to_z80;
			// CMTデータ受け渡し完了後、リモートONのままなら次の1バイトを予約する
			if(cmt_remote && play && play_ptr < play_size) {
				if(cmt_event_id != -1) cancel_event(this, cmt_event_id);
				register_event(this, EVENT_CMT, 1000000.0 / (baud / 10.0), false, &cmt_event_id);
			}
			return val;
		} else if((addr & 0xff) == 0x92) {
			// Port C ステータス（Z80側がポーリングする IBF / OBF 等の準備完了ビット）
			return 0x20;
		}
	}
	return 0xff;
}

uint32_t SUB::get_intr_ack()
{
	// Z80の割り込み応答時にベクタ番号（0x02:キー, 0x04:CMT）を返す
	uint8_t vec = intr_vec;
	intr_vec = 0;
	return vec;
}

void SUB::event_frame()
{
	if(skip) {
		request_skip_frames();
		skip = false;
	}
	// キー入力スキャン（CMT割り込み中でなければキー割り込みベクタ 0x02 を発生）
	uint8_t key = get_key_code();
	if(key != 0 && key != prev_key_code && intr_vec == 0) {
		data_to_z80 = key;
		intr_vec = 0x02;
		d_timer->write_signal(SIG_TIMER_IRQ_SUB_CPU, 0x80, 0x80);
		d_timer->write_signal(SIG_TIMER_IRQ_SUB_CPU, 0x00, 0x80);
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
		cmt_event_id = -1;
		if(cmt_remote && play && play_ptr < play_size) {
			data_to_z80 = play_buf[play_ptr++];
			intr_vec = 0x04; // CMTリード割り込みベクタ
			d_timer->write_signal(SIG_TIMER_IRQ_SUB_CPU, 0x80, 0x80);
			d_timer->write_signal(SIG_TIMER_IRQ_SUB_CPU, 0x00, 0x80);
		}
	}
}

void SUB::write_signal(int id, uint32_t data, uint32_t mask)
{
	if(id == SIG_SUB_DATAREC) {
		drec_in = ((data & mask) != 0);
	} else if(id == SIG_SUB_RXRDY) {
		rxrdy_in = ((data & mask) != 0);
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
