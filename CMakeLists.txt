cmake_minimum_required(VERSION 3.30)

# Adoptar el nombre del proyecto a partir del nombre del directorio actual
get_filename_component(PROJECT_NAME_VAR "${CMAKE_CURRENT_SOURCE_DIR}" NAME)
project(${PROJECT_NAME_VAR} LANGUAGES CXX)

# Establecer un directorio de instalación predeterminado al inicio
set(CMAKE_INSTALL_PREFIX "C:/Dev/tesis/lsg-client/src/shared" CACHE PATH "Default install path" FORCE)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Targets

# Ejecutable CLI autónomo para pruebas locales
add_executable(${PROJECT_NAME} cli.cpp core/watcher.cpp)

# Advertencias del compilador para el ejecutable
if (MSVC)
    target_compile_options(${PROJECT_NAME} PRIVATE /W4 /WX)
else ()
    target_compile_options(${PROJECT_NAME} PRIVATE -Wall -Wextra -Werror)
endif ()

# Soporte de IntelliSense para N-API
# Solo para soporte de IntelliSense en IDEs (como CLion o VS Code). No afecta el build real.

# Buscar el ejecutable de Node.js en el PATH
find_program(NODE_EXECUTABLE NAMES node nodejs)

if (NODE_EXECUTABLE)
    # Obtener la versión de Node.js
    execute_process(
            COMMAND ${NODE_EXECUTABLE} -p "process.versions.node"
            OUTPUT_VARIABLE NODE_VER
            ERROR_QUIET OUTPUT_STRIP_TRAILING_WHITESPACE
    )
    string(REGEX REPLACE "[\r\n\"]" "" NODE_VER "${NODE_VER}")

    # Determinar la ruta de caché de node-gyp según el sistema operativo
    if (WIN32)
        file(TO_CMAKE_PATH "$ENV{LOCALAPPDATA}" LOCALAPPDATA)
        set(GYP_CACHE_DIR "${LOCALAPPDATA}/node-gyp/Cache/${NODE_VER}/include/node")
    else ()
        file(TO_CMAKE_PATH "$ENV{HOME}" HOME_DIR)
        set(GYP_CACHE_DIR "${HOME_DIR}/.node-gyp/${NODE_VER}/include/node")
    endif ()

    file(TO_CMAKE_PATH "$ENV{USERPROFILE}" USERPROFILE)
    if (NOT USERPROFILE)
        set(USERPROFILE "$ENV{HOME}")
    endif ()
    set(GYP_CACHE_LEGACY "${USERPROFILE}/.node-gyp/${NODE_VER}/include/node")

    # Obtener el directorio del ejecutable de node para buscar carpetas include contiguas
    get_filename_component(NODE_EXEC_DIR "${NODE_EXECUTABLE}" DIRECTORY)

    set(NODE_HEADER_CANDIDATES
            "${NODE_EXEC_DIR}/../include/node"
            "${GYP_CACHE_DIR}"
            "${GYP_CACHE_LEGACY}"
    )

    # Buscar los headers de desarrollo de Node.js (node_api.h)
    find_path(NODE_INCLUDE_DIR
            NAMES node_api.h
            PATHS ${NODE_HEADER_CANDIDATES}
            NO_DEFAULT_PATH
    )

    # Si no se encuentran los headers, descargarlas automáticamente con node-gyp
    if (NOT NODE_INCLUDE_DIR)
        message(STATUS "N-API IntelliSense: Node.js headers not found. Running 'node-gyp install'...")
        if (WIN32)
            set(NPX_CMD "npx.cmd")
        else ()
            set(NPX_CMD "npx")
        endif ()
        execute_process(
                COMMAND ${NPX_CMD} node-gyp install
                OUTPUT_QUIET ERROR_QUIET
        )
        # Intentar buscar nuevamente después de la instalación
        unset(NODE_INCLUDE_DIR CACHE)
        find_path(NODE_INCLUDE_DIR
                NAMES node_api.h
                PATHS ${NODE_HEADER_CANDIDATES}
                NO_DEFAULT_PATH
        )
    endif ()
endif ()

# Buscar los headers de node-addon-api (napi.h)
find_path(NODE_ADDON_API_DIR
        NAMES napi.h
        PATHS "${CMAKE_SOURCE_DIR}/node_modules/node-addon-api"
        NO_DEFAULT_PATH
)

# Habilitar el target de IntelliSense si se resolvieron todos los headers
if (NODE_ADDON_API_DIR AND NODE_INCLUDE_DIR)
    # Obtener la versión de N-API
    execute_process(
            COMMAND ${NODE_EXECUTABLE} -p "process.versions.napi"
            OUTPUT_VARIABLE NAPI_VER
            ERROR_QUIET OUTPUT_STRIP_TRAILING_WHITESPACE
    )
    if (NOT NAPI_VER)
        set(NAPI_VER "8")
    endif ()

    add_library(napi_intellisense OBJECT
            src/watcher.h src/watcher.cc core/watcher.cpp
    )
    
    # Se incluye como SYSTEM para evitar advertencias de compilación en librerías externas
    target_include_directories(napi_intellisense SYSTEM PRIVATE
            "${NODE_ADDON_API_DIR}"
            "${NODE_INCLUDE_DIR}"
    )
    
    target_compile_definitions(napi_intellisense PRIVATE
            BUILDING_NODE_EXTENSION
            NAPI_CPP_EXCEPTIONS
            NAPI_VERSION=${NAPI_VER}
    )
    
    # Advertencias del compilador para el target de IntelliSense
    if (MSVC)
        target_compile_options(napi_intellisense PRIVATE /W4 /WX)
    else ()
        target_compile_options(napi_intellisense PRIVATE -Wall -Wextra -Werror)
    endif ()
    
    message(STATUS "N-API IntelliSense enabled (NAPI_VERSION=${NAPI_VER})")
    message(STATUS "  node-addon-api : ${NODE_ADDON_API_DIR}")
    message(STATUS "  Node.js headers: ${NODE_INCLUDE_DIR}")
else ()
    if (NOT NODE_ADDON_API_DIR)
        message(STATUS "N-API IntelliSense: Run 'npm install' to get node-addon-api.")
    endif ()
    if (NOT NODE_INCLUDE_DIR)
        message(STATUS "N-API IntelliSense: Node.js headers not found.")
    endif ()
endif ()

# Instalación
# Solo instalamos el addon nativo de Node.js si ha sido compilado externamente por node-gyp.
# El ejecutable CLI de pruebas locales (watcher.exe) no se despliega al directorio compartido.
# Usamos OPTIONAL para evitar que falle la instalación si el archivo aún no ha sido compilado.
install(FILES "${CMAKE_SOURCE_DIR}/build/Release/watcher-native.node" DESTINATION . OPTIONAL)
