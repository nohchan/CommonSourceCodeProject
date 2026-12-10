//---------------------------------------------------------------------------
//
//	X68000 EMULATOR "XM6"
//
//	Copyright (C) 2001-2006 ＰＩ．(ytanaka@ipc-tokai.or.jp)
//	[ ファイルパス ]
//
//---------------------------------------------------------------------------

#include "os.h"
#include "xm6.h"
#include "filepath.h"
#include "fileio.h"

Filepath::Filepath()
{
	Clear();
	m_bUpdate = FALSE;
	memset(&m_SavedTime, 0, sizeof(m_SavedTime));
	memset(&m_CurrentTime, 0, sizeof(m_CurrentTime));
}

Filepath::~Filepath()
{
}

Filepath& Filepath::operator=(const Filepath& path)
{
	SetPath(path.GetPath());
	m_bUpdate = FALSE;
	if (path.IsUpdate()) {
		m_bUpdate = TRUE;
		path.GetUpdateTime(&m_SavedTime, &m_CurrentTime);
	}
	return *this;
}

void FASTCALL Filepath::Clear()
{
	m_szPath[0] = _T('\0');
	m_szDrive[0] = _T('\0');
	m_szDir[0] = _T('\0');
	m_szFile[0] = _T('\0');
	m_szExt[0] = _T('\0');
}

void FASTCALL Filepath::SysFile(SysFileType sys)
{
	int nFile = (int)sys;
	_tcscpy(m_szPath, SystemFile[nFile]);
	Split();
	SetBaseDir();
}

void FASTCALL Filepath::SetPath(LPCTSTR lpszPath)
{
	if (!lpszPath) {
		Clear();
		return;
	}
	_tcsncpy(m_szPath, lpszPath, _MAX_PATH - 1);
	m_szPath[_MAX_PATH - 1] = _T('\0');
	Split();
	if (_tcslen(m_szPath) > 0 && _tcslen(m_szDrive) == 0 && _tcslen(m_szDir) == 0) {
		SetCurDir();
	}
}

void FASTCALL Filepath::Split()
{
	m_szDrive[0] = _T('\0');
	m_szDir[0] = _T('\0');
	m_szFile[0] = _T('\0');
	m_szExt[0] = _T('\0');

	const char* lastSlash = strrchr(m_szPath, '/');
	const char* fileStart = lastSlash ? (lastSlash + 1) : m_szPath;

	if (lastSlash) {
		size_t dirLen = (size_t)(lastSlash - m_szPath + 1);
		if (dirLen >= _MAX_DIR) dirLen = _MAX_DIR - 1;
		memcpy(m_szDir, m_szPath, dirLen);
		m_szDir[dirLen] = '\0';
	}

	const char* lastDot = strrchr(fileStart, '.');
	if (lastDot && lastDot != fileStart) {
		size_t nameLen = (size_t)(lastDot - fileStart);
		if (nameLen >= _MAX_FNAME) nameLen = _MAX_FNAME - 1;
		memcpy(m_szFile, fileStart, nameLen);
		m_szFile[nameLen] = '\0';

		_tcsncpy(m_szExt, lastDot, _MAX_EXT - 1);
		m_szExt[_MAX_EXT - 1] = '\0';
	} else {
		_tcsncpy(m_szFile, fileStart, _MAX_FNAME - 1);
		m_szFile[_MAX_FNAME - 1] = '\0';
	}
}

void FASTCALL Filepath::Make()
{
	snprintf(m_szPath, _MAX_PATH, "%s%s%s%s", m_szDrive, m_szDir, m_szFile, m_szExt);
}

void FASTCALL Filepath::SetBaseDir()
{
	if (SystemDir[0] != '\0') {
		_tcsncpy(m_szDir, SystemDir, _MAX_DIR - 1);
		m_szDir[_MAX_DIR - 1] = '\0';
		size_t len = strlen(m_szDir);
		if (len > 0 && m_szDir[len - 1] != '/' && len + 1 < _MAX_DIR) {
			m_szDir[len] = '/';
			m_szDir[len + 1] = '\0';
		}
	} else {
		strcpy(m_szDir, "./");
	}
	Make();
}

void FASTCALL Filepath::SetBaseFile()
{
	SetBaseDir();
}

void FASTCALL Filepath::SetCurDir()
{
	char cwd[_MAX_PATH];
	if (getcwd(cwd, sizeof(cwd)) != NULL) {
		snprintf(m_szDir, _MAX_DIR, "%s/", cwd);
	} else {
		strcpy(m_szDir, "./");
	}
	Make();
}

BOOL FASTCALL Filepath::IsClear() const
{
	return (m_szPath[0] == _T('\0')) ? TRUE : FALSE;
}

