#pragma once

#include "../core/watcher.h"

#include <napi.h>

#include <atomic>
#include <thread>
#include <vector>

inline constexpr DWORD DefaultWatcherIntervalMs = 1000;

class Watcher : public Napi::ObjectWrap<Watcher> {
public:
    Watcher(const Napi::CallbackInfo &);

    ~Watcher();

    Napi::Value Start(const Napi::CallbackInfo &);

    Napi::Value Stop(const Napi::CallbackInfo &);

    static Napi::Function GetClass(Napi::Env);

private:
    void StopWorker();

    void WorkerLoop(
        std::vector<WatchedProcessRule> targetRules,
        DWORD pollIntervalMs
    );

    std::vector<WatchedProcessRule> rules;
    DWORD intervalMs = DefaultWatcherIntervalMs;
    std::atomic_bool running{false};
    std::thread worker;
    Napi::ThreadSafeFunction callback;
    bool hasCallback = false;
};
