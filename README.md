# watcher

Native Node.js addon and C++ CLI for watching Windows processes by executable name and optional window title.

## Requirements

- **Windows** (WinAPI-dependent)
- **Node.js** (for the `.node` addon)
- **CMake** 3.20+ ([download](https://cmake.org/download/))
- **Visual Studio 2022+** with **Desktop development with C++** workload
- **node-gyp** (bundled with npm)

## Quick Start

```powershell
# 1. Install dependencies & compile the native addon (.node)
npm install

# 2. Build the CLI and setup IntelliSense
cmake --preset msvc
cmake --build --preset msvc
```

> [!NOTE]
> During `cmake --preset msvc` configuration, the build system automatically detects your local Node.js version and finds the appropriate development headers. If they are missing, CMake will automatically trigger `npx node-gyp install` to download them, ensuring IDE IntelliSense (like in CLion or VS Code) works out-of-the-box without manual configuration.

## Development

### Rebuilding the Addon
If you modify any C++ files (under `src/` or `core/`) and want to test the changes in Node.js, you must manually rebuild the native addon binary:
```powershell
npx node-gyp rebuild
```
This will compile the code and update the `watcher-native.node` file in `build/Release/`.

## Run

**CLI:**
```powershell
.\build\msvc\Release\watcher.exe
```
A standalone C++ executable with hardcoded target rules (edit `cli.cpp`). Useful for rapid testing and headless verification.

**Node addon (via `main.js`):**
```powershell
node main.js
```

### Node Addon Example

The addon accepts a target options object specifying the polling interval in milliseconds and a list of target processes to monitor. Each target includes a positive integer `videogameId`, its executable name, and an optional window title.

```javascript
const Watcher = require('./lib/binding');

// Create the watcher instance with multiple targets
const watcher = new Watcher({
  intervalMs: 1000,
  targets: [
    {
      videogameId: 1,
      processName: 'StardewModdingAPI.exe',
      title: 'Stardew Valley',
    },
    {
      videogameId: 2,
      processName: 'dotnet.exe',
      title: 'Terraria',
    },
  ],
});

watcher.start((event) => {
  console.log(`[${event.type}] videogame=${event.videogameId} pid=${event.pid} process=${event.processName} hwnd=${event.hwnd}`);
});

// On cleanup
// watcher.stop();
```

## Project Layout

| Path | Description |
|---|---|
| `src/watcher.h` / `src/watcher.cc` | Node-API addon wrapping logic |
| `cli.cpp` | CLI entry point |
| `core/watcher.h` / `core/watcher.cpp` | Core process-watching logic (WinAPI) |
| `binding.gyp` | node-gyp build config (used for the `.node` addon build) |
| `CMakeLists.txt` / `CMakePresets.json` | CMake build config (used for the CLI and IDE IntelliSense target) |
| `lib/binding.js` | JS loader for the `.node` addon |
| `main.js` | JS test script |