const char* FASTCALL Filepath::GetShort() const
{
	snprintf(ShortName, sizeof(ShortName), "%s%s", m_szFile, m_szExt);
	ShortName[59] = '\0';
	return (const char*)ShortName;
}

LPCTSTR FASTCALL Filepath::GetFileExt() const
{
	snprintf(FileExt, sizeof(FileExt), "%s%s", m_szFile, m_szExt);
	return (LPCTSTR)FileExt;
}

BOOL FASTCALL Filepath::CmpPath(const Filepath& path) const
{
	return (_tcscmp(path.GetPath(), GetPath()) == 0) ? TRUE : FALSE;
}

void FASTCALL Filepath::ClearDefaultDir()
{
	DefaultDir[0] = _T('\0');
}

void FASTCALL Filepath::SetDefaultDir(LPCTSTR lpszPath)
{
	if (!lpszPath) return;
	const char* lastSlash = strrchr(lpszPath, '/');
	if (lastSlash) {
		size_t len = (size_t)(lastSlash - lpszPath + 1);
		if (len >= _MAX_PATH) len = _MAX_PATH - 1;
		memcpy(DefaultDir, lpszPath, len);
		DefaultDir[len] = '\0';
	} else {
		_tcsncpy(DefaultDir, lpszPath, _MAX_PATH - 1);
		DefaultDir[_MAX_PATH - 1] = '\0';
	}
}

LPCTSTR FASTCALL Filepath::GetDefaultDir()
{
	return (LPCTSTR)DefaultDir;
}

void FASTCALL Filepath::SetSystemDir(LPCTSTR lpszPath)
{
	if (!lpszPath) return;
	_tcsncpy(SystemDir, lpszPath, _MAX_PATH - 1);
	SystemDir[_MAX_PATH - 1] = '\0';
}

BOOL FASTCALL Filepath::Save(Fileio *fio, int /*ver*/)
{
	TCHAR szPath[_MAX_PATH];
	FILETIME ft;
	memset(szPath, 0, sizeof(szPath));
	_tcsncpy(szPath, m_szPath, _MAX_PATH - 1);
	if (!fio->Write(szPath, sizeof(szPath))) return FALSE;

	memset(&ft, 0, sizeof(ft));
	struct stat st;
	if (stat(szPath, &st) == 0) {
		ft.dwLowDateTime = (DWORD)(st.st_mtime & 0xffffffff);
		ft.dwHighDateTime = (DWORD)(((uint64_t)st.st_mtime >> 32) & 0xffffffff);
	}
	if (!fio->Write(&ft, sizeof(ft))) return FALSE;
	return TRUE;
}

BOOL FASTCALL Filepath::Load(Fileio *fio, int /*ver*/)
{
	TCHAR szPath[_MAX_PATH];
	if (!fio->Read(szPath, sizeof(szPath))) return FALSE;
	SetPath(szPath);
	if (!fio->Read(&m_SavedTime, sizeof(m_SavedTime))) return FALSE;

	struct stat st;
	if (stat(szPath, &st) != 0) {
		return TRUE;
	}
	m_CurrentTime.dwLowDateTime = (DWORD)(st.st_mtime & 0xffffffff);
	m_CurrentTime.dwHighDateTime = (DWORD)(((uint64_t)st.st_mtime >> 32) & 0xffffffff);
	m_bUpdate = (m_CurrentTime.dwHighDateTime != m_SavedTime.dwHighDateTime ||
	             m_CurrentTime.dwLowDateTime != m_SavedTime.dwLowDateTime) ? TRUE : FALSE;
	return TRUE;
}

BOOL FASTCALL Filepath::IsUpdate() const
{
	return m_bUpdate;
}

void FASTCALL Filepath::GetUpdateTime(FILETIME *pSaved, FILETIME *pCurrent) const
{
	*pSaved = m_SavedTime;
	*pCurrent = m_CurrentTime;
}

LPCTSTR Filepath::SystemFile[] = {
	_T("IPLROM.DAT"),
	_T("IPLROMXV.DAT"),
	_T("IPLROMCO.DAT"),
	_T("IPLROM30.DAT"),
	_T("ROM30.DAT"),
	_T("CGROM.DAT"),
	_T("CGROM.TMP"),
	_T("SCSIINROM.DAT"),
	_T("SCSIEXROM.DAT"),
	_T("SRAM.DAT")
};

char Filepath::ShortName[_MAX_FNAME + _MAX_DIR];
TCHAR Filepath::FileExt[_MAX_FNAME + _MAX_DIR];
TCHAR Filepath::DefaultDir[_MAX_PATH];
TCHAR Filepath::SystemDir[_MAX_PATH];
