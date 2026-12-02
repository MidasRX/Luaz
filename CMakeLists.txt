cmake_minimum_required(VERSION 3.20)
project(Luaz VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)

file(GLOB LUA_CORE_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/lua-core/*.c")
list(FILTER LUA_CORE_SOURCES EXCLUDE REGEX "lua\\.c$|luac\\.c$")

set(LUAZ_SOURCES
    src/luaz_runtime.c
    src/luaz_plugin.c
    src/luaz_dll.c
    src/luaz_m1das.c
    src/luaz_json.c
    src/luaz_crypto.c
    src/luaz_fs.c
    src/luaz_api_meta.c
)

add_library(luaz SHARED ${LUA_CORE_SOURCES} ${LUAZ_SOURCES})
target_include_directories(luaz PUBLIC include lua-core)
target_compile_definitions(luaz PRIVATE _CRT_SECURE_NO_WARNINGS LUA_BUILD_AS_DLL LUA_CORE LUA_LIB LUAZ_BUILD_DLL)
if(WIN32)
    target_link_libraries(luaz PRIVATE bcrypt kernel32 user32)
endif()

add_library(luaz_static STATIC ${LUA_CORE_SOURCES} ${LUAZ_SOURCES})
target_include_directories(luaz_static PUBLIC include lua-core)
target_compile_definitions(luaz_static PRIVATE _CRT_SECURE_NO_WARNINGS)
if(WIN32)
    target_link_libraries(luaz_static PRIVATE bcrypt kernel32 user32)
endif()

add_executable(luaz_cli src/luaz_cli.c)
set_target_properties(luaz_cli PROPERTIES OUTPUT_NAME "luaz")
target_compile_definitions(luaz_cli PRIVATE _CRT_SECURE_NO_WARNINGS LUA_BUILD_AS_DLL LUAZ_USE_DLL)
target_link_libraries(luaz_cli PRIVATE luaz)

add_executable(luazc lua-core/luac.c)
target_compile_definitions(luazc PRIVATE _CRT_SECURE_NO_WARNINGS)
target_link_libraries(luazc PRIVATE luaz_static)
