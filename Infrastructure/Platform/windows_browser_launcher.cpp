#include "windows_browser_launcher.h"

#ifndef _WIN32

#include <spawn.h>
#include <sys/wait.h>

extern char** environ;

bool WindowsBrowserLauncher::Open(const std::string& url) {
	if (url.rfind("https://", 0) != 0) {
		return false;
	}
#if defined(__APPLE__)
	const char* program = "/usr/bin/open";
#else
	const char* program = "/usr/bin/xdg-open";
#endif
	pid_t pid = 0;
	char* args[] = {
		const_cast<char*>(program),
		const_cast<char*>(url.c_str()),
		nullptr
	};
	if (posix_spawn(&pid, program, nullptr, nullptr, args, environ) != 0) {
		return false;
	}
	waitpid(pid, nullptr, 0);
	return true;
}

#else

#include <windows.h>
#include <shellapi.h>
#include <objbase.h>

bool WindowsBrowserLauncher::Open(const std::string& url) {
	if (url.rfind("https://", 0) != 0) {
		return false;
	}
	// Sign-in runs on a background thread. ShellExecute expects COM on that thread.
	const HRESULT comResult = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
	HINSTANCE result = ShellExecuteA(nullptr, "open", url.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
	if (SUCCEEDED(comResult)) {
		CoUninitialize();
	}
	return reinterpret_cast<INT_PTR>(result) > 32;
}

#endif
