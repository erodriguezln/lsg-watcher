#include "watcher.h"

#include <algorithm>
#include <cwctype>
#include <tlhelp32.h>

static wchar_t ToLowerW(wchar_t c) {
    return static_cast<wchar_t>(std::towlower(c));
}

static bool EqualsIgnoreCase(
    const std::wstring &sourceText,
    const std::wstring &expectedText
) {
    // Si son string de distinto largo, no podrian ser iguales
    if (sourceText.size() != expectedText.size()) {
        return false;
    }

    // Revisa caracter a caracter para ver si son iguales (ignorando mayusculas/minusculas).
    return std::equal(
        sourceText.begin(),
        sourceText.end(),
        expectedText.begin(),
        [](const wchar_t sourceChar, const wchar_t expectedChar) {
            return ToLowerW(sourceChar) == ToLowerW(expectedChar);
        }
    );
}

static bool ContainsSubstringIgnoreCase(
    const std::wstring &text,
    const std::wstring &substring
) {
    if (substring.empty()) {
        return true;
    }

    auto it = std::search(
        text.begin(),
        text.end(),
        substring.begin(),
        substring.end(),
        [](wchar_t textChar, wchar_t subChar) {
            return ToLowerW(textChar) == ToLowerW(subChar);
        }
    );

    return it != text.end();
}

/**
 * @param hwnd Handle de la ventana de la que se quiere obtener el título.
 * @return El título de la ventana, o string vacío si no se pudo obtener.
 */
static std::wstring GetWindowTitle(HWND hwnd) {
    const int length = GetWindowTextLengthW(hwnd);
    if (length <= 0) {
        return L"";
    }

    // Crea un buffer de length + 1 caracteres, inicializado con L'\0',
    // dejando espacio para el carácter nulo final.
    std::vector<wchar_t> buffer(static_cast<size_t>(length) + 1, L'\0');

    // Copia el título de la ventana al buffer incluyendo caracter nulo
    // y retorna la cantidad de caracteres copiados (sin incluir el caracter nulo) o 0 si hubo un error.
    const int copied = GetWindowTextW(hwnd, buffer.data(), length + 1);
    if (copied <= 0) {
        return L"";
    }


    return std::wstring(buffer.data(), static_cast<size_t>(copied));
}

struct WindowSearchContext {
    DWORD targetPid = 0;
    std::wstring windowTitleContains;
    HWND targetWindow = nullptr;
};

static BOOL CALLBACK EnumWindowProc(HWND hwnd, LPARAM lParam) {
    // EnumWindows only accepts LPARAM for user data, so the search context is passed as a pointer.
    auto *context = reinterpret_cast<WindowSearchContext *>(lParam);

    DWORD windowPid = 0;
    GetWindowThreadProcessId(hwnd, &windowPid);

    if (windowPid != context->targetPid) {
        return TRUE;
    }

    // Ignora ventanas top-level no visibles para reducir candidatos auxiliares u ocultos.
    if (!IsWindowVisible(hwnd)) {
        return TRUE;
    }

    // Si se especificó windowTitleContains, se revisa que el título de la ventana contenga ese texto.
    // De lo contrario se sigue buscando.
    if (!context->windowTitleContains.empty()) {
        std::wstring title = GetWindowTitle(hwnd);

        // El filtro por título evita elegir ventanas auxiliares o procesos genéricos como dotnet.exe.
        if (!ContainsSubstringIgnoreCase(title, context->windowTitleContains)) {
            return TRUE;
        }
    }

    context->targetWindow = hwnd;
    return FALSE;
}

/**
 *
 * @param pid PID del proceso del que se quiere encontrar una ventana visible.
 * @param windowTitleContains Si se especifica, se busca una ventana cuyo título contenga este string.
 * @return El handle de la ventana que coincide con el PID y título buscado, o nullptr si no se encontro ninguna ventana visible que coincida.
 */
