#pragma once

#include <windows.h>

#include <string>
#include <unordered_map>
#include <vector>

struct WatchedProcessRule {
    std::wstring processName;
    std::wstring windowTitleContains;
    int videogameId = 0;
};

struct WatchedProcessInfo {
    std::wstring processName;
    HWND targetWindow = nullptr;
    int videogameId = 0;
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
    int videogameId = 0;
};

ProcessSnapshot GetWatchedProcesses(
    const std::vector<WatchedProcessRule>& rules
);

std::vector<ProcessEvent> DiffProcessSnapshots(
    const ProcessSnapshot& oldSnapshot,
    const ProcessSnapshot& currentSnapshot
);
