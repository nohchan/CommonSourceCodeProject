//---------------------------------------------------------------------------
//
//	X68000 EMULATOR "XM6"
//
//	Copyright (C) 2001-2004 ＰＩ．(ytanaka@ipc-tokai.or.jp)
//	[ OS固有 ]
//
//---------------------------------------------------------------------------

//---------------------------------------------------------------------------
//	X68000 EMULATOR "XM6" - Android / POSIX OS Abstraction
//---------------------------------------------------------------------------

#if !defined(os_h)
#define os_h

#if defined(_WIN32)
#include "mfc.h"
#else

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cstdint>
#include <cstdarg>
#include <cassert>
#include <climits>
#include <cmath>
#include <ctime>
#include <unistd.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <sys/types.h>

#define FASTCALL
#define _MAX_PATH   1024
#define _MAX_DRIVE  16
#define _MAX_DIR    1024
#define _MAX_FNAME  256
#define _MAX_EXT    64

typedef char TCHAR;
typedef char* LPTSTR;
typedef const char* LPCTSTR;
typedef uint8_t BYTE;
typedef uint16_t WORD;
typedef uint32_t DWORD;
typedef int BOOL;

#define _T(x)       x
#define _tcscpy     strcpy
#define _tcsncpy    strncpy
#define _tcscat     strcat
#define _tcslen     strlen
#define _tcscmp     strcmp
#define _tcsicmp    strcasecmp
#define _tcsncmp    strncmp
#define _tcsnicmp   strncasecmp
#define strnicmp    strncasecmp
#define stricmp     strcasecmp
#define _stprintf   sprintf
#define _sntprintf  snprintf
#define _vsntprintf vsnprintf
#define _tcsrchr    strrchr
#define _tcschr     strchr
#define _tcsstr     strstr
#define _tfopen     fopen

#define T2A(x)      (x)
#define A2T(x)      (x)

struct FILETIME {
	DWORD dwLowDateTime;
	DWORD dwHighDateTime;
};

#endif	// _WIN32
#endif	// os_h
