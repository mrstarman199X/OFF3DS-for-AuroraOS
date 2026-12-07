cmake_minimum_required(VERSION 3.22)
project(OFF_AuroraOS LANGUAGES C CXX ASM)

set(CMAKE_C_STANDARD 99)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_MODULE_PATH "${CMAKE_CURRENT_LIST_DIR}/cmake" ${CMAKE_MODULE_PATH})

get_filename_component(OFF_ROOT "${CMAKE_CURRENT_LIST_DIR}/../.." ABSOLUTE)
set(AURORA_ROOT "${OFF_ROOT}/AuroraOS")
set(AURORA_SDK "${AURORA_ROOT}/sdk")
if(NOT EXISTS "${AURORA_SDK}/runtime/app.ld")
  message(FATAL_ERROR "AuroraOS SDK was not found at ${AURORA_SDK}")
endif()

set(PLAYER_TARGET_PLATFORM "libretro" CACHE STRING "" FORCE)
set(PLAYER_BUILD_EXECUTABLE OFF CACHE BOOL "" FORCE)
set(PLAYER_BUILD_LIBLCF ON CACHE BOOL "" FORCE)
set(PLAYER_AUDIO_BACKEND "libretro" CACHE STRING "" FORCE)
set(PLAYER_WITH_FREETYPE OFF CACHE BOOL "" FORCE)
set(PLAYER_WITH_BAEKMUK OFF CACHE BOOL "" FORCE)
set(PLAYER_WITH_WQY OFF CACHE BOOL "" FORCE)
set(PLAYER_WITH_HARFBUZZ OFF CACHE BOOL "" FORCE)
set(PLAYER_WITH_LHASA OFF CACHE BOOL "" FORCE)
set(PLAYER_WITH_NLOHMANN_JSON OFF CACHE BOOL "" FORCE)
set(PLAYER_ENABLE_TESTS OFF CACHE BOOL "" FORCE)
set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
set(LIBLCF_WITH_INI ON CACHE BOOL "" FORCE)
set(LIBLCF_WITH_ICU OFF CACHE BOOL "" FORCE)
set(LIBLCF_WITH_XML OFF CACHE BOOL "" FORCE)
set(LIBLCF_ENABLE_TOOLS OFF CACHE BOOL "" FORCE)
set(LIBLCF_ENABLE_TESTS OFF CACHE BOOL "" FORCE)
set(LIBLCF_ENABLE_BENCHMARKS OFF CACHE BOOL "" FORCE)
set(LIBLCF_ENABLE_INSTALL OFF CACHE BOOL "" FORCE)
set(LIBLCF_UPDATE_MIMEDB OFF CACHE BOOL "" FORCE)

find_package(ZLIB REQUIRED)
find_package(PNG REQUIRED)

add_subdirectory("${OFF_ROOT}/vendor/easyrpg-player" "${CMAKE_BINARY_DIR}/easyrpg-player")

# libretro-common's optional POSIX priority scheduling API is not present in
# devkitARM newlib. The core does not need priority-based worker threads on
# the single-core ARM9, so use its portable pthread_create path.
target_compile_definitions(retro_common PRIVATE SWITCH=1)

target_sources(EasyRPG_Player PRIVATE
  "${OFF_ROOT}/src/platform/aurora/easyrpg_frontend.cpp"
  "${OFF_ROOT}/src/platform/aurora/off_preprocess.cpp"
 )
target_link_libraries(EasyRPG_Player ${PNG_LIBRARIES} ${ZLIB_LIBRARIES})
target_include_directories(EasyRPG_Player PRIVATE
  ${PNG_INCLUDE_DIRS}
  "${AURORA_SDK}/include"
  "${OFF_ROOT}/build-home-assets"
  "${OFF_ROOT}/vendor/easyrpg-player/builds/libretro/libretro-common/include")