static HWND FindProcessWindow(
    DWORD pid,
    const std::wstring &windowTitleContains
) {
    WindowSearchContext context;
    context.targetPid = pid;
    context.windowTitleContains = windowTitleContains;

    // EnumWindows es una API de Windows que enumera todas las ventanas top-level del escritorio y llama a EnumWindowProc por cada una.
    EnumWindows(EnumWindowProc, reinterpret_cast<LPARAM>(&context));

    return context.targetWindow;
}

/**
 *
 * @param processName Nombre del proceso (ej: "dotnet.exe").
 * @param pid PID del proceso.
 * @param rules Reglas contra las que se quiere matchear el proceso. (ej: { processName: "dotnet.exe", windowTitleContains: "Terraria" })
 * @param outInfo Estructura de salida que se llena con la información del proceso si se matchea alguna regla.
 * @return true si el proceso matchea alguna regla, false si no matchea ninguna regla.
 */
static bool TryMatchProcessAgainstRules(
    const std::wstring &processName,
    DWORD pid,
    const std::vector<WatchedProcessRule> &rules,
    WatchedProcessInfo &outInfo
) {
    for (const auto &rule: rules) {
        if (!EqualsIgnoreCase(processName, rule.processName)) {
            continue;
        }

        HWND targetWindow = FindProcessWindow(
            pid,
            rule.windowTitleContains
        );

        if (!rule.windowTitleContains.empty() && targetWindow == nullptr) {
            continue;
        }

        outInfo.processName = processName;
        outInfo.targetWindow = targetWindow;
        outInfo.videogameId = rule.videogameId;

        return true;
    }

    return false;
}

/**
 * Toma un snapshot de los procesos actualmente abiertos usando CreateToolhelp32Snapshot, filtra los procesos que matchean contra las reglas y devuelve un mapa de PID a información del proceso (nombre y handle de ventana).
 * @param rules Reglas contra las que se quiere matchear los procesos. Cada regla incluye un processName (ej: "dotnet.exe") y opcionalmente windowTitleContains (ej: "Terraria") para matchear solo procesos que tengan una ventana visible cuyo título contenga ese texto.
 * @return Un mapa de PID a información del proceso (nombre y handle de ventana) para los procesos que matchean contra las reglas. Si no se pudo tomar el snapshot, devuelve un mapa vacío.
 */
ProcessSnapshot GetWatchedProcesses(
    const std::vector<WatchedProcessRule> &rules
) {
    ProcessSnapshot result;

    HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snapshot == INVALID_HANDLE_VALUE) {
        return result;
    }

    // PROCESSENTRY32W debe recibir su tamaño antes de llamar Process32FirstW.
    PROCESSENTRY32W entry{};
    entry.dwSize = sizeof(entry);

    if (Process32FirstW(snapshot, &entry)) {
        do {
            std::wstring processName(entry.szExeFile);

            WatchedProcessInfo info;
            if (TryMatchProcessAgainstRules(
                processName,
                entry.th32ProcessID,
                rules,
                info
            )) {
                result[entry.th32ProcessID] = info;
            }
        } while (Process32NextW(snapshot, &entry));
    }

    CloseHandle(snapshot);

    return result;
}

// Convierte diferencia de snapshots en eventos:
// - aparece en current y no en old => Started
// - aparece en old y no en current => Stopped
std::vector<ProcessEvent> DiffProcessSnapshots(
    const ProcessSnapshot &oldSnapshot,
    const ProcessSnapshot &currentSnapshot
) {
    std::vector<ProcessEvent> events;

    for (const auto &[pid, currentInfo]: currentSnapshot) {
        auto oldIt = oldSnapshot.find(pid);

        if (oldIt == oldSnapshot.end()) {
            events.push_back({
                ProcessEventType::Started,
                pid,
                currentInfo.processName,
                currentInfo.targetWindow,
                currentInfo.videogameId
            });
        }
    }

    for (const auto &[pid, oldInfo]: oldSnapshot) {
        if (currentSnapshot.find(pid) == currentSnapshot.end()) {
            events.push_back({
                ProcessEventType::Stopped,
                pid,
                oldInfo.processName,
                oldInfo.targetWindow,
                oldInfo.videogameId
            });
        }
    }

    return events;
}
