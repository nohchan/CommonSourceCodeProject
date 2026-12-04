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

#ifndef _SUB_H_
#define _SUB_H_

#include "../vm.h"
#include "../../emu.h"
#include "../device.h"

#define SIG_SUB_DATAREC		0
#define SIG_SUB_RXRDY		1
#define SIG_SUB_N60_MODE	2

class FILEIO;

class SUB : public DEVICE
{
private:
	DEVICE *d_pio, *d_drec, *d_timer, *d_cpu;
	const uint8_t* key_stat;
	int p1_out, p2_in;
	bool drec_in, rxrdy_in;
	bool update_key;
	
	FILEIO* fio;
	bool play, rec, is_wav, is_p6t;
	_TCHAR rec_file_path[_MAX_PATH];
	int prev_command, baud, index, play_size, play_ptr;
	int cmt_event_id;
	bool skip;
	uint8_t buffer[0x10000];
	uint8_t play_buf[524288];

	// PC6001V (cpus.cpp) 準拠ステートマシン
	int cpu_status;
	int cmt_status;
	int sub_step;                     // ← この1行を追加
	uint32_t intr_flag;
	uint8_t key_code;
	uint8_t cmt_data;
	uint8_t prev_key_code;
	int sub_event_id;
	uint8_t get_key_code();
	void write_pio_ext(uint8_t data);
	bool n60_mode;
	bool cmt_relay;
	
public:
	SUB(VM_TEMPLATE* parent_vm, EMU* parent_emu) : DEVICE(parent_vm, parent_emu)
	{
		d_cpu = NULL;
		set_device_name(_T("Sub System"));
	}
	~SUB() {}
	
	// common functions
	void initialize();
	void release();
	void reset();
	void write_io8(uint32_t addr, uint32_t data);
	uint32_t read_io8(uint32_t addr);
	uint32_t get_intr_ack();
	void event_frame();
	void event_callback(int event_id, int err);
	void write_signal(int id, uint32_t data, uint32_t mask);
	bool process_state(FILEIO* state_fio, bool loading);
	void set_relay(bool on) { cmt_relay = on; }

	// unique functions
	void set_context_cpu(DEVICE* device)
	{
		d_cpu = device;
	}
	void set_context_pio(DEVICE* device)
	{
		d_pio = device;
	}
	void set_context_drec(DEVICE* device)
	{
		d_drec = device;
	}
	void set_context_timer(DEVICE* device)
	{
		d_timer = device;
	}
	bool play_tape(const _TCHAR* file_path);
	bool rec_tape(const _TCHAR* file_path);
	void close_tape();
	bool is_tape_inserted()
	{
		return play || rec;
	}
};
#endif
