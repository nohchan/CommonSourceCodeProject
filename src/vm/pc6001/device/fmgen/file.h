#if !defined(win32_file_h)
#define win32_file_h

#include <cstdio>
#include "types.h"

class FileIO
{
public:
	enum Flags
	{
		open		= 0x000001,
		readonly	= 0x000002,
		create		= 0x000004,
	};
	enum SeekMethod
	{
		begin = 0, current = 1, end = 2,
	};
	enum Error
	{
		success = 0, file_not_found, sharing_violation, too_many_open_files,
		access_denied, invalid_handle, out_of_memory, invalid_drive,
		current_directory, not_same_device, no_more_files, write_protect,
		bad_unit, not_ready, bad_command, crc, bad_length, seek, not_dos_disk,
		sector_not_found, out_of_paper, write_fault, read_fault, general_failure,
		buffer_overflow, invalid_parameter, unknown = -1
	};

public:
	FileIO() : fp(nullptr), flags(0), error(success) {}
	FileIO(const char* filename, uint flg = 0) : fp(nullptr), flags(0), error(success) { Open(filename, flg); }
	virtual ~FileIO() { Close(); }

	bool Open(const char* filename, uint flg = 0);
	bool CreateNew(const char* filename) { return Open(filename, create); }
	bool Reopen(uint flg = 0);
	void Close();
	Error GetError() { return error; }

	int32 Read(void* dest, int32 len);
	int32 Write(const void* src, int32 len);
	bool Seek(int32 fpos, SeekMethod method);
	int32 Tellp();
	bool SetEndOfFile();

	uint GetFlags() { return flags; }
	void SetLogicalOrigin(int32 origin) {}

private:
	FILE* fp;
	uint flags;
	Error error;
	char path[1024];
};

#endif // win32_file_h
