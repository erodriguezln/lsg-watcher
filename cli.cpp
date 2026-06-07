#include "core/watcher.h"

#include <chrono>
#include <iostream>
#include <thread>
#include <utility>
#include <vector>

static const wchar_t* EventTypeToText(ProcessEventType type) {
    switch (type) {
        case ProcessEventType::Started:
            return L"started";
        case ProcessEventType::Stopped:
            return L"stopped";
    }

    return L"unknown";
}

static void PrintSnapshotEntry(
    const wchar_t* label,
    DWORD pid,
    const WatchedProcessInfo& info
) {
    std::wcout << label
               << L": pid=" << pid
               << L" process=" << info.processName
               << L" hwnd=" << info.targetWindow
               << L"\n";
}

static void PrintEvent(const ProcessEvent& event) {
    std::wcout << EventTypeToText(event.type)
               << L": pid=" << event.pid
               << L" process=" << event.processName
               << L" hwnd=" << event.targetWindow
               << L"\n";
}

int main() {
    const std::vector<WatchedProcessRule> rules = {
        {L"StardewModdingAPI.exe", L"Stardew Valley"},
        {L"dotnet.exe", L"Terraria"},
    };

    std::wcout << L"Watching processes:\n";
    std::wcout << L"- StardewModdingAPI.exe with window title containing Stardew Valley\n";
    std::wcout << L"- dotnet.exe with window title containing Terraria\n\n";

    ProcessSnapshot previousSnapshot = GetWatchedProcesses(rules);

    for (const auto& [pid, info] : previousSnapshot) {
        PrintSnapshotEntry(L"initial", pid, info);
    }

    while (true) {
        std::this_thread::sleep_for(std::chrono::seconds(1));

        ProcessSnapshot currentSnapshot = GetWatchedProcesses(rules);
        std::vector<ProcessEvent> events = DiffProcessSnapshots(
            previousSnapshot,
            currentSnapshot
        );

        for (const ProcessEvent& event : events) {
            PrintEvent(event);
        }

        previousSnapshot = std::move(currentSnapshot);
    }
}
