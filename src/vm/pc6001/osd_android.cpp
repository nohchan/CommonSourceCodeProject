#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <string>
#include <vector>
#include <fstream>
#include <algorithm>
#include <sys/stat.h>
#include <sys/types.h>
#include <dirent.h>
#include <unistd.h>
#include <chrono>
#include <thread>

#include "osd.h"
#include "common.h"

static P6VPATH g_config_path = "/storage/emulated/0/Download/emulator/pc6001mk2ROM/";

// osd_android.cpp のファイル上部（g_config_path の下あたり）に追加
static void write_debug_log(const std::string& msg) {
	std::string log_path = g_config_path;
	if (!log_path.empty() && log_path.back() != '/') log_path += '/';
	log_path += "debug_log.txt";
	FILE* fp = std::fopen(log_path.c_str(), "a");
	if (fp) {
		std::fprintf(fp, "%s\n", msg.c_str());
		std::fclose(fp);
	}
}

static auto g_start_time = std::chrono::steady_clock::now();

void OSD_SetConfigPath(const std::string& path) {
	g_config_path = path;
	OSD_AddDelimiter(g_config_path);
}

bool OSD_Init() {
	g_start_time = std::chrono::steady_clock::now();
	return OSD_Init_Sub();
}

bool OSD_Init_Sub() {
	return true;
}

void OSD_Quit() {
	OSD_Quit_Sub();
}

void OSD_Quit_Sub() {
}

bool OSD_IsWorking() {
	return false;
}

PCKEYsym OSD_ConvertKeyCode(int scode) {
	return (PCKEYsym)scode;
}

const P6VPATH& OSD_GetConfigPath() {
	return g_config_path;
}

void OSD_AddDelimiter(P6VPATH& path) {
	if (!path.empty() && path.back() != '/') {
		path += '/';
	}
}

void OSD_DelDelimiter(P6VPATH& path) {
	while (path.size() > 1 && path.back() == '/') {
		path.pop_back();
	}
}

void OSD_RelativePath(P6VPATH& path) {
	// Androidでは絶対パスをそのまま維持
}

void OSD_AbsolutePath(P6VPATH& path) {
	if (!path.empty() && path[0] != '/') {
		P6VPATH full;
		OSD_AddPath(full, g_config_path, path);
		path = full;
	}
}

void OSD_AddPath(P6VPATH& dst, const P6VPATH& dir, const P6VPATH& file) {
	if (dir.empty()) {
		dst = file;
		return;
	}
	dst = dir;
	OSD_AddDelimiter(dst);
	if (!file.empty() && file[0] == '/') {
		dst += file.substr(1);
	} else {
		dst += file;
	}
}

const std::string OSD_GetFolderNamePart(const P6VPATH& path) {
	size_t pos = path.find_last_of('/');
	if (pos == std::string::npos) return "";
	return path.substr(0, pos + 1);
}

const std::string OSD_GetFileNamePart(const P6VPATH& path) {
	size_t pos = path.find_last_of('/');
	if (pos == std::string::npos) return path;
	return path.substr(pos + 1);
}

const std::string OSD_GetFileNameExt(const P6VPATH& path) {
	std::string fname = OSD_GetFileNamePart(path);
	size_t pos = fname.find_last_of('.');
	if (pos == std::string::npos) return "";
	return fname.substr(pos + 1);
}

bool OSD_ChangeFileNameExt(P6VPATH& path, const std::string& ext) {
	size_t pos = path.find_last_of('.');
	size_t slash = path.find_last_of('/');
	if (pos != std::string::npos && (slash == std::string::npos || pos > slash)) {
		path = path.substr(0, pos);
	}
	if (!ext.empty()) {
		if (ext[0] != '.') path += '.';
		path += ext;
	}
	return true;
}

// 大文字・小文字を吸収して実在するパスを解決するヘルパー
static std::string resolve_case_path(const P6VPATH& path) {
	struct stat st;
	if (stat(path.c_str(), &st) == 0) return path;

	size_t slash = path.find_last_of('/');
	std::string dir = (slash == std::string::npos) ? "." : path.substr(0, slash);
	std::string target = (slash == std::string::npos) ? path : path.substr(slash + 1);

	DIR* dp = opendir(dir.c_str());
	if (!dp) return path;
	struct dirent* ep;
	while ((ep = readdir(dp)) != nullptr) {
		if (strcasecmp(ep->d_name, target.c_str()) == 0) {
			std::string found = (slash == std::string::npos) ? ep->d_name : (dir + "/" + ep->d_name);
			closedir(dp);
			return found;
		}
	}
	closedir(dp);
	return path;
}

FILE* OSD_Fopen(const P6VPATH& path, const std::string& mode) {
	if (mode.find('r') != std::string::npos) {
		std::string real_path = resolve_case_path(path);
		FILE* fp = std::fopen(real_path.c_str(), mode.c_str());
		write_debug_log(std::string("Fopen(r): req=") + path + " -> real=" + real_path + (fp ? " [OK]" : " [FAIL]"));
		return fp;
	}
	FILE* fp = std::fopen(path.c_str(), mode.c_str());
	write_debug_log(std::string("Fopen(w): req=") + path + (fp ? " [OK]" : " [FAIL]"));
	return fp;
}

bool OSD_FSopen(std::fstream& fs, const P6VPATH& path, const std::ios_base::openmode mode) {
	fs.open(path.c_str(), mode);
	return fs.is_open();
}

bool OSD_CreateFolder(const P6VPATH& path) {
	return mkdir(path.c_str(), 0777) == 0 || errno == EEXIST;
}

