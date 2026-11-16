# watcher

Addon nativo para Node.js que monitorea procesos en Windows por nombre de ejecutable y título de ventana opcional.

## Requisitos

- Windows
- Node.js y npm
- Python (para node-gyp)
- Visual Studio 2026 (C++)
- CMake ≥ 4.2
- vcpkg (`VCPKG_ROOT` configurada)

## Compilación

Desde la raíz del repositorio:

```powershell
npm install
```

Instala las dependencias y compila el addon en `build/Release/watcher-native.node`.

Después de modificar el código C++:

```powershell
npx node-gyp rebuild
```

## Instalación en lsg-client

Después de compilar el addon, ejecuta la instalación para copiarlo al cliente:

```powershell
cmake --preset windows-msvc-release
cmake --install out/msvc-release --config Release
```

La instalación copia `watcher-native.node` a `C:/Dev/tesis/lsg-client/src/shared/`. Para otra ruta, modifica `CMAKE_INSTALL_PREFIX` en `CMakeLists.txt` antes de configurar.

## Pruebas manuales

Configura algún videojuego como objetivo y ábrelo o ciérralo durante la prueba para ver los eventos.

```powershell
# En main.js, modifica targets: videogameId (ID del videojuego),
# processName (nombre del ejecutable, con .exe) y title (parte del título
# de la ventana, opcional).
node main.js
```

```powershell
# En cli.cpp, modifica rules con el nombre del ejecutable
# y parte del título de la ventana (L"" para no filtrar por título).
cmake --preset windows-msvc-release
cmake --build --preset windows-msvc-release
.\out\msvc-release\Release\watcher.exe
```
