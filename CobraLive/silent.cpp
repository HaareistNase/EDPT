#include "src/log.h"
// Satisfy the observer ABI without linking the log writer from EDPE_CORE.
void EdpeLog(const wchar_t*) {}
void EdpeLogWriteRaw(const char*) {}
void EdpeLogSetSessionHeaderProvider(EdpeLogHeaderProvider) {}
void EdpeLogFlush() {}
void EdpeLogShutdown(bool) {}
void EdpeLogDumpRecent(HANDLE) {}
