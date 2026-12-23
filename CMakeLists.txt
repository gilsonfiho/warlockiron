cmake_minimum_required(VERSION 3.20)

project(WarlockIron
    VERSION 0.2.3
    DESCRIPTION "RPG cyberpunk multi raças"
    LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Tipo de build" FORCE)
endif()

# Runtime C/C++ estático no MSVC: o executável abre sem DLL extra.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

option(WARLOCK_BUILD_TESTS "Compila os testes unitários do backend" ON)

include(cmake/Dependencies.cmake)
include(cmake/Warnings.cmake)

configure_file(src/backend/core/Version.hpp.in
    ${CMAKE_CURRENT_BINARY_DIR}/generated/core/Version.hpp @ONLY)

# ---------------------------------------------------------------------------
# Backend: simulação pura, sem raylib (vira servidor no futuro)
# ---------------------------------------------------------------------------
file(GLOB_RECURSE WARLOCK_BACKEND_SOURCES CONFIGURE_DEPENDS
    src/backend/*.cpp src/backend/*.hpp)
add_library(warlock_backend STATIC ${WARLOCK_BACKEND_SOURCES})
target_include_directories(warlock_backend PUBLIC
    src/backend
    ${CMAKE_CURRENT_BINARY_DIR}/generated)
target_link_libraries(warlock_backend PUBLIC nlohmann_json::nlohmann_json)
warlock_set_warnings(warlock_backend)

# ---------------------------------------------------------------------------
# Frontend: raylib (janela, câmera, render, HUD, menus, input)
# ---------------------------------------------------------------------------
file(GLOB_RECURSE WARLOCK_FRONTEND_SOURCES CONFIGURE_DEPENDS
    src/frontend/*.cpp src/frontend/*.hpp)
add_library(warlock_frontend STATIC ${WARLOCK_FRONTEND_SOURCES})
target_include_directories(warlock_frontend PUBLIC src/frontend)
target_link_libraries(warlock_frontend PUBLIC warlock_backend raylib)
warlock_set_warnings(warlock_frontend)

# ---------------------------------------------------------------------------
# App: main e loop do jogo
# ---------------------------------------------------------------------------
file(GLOB_RECURSE WARLOCK_APP_SOURCES CONFIGURE_DEPENDS
    src/app/*.cpp src/app/*.hpp)
add_executable(warlockiron ${WARLOCK_APP_SOURCES})
target_include_directories(warlockiron PRIVATE src/app)
target_link_libraries(warlockiron PRIVATE warlock_frontend)
target_compile_definitions(warlockiron PRIVATE
    WARLOCK_SOURCE_ASSETS="${CMAKE_CURRENT_SOURCE_DIR}/assets")
warlock_set_warnings(warlockiron)

if(MSVC)
    # Sem console no Release; o ponto de entrada continua sendo main().
    target_link_options(warlockiron PRIVATE
        $<$<NOT:$<CONFIG:Debug>>:/SUBSYSTEM:WINDOWS /ENTRY:mainCRTStartup>)
elseif(WIN32)
    target_link_options(warlockiron PRIVATE -static -static-libgcc -static-libstdc++
        $<$<NOT:$<CONFIG:Debug>>:-mwindows>)
elseif(APPLE)
    # A raylib já traz estes frameworks; listados aqui para deixar explícito.
    target_link_libraries(warlockiron PRIVATE
        "-framework Cocoa" "-framework OpenGL" "-framework IOKit" "-framework CoreVideo")
elseif(UNIX)
    target_link_options(warlockiron PRIVATE -static-libgcc -static-libstdc++)
endif()

# Copia assets/ para o lado do executável a cada build.
add_custom_command(TARGET warlockiron POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        ${CMAKE_CURRENT_SOURCE_DIR}/assets
        $<TARGET_FILE_DIR:warlockiron>/assets
    COMMENT "Copiando assets para a pasta do executável")

set_property(DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR} PROPERTY VS_STARTUP_PROJECT warlockiron)

# ---------------------------------------------------------------------------
# Testes
# ---------------------------------------------------------------------------
if(WARLOCK_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()

# ---------------------------------------------------------------------------
# Pacote: zip com executável + assets (cmake --build build --target package)
# ---------------------------------------------------------------------------
# Só o componente "jogo" entra no zip: as regras de install da raylib
# (include/, lib/, cmake/, pkgconfig) ficam de fora.
if(APPLE)
    # Bundle WarlockIron.app: executável em Contents/MacOS e assets em
    # Contents/Resources (o jogo procura ../Resources/assets).
    set(WARLOCK_APP_BUNDLE WarlockIron.app)
    configure_file(cmake/Info.plist.in
        ${CMAKE_CURRENT_BINARY_DIR}/generated/Info.plist @ONLY)
    install(TARGETS warlockiron RUNTIME DESTINATION ${WARLOCK_APP_BUNDLE}/Contents/MacOS COMPONENT jogo)
    install(DIRECTORY assets DESTINATION ${WARLOCK_APP_BUNDLE}/Contents/Resources COMPONENT jogo)
    install(FILES ${CMAKE_CURRENT_BINARY_DIR}/generated/Info.plist
        DESTINATION ${WARLOCK_APP_BUNDLE}/Contents COMPONENT jogo)
else()
    install(TARGETS warlockiron RUNTIME DESTINATION . COMPONENT jogo)
    install(DIRECTORY assets DESTINATION . COMPONENT jogo)
endif()
install(FILES README.md LICENSE THIRD_PARTY_LICENSES.md DESTINATION . COMPONENT jogo)
set(CPACK_GENERATOR ZIP)
set(CPACK_PACKAGE_NAME "WarlockIron")
set(CPACK_PACKAGE_VERSION ${PROJECT_VERSION})
if(WIN32)
    set(CPACK_SYSTEM_NAME "windows-x64")
elseif(APPLE)
    set(CPACK_SYSTEM_NAME "macos-arm64")
else()
    set(CPACK_SYSTEM_NAME "linux-x64")
endif()
set(CPACK_INCLUDE_TOPLEVEL_DIRECTORY ON)
# Empacota só o componente "jogo" (diretório de build; projeto; componente; destino).
set(CPACK_INSTALL_CMAKE_PROJECTS "${CMAKE_BINARY_DIR};WarlockIron;jogo;/")
include(CPack)
