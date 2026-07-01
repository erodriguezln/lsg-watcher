#include "watcher.h"

#include <chrono>
#include <cstddef>
#include <cstdio>
#include <string>
#include <utility>
#include <vector>

// Validacion en tiempo de compilacion para asegurar que wchar_t y char16_t son mismo tamano (asi es en windows)
static_assert(sizeof(wchar_t) == sizeof(char16_t), "Solo compatible con Windows");

static constexpr DWORD MinIntervalMs = 100;
static constexpr DWORD StopPollChunkMs = 50;
static constexpr std::size_t HwndStringBufferSize = 32;

// Convierte u16string (formato usado por NAPI internamente) a wstring (UTF-16 en Windows).
static std::wstring ToWideString(const std::u16string &value) {
    return std::wstring(value.begin(), value.end());
}

// Convierte wstring (UTF-16 en Windows) a u16string (formato usado por NAPI internamente).
static Napi::String ToJsString(const Napi::Env env, const std::wstring &value) {
    const std::u16string utf16(value.begin(), value.end());

    return Napi::String::New(env, utf16);
}

static std::string HwndToHexString(HWND hwnd) {
    char buffer[HwndStringBufferSize];
    // %p formatea el puntero como hexadecimal, y el resultado incluye el prefijo "0x".
    std::snprintf(buffer, sizeof(buffer), "0x%p", hwnd);

    return std::string(buffer);
}

// TODO: Refactorizar esto, probablemente puedo simplificar mas el struct, ademas CLion molesta con el return, pero realisticamente nunca se alcanzara
static std::string EventTypeToString(ProcessEventType type) {
    switch (type) {
        case ProcessEventType::Started:
            return "started";
        case ProcessEventType::Stopped:
            return "stopped";
    }

    return "unknown";
}

static Napi::Value HwndToJsValue(Napi::Env env, HWND hwnd) {
    return hwnd ? Napi::String::New(env, HwndToHexString(hwnd)) : env.Null();
}

// Convierte un ProcessEvent a un objeto JavaScript que se pasará al callback.
static Napi::Object EventToJsObject(Napi::Env env, const ProcessEvent &event) {
    Napi::Object object = Napi::Object::New(env);
    object.Set("type", EventTypeToString(event.type));
    object.Set("pid", Napi::Number::New(env, event.pid));
    object.Set("processName", ToJsString(env, event.processName));
    object.Set("hwnd", HwndToJsValue(env, event.targetWindow));
    object.Set("videogameId", event.videogameId);

    return object;
}

static DWORD ReadIntervalMs(const Napi::Object &options) {
    if (!options.Has("intervalMs")) {
        return DefaultWatcherIntervalMs;
    }

    Napi::Value value = options.Get("intervalMs");
    if (!value.IsNumber()) {
        Napi::TypeError::New(options.Env(), "intervalMs must be a number")
                .ThrowAsJavaScriptException();
        return DefaultWatcherIntervalMs;
    }

    double intervalMs = value.As<Napi::Number>().DoubleValue();
    if (intervalMs < MinIntervalMs) {
        Napi::RangeError::New(options.Env(), "intervalMs must be at least 100")
                .ThrowAsJavaScriptException();
        return DefaultWatcherIntervalMs;
    }

    return static_cast<DWORD>(intervalMs);
}

Watcher::Watcher(const Napi::CallbackInfo &info) : ObjectWrap(info) {
    Napi::Env env = info.Env();

    if (info.Length() < 1 || !info[0].IsObject()) {
        Napi::TypeError::New(env, "Watcher options object is required")
                .ThrowAsJavaScriptException();
        return;
    }

    auto options = info[0].As<Napi::Object>();

    // Valida que se haya especificado el array de objetivos (targets) en las opciones.
    if (!options.Has("targets") || !options.Get("targets").IsArray()) {
        Napi::TypeError::New(env, "targets must be an array")
                .ThrowAsJavaScriptException();
        return;
    }

    Napi::Array targets = options.Get("targets").As<Napi::Array>();
    uint32_t targetCount = targets.Length();

    // El array de objetivos debe contener al menos un elemento para poder realizar el monitoreo.
    if (targetCount == 0) {
        Napi::RangeError::New(env, "targets must contain at least one item")
                .ThrowAsJavaScriptException();
        return;
    }

    intervalMs = ReadIntervalMs(options);

    // Necesario ya que ReadIntervalMs puede lanzar una excepciones.
    if (env.IsExceptionPending()) {
        return;
    }

    // Prepara un vector temporal para almacenar las reglas procesadas, reservando memoria previa.
    std::vector<WatchedProcessRule> parsedRules;
    parsedRules.reserve(targetCount);

    // Itera sobre el array de targets para validar y estructurar cada regla de monitoreo.
    for (uint32_t i = 0; i < targetCount; i++) {
        Napi::Value targetValue = targets.Get(i);
        std::string targetName = "targets[" + std::to_string(i) + "]";

        // Cada target individual en el array debe ser un objeto.
        if (!targetValue.IsObject()) {
            Napi::TypeError::New(env, targetName + " must be an object")
                    .ThrowAsJavaScriptException();
            return;
        }

        Napi::Object target = targetValue.As<Napi::Object>();

        if (!target.Has("videogameId") || !target.Get("videogameId").IsNumber()) {
            Napi::TypeError::New(env, targetName + ".videogameId must be a number")
                    .ThrowAsJavaScriptException();
            return;
        }

        const int videogameId = target.Get("videogameId").As<Napi::Number>().Int32Value();
        if (videogameId <= 0) {
            Napi::RangeError::New(env, targetName + ".videogameId must be positive")
                    .ThrowAsJavaScriptException();
            return;
        }

        // processName es obligatorio y debe ser de tipo string.
        if (!target.Has("processName") || !target.Get("processName").IsString()) {
            Napi::TypeError::New(env, targetName + ".processName must be a string")
                    .ThrowAsJavaScriptException();
            return;
        }

        std::u16string processName = target.Get("processName").As<Napi::String>().Utf16Value();
        std::u16string title;

        // title es opcional, pero de estar presente debe ser de tipo string.
        if (target.Has("title")) {
            Napi::Value titleValue = target.Get("title");
            if (!titleValue.IsString()) {
                Napi::TypeError::New(env, targetName + ".title must be a string")
                        .ThrowAsJavaScriptException();
                return;
            }

            title = titleValue.As<Napi::String>().Utf16Value();
        }

        // Convierte los strings de UTF-16 (JavaScript) a wchar_t (formato nativo de Windows) y almacena la regla.
        parsedRules.push_back({
            ToWideString(processName),
            ToWideString(title),
            videogameId,
        });
    }

    // Transfiere la propiedad de las reglas parseadas al miembro de la clase de manera eficiente.
    rules = std::move(parsedRules);
}

