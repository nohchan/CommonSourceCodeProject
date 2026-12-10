#include "os.h"
#include "xm6.h"
#include "rend_asm.h"

#define REND_COLOR0 0x80000000

extern "C" {

void RendBG8(DWORD **ptr, DWORD *buf, int x, int len, BOOL *ready, const BYTE *mem, DWORD *pcgbuf, DWORD *pal)
{
	for (int i = 0; i < len; i += 8) {
		int tile = (x + (i >> 3)) & 63;
		DWORD *line = ptr[tile * 2 + 0];
		DWORD bgdata = (DWORD)(uintptr_t)ptr[tile * 2 + 1];
		DWORD pcgno = bgdata & 0xfff;
		if (!ready[pcgno]) {
			ready[pcgno] = TRUE;
			RendPCGNew(pcgno, mem, pcgbuf, pal);
		}
		BOOL hrev = (bgdata & 0x4000) != 0;
		for (int k = 0; k < 8; k++) {
			DWORD col = line[hrev ? (7 - k) : k];
			if (!(col & REND_COLOR0)) buf[i + k] = col;
		}
	}
}

void RendBG8C(DWORD **ptr, DWORD *buf, int x, int len, BOOL *ready, const BYTE *mem, DWORD *pcgbuf, DWORD *pal)
{
	RendBG8(ptr, buf, x, len, ready, mem, pcgbuf, pal);
}

void RendBG8P(DWORD **ptr, DWORD *buf, int offset, int length, BOOL *ready, const BYTE *mem, DWORD *pcgbuf, DWORD *pal)
{
	DWORD *line = ptr[0];
	DWORD bgdata = (DWORD)(uintptr_t)ptr[1];
	DWORD pcgno = bgdata & 0xfff;
	if (!ready[pcgno]) {
		ready[pcgno] = TRUE;
		RendPCGNew(pcgno, mem, pcgbuf, pal);
	}
	BOOL hrev = (bgdata & 0x4000) != 0;
	for (int k = 0; k < length; k++) {
		int idx = offset + k;
		DWORD col = line[hrev ? (7 - idx) : idx];
		if (!(col & REND_COLOR0)) buf[k] = col;
	}
}

void RendBG16(DWORD **ptr, DWORD *buf, int x, int len, BOOL *ready, const BYTE *mem, DWORD *pcgbuf, DWORD *pal)
{
	for (int i = 0; i < len; i += 16) {
		int tile = (x + (i >> 4)) & 63;
		DWORD *line = ptr[tile * 2 + 0];
		DWORD bgdata = (DWORD)(uintptr_t)ptr[tile * 2 + 1];
		DWORD pcgno = bgdata & 0xfff;
		if (!ready[pcgno]) {
			ready[pcgno] = TRUE;
			RendPCGNew(pcgno, mem, pcgbuf, pal);
		}
		BOOL hrev = (bgdata & 0x4000) != 0;
		for (int k = 0; k < 16; k++) {
			DWORD col = line[hrev ? (15 - k) : k];
			if (!(col & REND_COLOR0)) buf[i + k] = col;
		}
	}
}

void RendBG16C(DWORD **ptr, DWORD *buf, int x, int len, BOOL *ready, const BYTE *mem, DWORD *pcgbuf, DWORD *pal)
{
	RendBG16(ptr, buf, x, len, ready, mem, pcgbuf, pal);
}

void RendBG16P(DWORD **ptr, DWORD *buf, int offset, int length, BOOL *ready, const BYTE *mem, DWORD *pcgbuf, DWORD *pal)
{
	DWORD *line = ptr[0];
	DWORD bgdata = (DWORD)(uintptr_t)ptr[1];
	DWORD pcgno = bgdata & 0xfff;
	if (!ready[pcgno]) {
		ready[pcgno] = TRUE;
		RendPCGNew(pcgno, mem, pcgbuf, pal);
	}
	BOOL hrev = (bgdata & 0x4000) != 0;
	for (int k = 0; k < length; k++) {
		int idx = offset + k;
		DWORD col = line[hrev ? (15 - idx) : idx];
		if (!(col & REND_COLOR0)) buf[k] = col;
	}
}

static inline void mark_drawflag(BOOL *flag, int x)
{
	flag[x >> 4] = TRUE;
}

void RendMix00(DWORD *buf, BOOL *flag, int len)
{
	for (int x = 0; x < len; x++) {
		if (buf[x] != 0) {
			buf[x] = 0;
			mark_drawflag(flag, x);
		}
	}
}

void RendMix01(DWORD *buf, const DWORD *src, BOOL *flag, int len)
{
	for (int x = 0; x < len; x++) {
		DWORD c = src[x] & 0x00ffffff;
		if (buf[x] != c) {
			buf[x] = c;
			mark_drawflag(flag, x);
		}
	}
}

void RendMix02(DWORD *buf, const DWORD *f, const DWORD *s, BOOL *flag, int len)
{
	for (int x = 0; x < len; x++) {
		DWORD c = ((f[x] & REND_COLOR0) ? s[x] : f[x]) & 0x00ffffff;
		if (buf[x] != c) {
			buf[x] = c;
			mark_drawflag(flag, x);
		}
	}
}

void RendMix02C(DWORD *buf, const DWORD *f, const DWORD *s, BOOL *flag, int len) { RendMix02(buf, f, s, flag, len); }
void RendMix03(DWORD *buf, const DWORD *f, const DWORD *s, BOOL *flag, int len)  { RendMix02(buf, f, s, flag, len); }
void RendMix03C(DWORD *buf, const DWORD *f, const DWORD *s, BOOL *flag, int len) { RendMix02(buf, f, s, flag, len); }

void RendMix04(DWORD *buf, const DWORD *f, const DWORD *s, DWORD *t, BOOL *flag, int len)
{
	for (int x = 0; x < len; x++) {
		DWORD c;
		if (!(f[x] & REND_COLOR0)) c = f[x];
		else if (!(s[x] & REND_COLOR0)) c = s[x];
		else c = t[x];
		c &= 0x00ffffff;
		if (buf[x] != c) {
			buf[x] = c;
			mark_drawflag(flag, x);
		}
	}
}

void RendMix04C(DWORD *buf, const DWORD *f, const DWORD *s, DWORD *t, BOOL *flag, int len) { RendMix04(buf, f, s, t, flag, len); }

void RendGrp02(DWORD *buf, const DWORD *f, const DWORD *s, int len)
{
	for (int x = 0; x < len; x++) {
		buf[x] = (f[x] & REND_COLOR0) ? s[x] : f[x];
	}
}

void RendGrp02C(DWORD *buf, const DWORD *f, const DWORD *s, int len) { RendGrp02(buf, f, s, len); }

void RendGrp03(DWORD *buf, const DWORD *f, const DWORD *s, const DWORD *t, int len)
{
	for (int x = 0; x < len; x++) {
		if (!(f[x] & REND_COLOR0)) buf[x] = f[x];
		else if (!(s[x] & REND_COLOR0)) buf[x] = s[x];
		else buf[x] = t[x];
	}
}

void RendGrp03C(DWORD *buf, const DWORD *f, const DWORD *s, const DWORD *t, int len) { RendGrp03(buf, f, s, t, len); }

void RendGrp04(DWORD *buf, DWORD *f, DWORD *s, DWORD *t, DWORD *e, int len)
{
	for (int x = 0; x < len; x++) {
		if (!(f[x] & REND_COLOR0)) buf[x] = f[x];
		else if (!(s[x] & REND_COLOR0)) buf[x] = s[x];
		else if (!(t[x] & REND_COLOR0)) buf[x] = t[x];
		else buf[x] = e[x];
	}
}

} // extern "C"
