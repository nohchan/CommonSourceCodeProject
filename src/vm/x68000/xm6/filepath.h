//---------------------------------------------------------------------------
//
//	X68000 EMULATOR "XM6"
//
//	Copyright (C) 2001-2006 ＰＩ．(ytanaka@ipc-tokai.or.jp)
//	[ ファイルパス ]
//
//---------------------------------------------------------------------------

#if !defined(filepath_h)
#define filepath_h

#define FILEPATH_MAX		_MAX_PATH

class Filepath
{
public:
	enum SysFileType {
		IPL,
		IPLXVI,
		IPLCompact,
		IPL030,
		ROM030,
		CG,
		CGTMP,
		SCSIInt,
		SCSIExt,
		SRAM
	};

public:
	Filepath();
	virtual ~Filepath();
	Filepath& operator=(const Filepath& path);

	void FASTCALL Clear();
	void FASTCALL SysFile(SysFileType sys);
	void FASTCALL SetPath(LPCTSTR lpszPath);
	void FASTCALL SetBaseDir();
	void FASTCALL SetBaseFile();

	BOOL FASTCALL IsClear() const;
	LPCTSTR FASTCALL GetPath() const	{ return m_szPath; }
	const char* FASTCALL GetShort() const;
	LPCTSTR FASTCALL GetFileExt() const;
	BOOL FASTCALL CmpPath(const Filepath& path) const;

	static void FASTCALL ClearDefaultDir();
	static void FASTCALL SetDefaultDir(LPCTSTR lpszPath);
	static LPCTSTR FASTCALL GetDefaultDir();
	static void FASTCALL SetSystemDir(LPCTSTR lpszPath);

	BOOL FASTCALL Save(Fileio *fio, int ver);
	BOOL FASTCALL Load(Fileio *fio, int ver);

private:
	void FASTCALL Split();
	void FASTCALL Make();
	void FASTCALL SetCurDir();
	BOOL FASTCALL IsUpdate() const;
	void FASTCALL GetUpdateTime(FILETIME *pSaved, FILETIME *pCurrent) const;

	TCHAR m_szPath[_MAX_PATH];
	TCHAR m_szDrive[_MAX_DRIVE];
	TCHAR m_szDir[_MAX_DIR];
	TCHAR m_szFile[_MAX_FNAME];
	TCHAR m_szExt[_MAX_EXT];
	BOOL m_bUpdate;
	FILETIME m_SavedTime;
	FILETIME m_CurrentTime;

	static LPCTSTR SystemFile[];
	static char ShortName[_MAX_FNAME + _MAX_DIR];
	static TCHAR FileExt[_MAX_FNAME + _MAX_DIR];
	static TCHAR DefaultDir[_MAX_PATH];
	static TCHAR SystemDir[_MAX_PATH];
};

#endif	// filepath_h
