#include "os.h"
#include "xm6.h"
#include "memory.h"
#include "event.h"
#include "core_asm.h"

static Memory* s_mem = NULL;
static Event*  s_first_event = NULL;
BYTE MemDecodeTable[0x180 * 4];

extern "C" {

void MemInitDecode(Memory *mem, MemDevice* /*list*/[])
{
	s_mem = mem;
}

DWORD ReadByteC(DWORD addr)
{
	return s_mem ? s_mem->ReadByte(addr & 0xffffff) : 0xff;
}

DWORD ReadWordC(DWORD addr)
{
	return s_mem ? s_mem->ReadWord(addr & 0xffffff) : 0xffff;
}

void WriteByteC(DWORD addr, DWORD data)
{
	if (s_mem) s_mem->WriteByte(addr & 0xffffff, data & 0xff);
}

void WriteWordC(DWORD addr, DWORD data)
{
	if (s_mem) s_mem->WriteWord(addr & 0xffffff, data & 0xffff);
}

void ReadErrC(DWORD addr)
{
	ReadBusErr(addr & 0xffffff);
}

void WriteErrC(DWORD addr, DWORD data)
{
	(void)data;
	WriteBusErr(addr & 0xffffff);
}

void NotifyEvent(Event *first)
{
	s_first_event = first;
}

DWORD GetMinEvent(DWORD hus)
{
	Event *p = s_first_event;
	DWORD minimum = hus;
	while (p) {
		DWORD remain = p->GetRemain();
		if (remain > 0 && remain < minimum) {
			minimum = remain;
		}
		p = p->GetNextEvent();
	}
	return minimum;
}

BOOL SubExecEvent(DWORD hus)
{
	Event *p = s_first_event;
	while (p) {
		p->Exec(hus);
		p = p->GetNextEvent();
	}
	return TRUE;
}

} // extern "C"