bool OSD_FileExist(const P6VPATH& path) {
	std::string real_path = resolve_case_path(path);
	struct stat st;
	return stat(real_path.c_str(), &st) == 0 && S_ISREG(st.st_mode);
}

DWORD OSD_GetFileSize(const P6VPATH& path) {
	struct stat st;
	if (stat(path.c_str(), &st) != 0) return 0;
	return (DWORD)st.st_size;
}

bool OSD_FileReadOnly(const P6VPATH& path) {
	return access(path.c_str(), W_OK) != 0;
}

bool OSD_FileRename(const P6VPATH& oldpath, const P6VPATH& newpath) {
	return std::rename(oldpath.c_str(), newpath.c_str()) == 0;
}

bool OSD_FileDelete(const P6VPATH& path) {
	return std::remove(path.c_str()) == 0;
}

bool OSD_FindFile(const P6VPATH& dir, const P6VPATH& ext, std::vector<P6VPATH>& list, size_t max_cnt) {
	DIR* dp = opendir(dir.c_str());
	if (!dp) return false;
	struct dirent* ep;
	while ((ep = readdir(dp)) != nullptr) {
		if (ep->d_name[0] == '.') continue;
		std::string name(ep->d_name);
		if (ext.empty() || ext == "*" || name.find(ext) != std::string::npos) {
			P6VPATH full;
			OSD_AddPath(full, dir, name);
			list.push_back(full);
			if (max_cnt > 0 && list.size() >= max_cnt) break;
		}
	}
	closedir(dp);
	return !list.empty();
}

bool OSD_FolderDiaog(HWINDOW, P6VPATH&) { return false; }
bool OSD_FileSelect(HWINDOW, FileDlg, P6VPATH&, P6VPATH&) { return false; }
int OSD_Message(HWINDOW, const std::string&, const std::string&, int) { return OSDR_OK; }
void OSD_SetKeyRepeat(int) {}

int OSD_GetJoyNum() { return 0; }
const std::string OSD_GetJoyName(int) { return ""; }
bool OSD_OpenedJoy(HJOYINFO) { return false; }
HJOYINFO OSD_OpenJoy(int) { return nullptr; }
void OSD_CloseJoy(HJOYINFO) {}
int OSD_GetJoyNumAxes(HJOYINFO) { return 0; }
int OSD_GetJoyNumButtons(HJOYINFO) { return 0; }
int OSD_GetJoyAxis(HJOYINFO, int) { return 0; }
bool OSD_GetJoyButton(HJOYINFO, int) { return false; }

bool OSD_OpenAudio(void*, CBF_SND, int, int) { return true; }
void OSD_CloseAudio() {}
void OSD_StartAudio() {}
void OSD_StopAudio() {}
bool OSD_AudioPlaying() { return false; }
#ifdef NOCALLBACK
int OSD_GetQueuedAudioSamples() { return 0; }
void OSD_WriteAudioStream(BYTE*, int) {}
#endif
bool OSD_LoadWAV(const P6VPATH&, BYTE**, DWORD*, int*) { return false; }
void OSD_FreeWAV(BYTE* buf) { delete[] buf; }
void OSD_LockAudio() {}
void OSD_UnlockAudio() {}

void OSD_Delay(DWORD ms) {
	std::this_thread::sleep_for(std::chrono::milliseconds(ms));
}

DWORD OSD_GetTicks() {
	auto now = std::chrono::steady_clock::now();
	return (DWORD)std::chrono::duration_cast<std::chrono::milliseconds>(now - g_start_time).count();
}

TIMERID OSD_AddTimer(DWORD, CBF_TMR, void*) { return 0; }
bool OSD_DelTimer(TIMERID) { return true; }

bool OSD_CreateWindow(HWINDOW*, const int, const int, const int, const int, const bool, const bool, const int) { return true; }
void OSD_DestroyWindow(HWINDOW) {}
int OSD_GetWindowWidth(HWINDOW) { return 640; }
int OSD_GetWindowHeight(HWINDOW) { return 400; }
bool OSD_IsFullScreen(HWINDOW) { return false; }
bool OSD_IsFiltering(HWINDOW) { return false; }
void OSD_SetWindowResizable(HWINDOW, bool) {}
void OSD_ClearWindow(HWINDOW) {}
void OSD_RenderWindow(HWINDOW) {}
void OSD_BlitToWindow(HWINDOW, VSurface*, const int, const int) {}
void OSD_BlitToWindowEx(HWINDOW, VSurface*, const VRect*, const bool) {}
bool OSD_GetWindowImage(HWINDOW, std::vector<BYTE>&, VRect*, PixelFMT) { return false; }
void OSD_SetIcon(HWINDOW, int) {}
void OSD_SetWindowCaption(HWINDOW, const std::string&) {}
void OSD_ShowCursor(bool) {}
void* OSD_GetWindowHandle(HWINDOW) { return nullptr; }
int OSD_ConfigDialog(HWINDOW) { return 0; }
void OSD_VersionDialog(HWINDOW, int) {}

void OSD_FlushEvents() {}
bool OSD_GetEvent(Event*) { return false; }
bool OSD_PushEvent(EventType, ...) { return false; }
bool OSD_PushEvent(const Event&) { return false; }
bool OSD_HasEvent(EventType) { return false; }
bool OSD_EventState(EventType, EventState) { return true; }

bool OSD_CreateFont(const P6VPATH&, const P6VPATH&, int) { return false; }
bool OSD_SJIStoUTF8(std::string&) { return true; }
bool OSD_UTF8toSJIS(std::string&) { return true; }