# The stock libretro UI conditionally compiles controller polling/mapping.
# AuroraOS maps the real 3DS buttons through this existing input path.
target_compile_definitions(EasyRPG_Player PUBLIC USE_JOYSTICK=1 SUPPORT_JOYSTICK=1)
target_compile_definitions(easyrpg_libretro PRIVATE USE_JOYSTICK=1 SUPPORT_JOYSTICK=1)

set(AURORA_RUNTIME
  app_main.c app_gfx.c app_console.c app_hid.c app_sound.c app_cam.c
  app_fs.c app_romfs.c app_sys.c app_syscalls.c app_net.c app_socket.c app_dirent.c)
set(AURORA_OS
  screen.c i2c.c power.c model.c assets.c image.c jpeg.c wavload.c
  container.c ff.c ffunicode.c diskio.c sdmmc.c
  os/Gpu9.c os/Touch9.c os/Timer9.c os/crash.c os/crash.s
  os/AppNet.c os/WiFiJoin.c os/Crypto.c os/WiFiTcp.c os/WiFiUdp.c
  os/Tls.c os/TlsRoots.c os/Json.c)

set(APP_SOURCES
  "${OFF_ROOT}/src/main.c"
  "${OFF_ROOT}/src/off_data_pack.c"
  "${OFF_ROOT}/src/platform/aurora/pthread_shim.c"
  "${OFF_ROOT}/src/platform/aurora/off_audio.c"
  "${AURORA_SDK}/runtime/app_start.s")
foreach(source IN LISTS AURORA_RUNTIME)
  list(APPEND APP_SOURCES "${AURORA_SDK}/runtime/${source}")
endforeach()
foreach(source IN LISTS AURORA_OS)
  list(APPEND APP_SOURCES "${AURORA_ROOT}/src/${source}")
endforeach()
file(GLOB BEARSSL_SOURCES CONFIGURE_DEPENDS
  "${AURORA_ROOT}/lib/bearssl/src/*/*.c")
list(APPEND APP_SOURCES ${BEARSSL_SOURCES}
  "${CMAKE_CURRENT_LIST_DIR}/app_header.s")

add_executable(OFF_Aurora ${APP_SOURCES})
set_target_properties(OFF_Aurora PROPERTIES OUTPUT_NAME "OFF")
target_include_directories(OFF_Aurora PRIVATE
  "${AURORA_SDK}/include"
  "${AURORA_ROOT}/include"
  "${AURORA_SDK}/runtime"
  "${AURORA_ROOT}/lib/bearssl/inc"
  "${AURORA_ROOT}/lib/bearssl/src")
target_compile_options(OFF_Aurora PRIVATE
  $<$<COMPILE_LANGUAGE:C>:-ffunction-sections>
  $<$<COMPILE_LANGUAGE:C>:-fdata-sections>
  $<$<COMPILE_LANGUAGE:C>:-ffreestanding>
  $<$<COMPILE_LANGUAGE:C>:-fno-builtin>
  $<$<COMPILE_LANGUAGE:C>:-O2>
  $<$<COMPILE_LANGUAGE:CXX>:-fno-exceptions>
  $<$<COMPILE_LANGUAGE:CXX>:-fno-rtti>)
target_link_options(OFF_Aurora PRIVATE
  "-T${AURORA_SDK}/runtime/app.ld"
  "-nostartfiles"
  "-nostdlib"
  "-Wl,--gc-sections"
  "-Wl,--build-id=none"
  "-Wl,--no-warn-rwx-segments"
  "-Wl,--defsym=__exidx_start=0"
  "-Wl,--defsym=__exidx_end=0")
# Keep the link group open across EasyRPG's transitive static libraries.
# The AuroraOS app is single-threaded and supplies its pthread compatibility
# functions in pthread_shim.c; the final newlib/C++ archives must be rescanned
# after liblcf, PNG, fmt and pixman have contributed their references.
target_link_libraries(OFF_Aurora PRIVATE
  "-Wl,--start-group"
  easyrpg_libretro
  stdc++ supc++ c m gcc)
set(CMAKE_CXX_STANDARD_LIBRARIES "-Wl,--end-group -lm")
set_property(TARGET OFF_Aurora PROPERTY LINKER_LANGUAGE CXX)

