#ifndef _M68K_INTERNAL_H_
#define _M68K_INTERNAL_H_

#include <cstdint>
#include "starcpu.h"

extern int32_t  g_m68k_io_cycle_counter;
extern uint32_t g_m68k_cycles_needed;
extern uint32_t g_m68k_cycles_leftover;
extern bool     g_m68k_buserr_flag;
extern bool     g_m68k_in_exec;

uint8_t  m68k_read8(uint32_t addr);
uint16_t m68k_read16(uint32_t addr);
uint32_t m68k_read32(uint32_t addr);
void     m68k_write8(uint32_t addr, uint8_t val);
void     m68k_write16(uint32_t addr, uint16_t val);
void     m68k_write32(uint32_t addr, uint32_t val);
uint16_t m68k_fetch16(void);
uint32_t m68k_fetch32(void);
void     m68k_set_sr(uint16_t new_sr);
void     m68k_exception(int vector_num);
void     m68k_process_buserr(void);
int      m68k_check_interrupts(void);

#endif
