//---------------------------------------------------------------------------
//
//	X68000 EMULATOR "XM6"
//
//	Copyright (C) 2001-2006 ＰＩ．(ytanaka@ipc-tokai.or.jp)
//	[ Windrv (Stub Header for Android/POSIX) ]
//
//---------------------------------------------------------------------------

#if !defined(windrv_h)
#define windrv_h

#include "device.h"

//---------------------------------------------------------------------------
//
//	Windrvモード定義
//
//---------------------------------------------------------------------------
#define WINDRV_MODE_NONE		0		// 無効
#define WINDRV_MODE_COMPATIBLE	1		// 互換モード
#define WINDRV_MODE_DUAL		2		// デュアルモード

// 前方宣言
class FileSys;

//===========================================================================
//
//	Windrv (メモリデバイス)
//
//===========================================================================
class Windrv : public MemDevice
{
public:
	// 内部データ定義
	typedef struct {
		int enable;						// 有効モード
		DWORD drives;					// ドライブ数
		FileSys *fs;					// ファイルシステム
	} windrv_t;

public:
	// 基本ファンクション
	Windrv(VM *p);
										// コンストラクタ
	BOOL FASTCALL Init();
										// 初期化
	void FASTCALL Cleanup();
										// クリーンアップ
	void FASTCALL Reset();
										// リセット
	BOOL FASTCALL Save(Fileio *fio, int ver);
										// セーブ
	BOOL FASTCALL Load(Fileio *fio, int ver);
										// ロード
	void FASTCALL ApplyCfg(const Config *pConfig);
										// 設定適用

	// メモリデバイス
	DWORD FASTCALL ReadByte(DWORD addr);
										// バイト読み込み
	DWORD FASTCALL ReadOnly(DWORD addr) const;
										// 読み込み専用
	void FASTCALL WriteByte(DWORD addr, DWORD data);
										// バイト書き込み

	// 外部API
	void FASTCALL SetFileSys(FileSys *fs);
										// ファイルシステム設定
	BOOL FASTCALL isInvalidUnit(DWORD unit) const;
										// 無効ユニット判定
	void FASTCALL Execute();
										// 実行
	void FASTCALL ExecuteAsynchronous();
										// 非同期実行
	DWORD FASTCALL StatusAsynchronous();
										// 非同期ステータス
	void FASTCALL ReleaseAsynchronous();
										// 非同期解放

private:
	windrv_t windrv;
										// 内部ワーク
};

#endif	// windrv_h
