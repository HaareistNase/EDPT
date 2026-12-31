#pragma once

#include <cstddef>
#include <windows.h>

using EdpeLogHeaderProvider = size_t (*)(char* buf, size_t cap);

void EdpeLog(const wchar_t* message);
void EdpeLogWriteRaw(const char* utf8Text);
void EdpeLogSetSessionHeaderProvider(EdpeLogHeaderProvider provider);
void EdpeLogFlush();
void EdpeLogShutdown(bool waitForThread);
void EdpeLogDumpRecent(HANDLE file);

#ifdef COBRA_FEED_OFFLINE
#define EdpeLog(...) ((void)0)
#define EdpeLogWriteRaw(...) ((void)0)
#endif