Watcher::~Watcher() {
    StopWorker();
}

Napi::Value Watcher::Start(const Napi::CallbackInfo &info) {
    Napi::Env env = info.Env();

    if (info.Length() < 1 || !info[0].IsFunction()) {
        Napi::TypeError::New(env, "start requires a callback function")
                .ThrowAsJavaScriptException();
        return env.Undefined();
    }

    // Evita iniciar múltiples workers si start se llama varias veces sin llamar a stop.
    if (running.load()) {
        Napi::Error::New(env, "Watcher is already running")
                .ThrowAsJavaScriptException();
        return env.Undefined();
    }

    StopWorker();

    // Se usa ThreadSafeFunction para poder llamar al callback de JavaScript desde el hilo del worker sin problemas de concurrencia.
    // Y evitar bloquear el event loop de Node.js.
    callback = Napi::ThreadSafeFunction::New(
        env,
        info[0].As<Napi::Function>(),
        "WatcherCallback",
        0,
        1
    );
    hasCallback = true;

    // Marca el worker como activo antes de lanzarlo, WorkerLoop usa esto para mantenerse corriendo.
    running.store(true);
    // Copia rules e intervalMs al worker para que el thread no dependa de leer esos campos mientras corre.
    worker = std::thread(
        &Watcher::WorkerLoop,
        this,
        rules,
        intervalMs
    );

    return env.Undefined();
}

Napi::Value Watcher::Stop(const Napi::CallbackInfo &info) {
    StopWorker();
    // TODO que hace esto?
    return info.Env().Undefined();
}

void Watcher::StopWorker() {
    running.store(false);

    if (worker.joinable()) {
        worker.join();
    }

    if (hasCallback) {
        callback.Release();
        hasCallback = false;
    }
}

void Watcher::WorkerLoop(
    std::vector<WatchedProcessRule> targetRules,
    DWORD pollIntervalMs
) {
    ProcessSnapshot previousSnapshot;

    while (running.load()) {
        ProcessSnapshot currentSnapshot = GetWatchedProcesses(targetRules);
        std::vector<ProcessEvent> events = DiffProcessSnapshots(
            previousSnapshot,
            currentSnapshot
        );

        for (const ProcessEvent &event: events) {
            auto *eventData = new ProcessEvent(event);

            // Encola el event para ejecutarlo en el thread principal de Node.
            // El worker no puede llamar funciones JS directamente.
            auto status = callback.NonBlockingCall(
                eventData,
                [](Napi::Env env, Napi::Function jsCallback, ProcessEvent *eventData) {
                    // env puede ser null si el entorno JS ya se está cerrando, en ese caso se libera eventData.
                    if (env != nullptr) {
                        Napi::Object eventObject = EventToJsObject(env, *eventData);
                        jsCallback.Call({eventObject});
                    }

                    delete eventData;
                }
            );

            if (status != napi_ok) {
                delete eventData;
                running.store(false);
                break;
            }
        }

        previousSnapshot = std::move(currentSnapshot);

        DWORD sleptMs = 0;
        // TODO: Refactorizar para hacer mas claro y menos propenso a micro stutters
        // Sleep en bloques cortos para que stop() no tenga que esperar el intervalo completo.
        while (running.load() && sleptMs < pollIntervalMs) {
            DWORD remainingMs = pollIntervalMs - sleptMs;
            DWORD chunkMs = remainingMs < StopPollChunkMs ? remainingMs : StopPollChunkMs;
            std::this_thread::sleep_for(std::chrono::milliseconds(chunkMs));
            sleptMs += chunkMs;
        }
    }
}

// Define la clase Watcher y sus métodos para que puedan ser usados desde JavaScript.
Napi::Function Watcher::GetClass(Napi::Env env) {
    return DefineClass(env, "Watcher", {
                           InstanceMethod("start", &Watcher::Start),
                           InstanceMethod("stop", &Watcher::Stop),
                       });
}

// Función de inicialización del módulo, que expone la clase Watcher a JavaScript.
Napi::Object Init(Napi::Env env, Napi::Object exports) {
    Napi::Function watcherClass = Watcher::GetClass(env);
    exports.Set("Watcher", watcherClass);
    return exports;
}

NODE_API_MODULE(addon, Init);