find_package(Python3 REQUIRED COMPONENTS Interpreter)
add_custom_command(TARGET OFF_Aurora POST_BUILD
  COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_LIST_DIR}/package_aurora.py"
          "$<TARGET_FILE:OFF_Aurora>" "${CMAKE_BINARY_DIR}/OFF.bin"
          "${CMAKE_OBJCOPY}" "${OFF_ROOT}/build-home-assets/OFF-home.png"
  BYPRODUCTS "${CMAKE_BINARY_DIR}/OFF.bin"
  COMMENT "Packaging AuroraOS OFF application")


# The save editor is a separate AuroraOS app. It links only liblcf and the
# Aurora runtime; it does not launch or embed the OFF game executable.
set(SAVE_EDITOR_SOURCES
  "${OFF_ROOT}/src/platform/aurora/off_save_editor_main.c"
  "${OFF_ROOT}/src/platform/aurora/off_save_editor.cpp"
  "${OFF_ROOT}/src/platform/aurora/pthread_shim.c"
  "${AURORA_SDK}/runtime/app_start.s"
  "${CMAKE_CURRENT_LIST_DIR}/app_header_save_editor.s")
foreach(source IN LISTS AURORA_RUNTIME)
  list(APPEND SAVE_EDITOR_SOURCES "${AURORA_SDK}/runtime/${source}")
endforeach()
foreach(source IN LISTS AURORA_OS)
  list(APPEND SAVE_EDITOR_SOURCES "${AURORA_ROOT}/src/${source}")
endforeach()
list(APPEND SAVE_EDITOR_SOURCES ${BEARSSL_SOURCES})

add_executable(OFF_Save_Editor ${SAVE_EDITOR_SOURCES})
set_target_properties(OFF_Save_Editor PROPERTIES OUTPUT_NAME "OFF-Save-Editor")
target_include_directories(OFF_Save_Editor PRIVATE
  "${AURORA_SDK}/include"
  "${AURORA_ROOT}/include"
  "${AURORA_SDK}/runtime"
  "${AURORA_ROOT}/lib/bearssl/inc"
  "${AURORA_ROOT}/lib/bearssl/src")
target_compile_options(OFF_Save_Editor PRIVATE
  $<$<COMPILE_LANGUAGE:C>:-ffunction-sections>
  $<$<COMPILE_LANGUAGE:C>:-fdata-sections>
  $<$<COMPILE_LANGUAGE:C>:-ffreestanding>
  $<$<COMPILE_LANGUAGE:C>:-fno-builtin>
  $<$<COMPILE_LANGUAGE:C>:-O2>
  $<$<COMPILE_LANGUAGE:CXX>:-fno-exceptions>
  $<$<COMPILE_LANGUAGE:CXX>:-fno-rtti>)
target_link_options(OFF_Save_Editor PRIVATE
  "-T${AURORA_SDK}/runtime/app.ld"
  "-nostartfiles" "-nostdlib" "-Wl,--gc-sections"
  "-Wl,--build-id=none" "-Wl,--no-warn-rwx-segments"
  "-Wl,--defsym=__exidx_start=0" "-Wl,--defsym=__exidx_end=0")
target_link_libraries(OFF_Save_Editor PRIVATE
  "-Wl,--start-group" lcf stdc++ supc++ c m gcc)
set_property(TARGET OFF_Save_Editor PROPERTY LINKER_LANGUAGE CXX)
add_custom_command(TARGET OFF_Save_Editor POST_BUILD
  COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_LIST_DIR}/package_aurora.py"
          "$<TARGET_FILE:OFF_Save_Editor>" "${CMAKE_BINARY_DIR}/OFF-Save-Editor.bin"
          "${CMAKE_OBJCOPY}" "${OFF_ROOT}/build-home-assets/OFF-home.png"
  BYPRODUCTS "${CMAKE_BINARY_DIR}/OFF-Save-Editor.bin"
  COMMENT "Packaging standalone OFF save editor")
