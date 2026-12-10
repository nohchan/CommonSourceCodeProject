//---------------------------------------------------------------------------
//
//	X68000 EMULATOR "XM6"
//
//	Copyright (C) 2001-2004 ＰＩ．(ytanaka@ipc-tokai.or.jp)
//	[ 同期オブジェクト ]
//
//---------------------------------------------------------------------------

#include "os.h"
#include "xm6.h"
#include "sync.h"

Sync::Sync()
{
}

Sync::~Sync()
{
}

void FASTCALL Sync::Lock()
{
	mtx.lock();
}

void FASTCALL Sync::Unlock()
{
	mtx.unlock();
}

