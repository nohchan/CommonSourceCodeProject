#include <cstring>
#include "file.h"

bool FileIO::Open(const char* filename, uint flg)
{
	Close();
	if (!filename) return false;
	std::strncpy(path, filename, sizeof(path) - 1);
	path[sizeof(path) - 1] = '\0';
	flags = flg;

	const char* mode = (flg & create) ? "wb+" : ((flg & readonly) ? "rb" : "rb+");
	fp = std::fopen(path, mode);
	if (!fp) {
		error = file_not_found;
		return false;
	}
	flags |= open;
	error = success;
	return true;
}

bool FileIO::Reopen(uint flg)
{
	if (!(flags & open)) return false;
	return Open(path, (flags & ~open) | flg);
}

void FileIO::Close()
{
	if (fp) {
		std::fclose(fp);
		fp = nullptr;
	}
	flags = 0;
}

int32 FileIO::Read(void* dest, int32 len)
{
	if (!fp || !dest || len <= 0) return 0;
	return (int32)std::fread(dest, 1, len, fp);
}

int32 FileIO::Write(const void* src, int32 len)
{
	if (!fp || !src || len <= 0) return 0;
	return (int32)std::fwrite(src, 1, len, fp);
}

bool FileIO::Seek(int32 fpos, SeekMethod method)
{
	if (!fp) return false;
	int origin = (method == begin) ? SEEK_SET : ((method == current) ? SEEK_CUR : SEEK_END);
	return std::fseek(fp, fpos, origin) == 0;
}

int32 FileIO::Tellp()
{
	if (!fp) return 0;
	return (int32)std::ftell(fp);
}

bool FileIO::SetEndOfFile()
{
	return fp != nullptr;
}
