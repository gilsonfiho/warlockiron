include(FetchContent)
set(FETCHCONTENT_QUIET ON)
# Dependências antigas declaram cmake_minimum_required < 3.5 (removido no CMake 4).
set(CMAKE_POLICY_VERSION_MINIMUM 3.5)

# raylib 5.5 -----------------------------------------------------------------
set(BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(BUILD_GAMES OFF CACHE BOOL "" FORCE)
set(CUSTOMIZE_BUILD OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_WAYLAND OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_X11 ON CACHE BOOL "" FORCE)
FetchContent_Declare(raylib
    URL https://github.com/raysan5/raylib/archive/refs/tags/5.5.tar.gz
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE)

# nlohmann/json 3.11.3 -------------------------------------------------------
set(JSON_BuildTests OFF CACHE INTERNAL "")
FetchContent_Declare(nlohmann_json
    URL https://github.com/nlohmann/json/releases/download/v3.11.3/json.tar.xz
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE)

# doctest 2.4.11 -------------------------------------------------------------
FetchContent_Declare(doctest
    URL https://github.com/doctest/doctest/archive/refs/tags/v2.4.11.tar.gz
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
set(DOCTEST_NO_INSTALL ON CACHE BOOL "" FORCE)

FetchContent_MakeAvailable(raylib nlohmann_json doctest)

# Dependências de terceiros não devem quebrar o build por warnings.
if(TARGET raylib)
    set_target_properties(raylib PROPERTIES SYSTEM ON)
endif()
