//---------------------------------------------------------------------------
//
//	X68000 EMULATOR "XM6"
//
//	Copyright (C) 2001,2002 ＰＩ．(ytanaka@ipc-tokai.or.jp)
//	[ 同期オブジェクト ]
//
//---------------------------------------------------------------------------

#if !defined(sync_h)
#define sync_h

#include <mutex>

class Sync
{
public:
	Sync();
	virtual ~Sync();
	void FASTCALL Lock();
	void FASTCALL Unlock();

private:
	std::mutex mtx;
};

#endif	// sync_h
