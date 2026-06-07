#pragma once

#include <windows.h>

#include <string>
#include <unordered_map>
#include <vector>

struct WatchedProcessRule {
    std::wstring processName;
    std::wstring windowTitleContains;
};

struct WatchedProcessInfo {
    std::wstring processName;
    HWND targetWindow = nullptr;
};

using ProcessSnapshot = std::unordered_map<DWORD, WatchedProcessInfo>;

enum class ProcessEventType {
    Started,
    Stopped
};

struct ProcessEvent {
    ProcessEventType type;
    DWORD pid = 0;
    std::wstring processName;
    HWND targetWindow = nullptr;
};

ProcessSnapshot GetWatchedProcesses(
    const std::vector<WatchedProcessRule>& rules
);

std::vector<ProcessEvent> DiffProcessSnapshots(
    const ProcessSnapshot& oldSnapshot,
    const ProcessSnapshot& currentSnapshot
);
