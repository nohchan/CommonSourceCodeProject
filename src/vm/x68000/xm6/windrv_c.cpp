#include "os.h"
#include "xm6.h"
#include "vm.h"
#include "cpu.h"
#include "config.h"
#include "windrv.h"

Windrv::Windrv(VM *p) : MemDevice(p)
{
	dev.id = MAKEID('W', 'D', 'R', 'V');
	dev.desc = "Windrv";
	memdev.first = 0xe9e000;
	memdev.last = 0xe9ffff;
	windrv.enable = WINDRV_MODE_NONE;
	windrv.drives = 0;
	windrv.fs = NULL;
}

BOOL FASTCALL Windrv::Init()
{
	return MemDevice::Init();
}

void FASTCALL Windrv::Cleanup()
{
	MemDevice::Cleanup();
}

void FASTCALL Windrv::Reset()
{
	windrv.drives = 0;
}

BOOL FASTCALL Windrv::Save(Fileio * /*fio*/, int /*ver*/) { return TRUE; }
BOOL FASTCALL Windrv::Load(Fileio * /*fio*/, int /*ver*/) { return TRUE; }
void FASTCALL Windrv::ApplyCfg(const Config* pConfig) { if (pConfig) windrv.enable = pConfig->windrv_enable; }

DWORD FASTCALL Windrv::ReadByte(DWORD addr)
{
	if (addr == 0xE9F001) return 0xFF;
	DWORD r = ReadOnly(addr);
	if (r == 0xFF && cpu) cpu->BusErr(addr, TRUE);
	return r;
}

DWORD FASTCALL Windrv::ReadOnly(DWORD addr) const
{
	if (addr == 0xE9F000) return 'X';
	return 0xFF;
}

void FASTCALL Windrv::WriteByte(DWORD addr, DWORD /*data*/)
{
	if (addr == 0xE9F000 || addr == 0xE9F001) return;
	if (cpu) cpu->BusErr(addr, FALSE);
}

void FASTCALL Windrv::SetFileSys(FileSys *fs) { windrv.fs = fs; }
BOOL FASTCALL Windrv::isInvalidUnit(DWORD /*unit*/) const { return TRUE; }
void FASTCALL Windrv::Execute() {}
void FASTCALL Windrv::ExecuteAsynchronous() {}
DWORD FASTCALL Windrv::StatusAsynchronous() { return 0xFF; }
void FASTCALL Windrv::ReleaseAsynchronous() {}
