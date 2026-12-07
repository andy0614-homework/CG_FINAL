#pragma once
// Where the program's files are. Nothing here depends on environment
// variables or on the folder the program was built in: the folder that has
// "assets" is looked for next to the .exe, then in the parents of the .exe
// folder (build/Release/ -> the project folder).
//
// The search uses the wide-character Windows API, so folder names in any
// language work (the ANSI API turns e.g. Chinese folder names into '?' on
// systems with another code page). The program then makes that folder its
// working directory, and every file is opened with a plain relative path.
#include <windows.h>
#include <string>

static inline bool assetIsDirW(const std::wstring& p)
{
	DWORD a = GetFileAttributesW(p.c_str());
	return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY);
}

// finds the project folder and makes it the working directory (once)
static inline void assetChdir()
{
	static bool done = false;
	if (done)
		return;
	done = true;
	wchar_t buf[MAX_PATH * 4];
	DWORD n = GetModuleFileNameW(0, buf, (DWORD)(sizeof(buf) / sizeof(buf[0])));
	std::wstring dir(buf, n);
	size_t slash = dir.find_last_of(L"\\/");
	dir = slash == std::wstring::npos ? L"." : dir.substr(0, slash);
	for (int up = 0; up < 6; ++up) {
		if (assetIsDirW(dir + L"\\assets")) {
			SetCurrentDirectoryW(dir.c_str());
			return;
		}
		size_t s = dir.find_last_of(L"\\/");
		if (s == std::wstring::npos)
			break;
		dir = dir.substr(0, s);
	}
	// not found: stay where the program was started
}

// the folder that holds "assets" (without a trailing slash)
static inline const std::string& assetBase()
{
	static const std::string base = ".";
	assetChdir();
	return base;
}

// the folder that holds "Track Files" (the project folder)
static inline const std::string& projectBase()
{
	static const std::string base = ".";
	assetChdir();
	return base;
}
