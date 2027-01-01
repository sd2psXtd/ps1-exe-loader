cmake_minimum_required(VERSION 3.20)
project(ps1_exe_loader VERSION 1.1.0 LANGUAGES C ASM)
set(SDK_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../ps1-mmce" CACHE PATH "PS1 MMCE SDK")
include("${CMAKE_CURRENT_LIST_DIR}/cmake/require-ps1-mmce.cmake")
require_ps1_mmce("${SDK_ROOT}")
if(NOT TARGET psx_mmce)
    set(PS1_MMCE_BUILD_TESTS OFF CACHE BOOL "" FORCE)
    set(PS1_MMCE_LTO ${CMAKE_CROSSCOMPILING} CACHE BOOL "" FORCE)
    add_subdirectory("${SDK_ROOT}" sdk)
endif()
add_library(psx_exe STATIC src/psx_exe.c src/link_speed.c)
target_include_directories(psx_exe PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src")
target_link_libraries(psx_exe PUBLIC psx_mmce)
target_compile_options(psx_exe PRIVATE -Wall -Wextra -Werror)
if(CMAKE_CROSSCOMPILING)
    find_package(Python3 REQUIRED COMPONENTS Interpreter)
    target_compile_options(psx_exe PRIVATE -Os -flto -ffreestanding -fno-builtin)
    add_custom_command(OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/loader-layout.ld"
        COMMAND Python3::Interpreter "${CMAKE_CURRENT_SOURCE_DIR}/tools/loader_layout.py"
            "${CMAKE_CURRENT_BINARY_DIR}/loader-layout.ld"
        DEPENDS tools/loader_layout.py src/loader_layout.h VERBATIM)
    add_executable(mmce-loader_elf src/loader.c src/loader_start.S src/loader_handoff.S src/loader_tail.S
        src/loader_bios.c src/loader_bios.S src/psx_exe.c src/link_speed.c src/platform.c src/gpu.c
        "${CMAKE_CURRENT_BINARY_DIR}/loader-layout.ld")
    set_target_properties(mmce-loader_elf PROPERTIES OUTPUT_NAME mmce-loader SUFFIX .elf)
    target_include_directories(mmce-loader_elf PRIVATE src)
    target_link_libraries(mmce-loader_elf PRIVATE psx_mmce)
    target_compile_options(mmce-loader_elf PRIVATE -Os -flto -ffreestanding -fno-builtin
        -fno-stack-protector -fno-strict-aliasing -ffunction-sections -fdata-sections
        -Wall -Wextra -Werror)
    target_link_options(mmce-loader_elf PRIVATE -Os -nostdlib -static -no-pie -flto
        "-Wl,--build-id=none,--gc-sections,-Map=${CMAKE_CURRENT_BINARY_DIR}/mmce-loader.map"
        "-L${CMAKE_CURRENT_BINARY_DIR}" "-T${CMAKE_CURRENT_SOURCE_DIR}/loader.ld")
    set_property(TARGET mmce-loader_elf APPEND PROPERTY LINK_DEPENDS
        "${CMAKE_CURRENT_SOURCE_DIR}/loader.ld" "${CMAKE_CURRENT_BINARY_DIR}/loader-layout.ld")
    add_custom_command(OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/mmce-loader.bin"
        COMMAND ${CMAKE_OBJCOPY} -O binary $<TARGET_FILE:mmce-loader_elf>
            "${CMAKE_CURRENT_BINARY_DIR}/mmce-loader.bin"
        DEPENDS mmce-loader_elf VERBATIM)
    add_custom_command(OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/mmce-loader.exe"
        COMMAND Python3::Interpreter "${CMAKE_CURRENT_SOURCE_DIR}/tools/mkloaderexe.py"
            "${CMAKE_CURRENT_BINARY_DIR}/mmce-loader.bin" "${CMAKE_CURRENT_BINARY_DIR}/mmce-loader.exe"
        DEPENDS "${CMAKE_CURRENT_BINARY_DIR}/mmce-loader.bin" tools/mkloaderexe.py
            tools/loader_layout.py src/loader_layout.h VERBATIM)
    add_custom_target(mmce-loader_exe ALL DEPENDS "${CMAKE_CURRENT_BINARY_DIR}/mmce-loader.exe")
    function(psx_embed_loader target)
        set(root "${CMAKE_CURRENT_FUNCTION_LIST_DIR}")
        get_target_property(loader_dir mmce-loader_elf BINARY_DIR)
        set(output "${CMAKE_CURRENT_BINARY_DIR}/${target}_loader.S")
        add_custom_command(OUTPUT "${output}"
            COMMAND Python3::Interpreter "${root}/tools/embed_loader.py"
                "${loader_dir}/mmce-loader.bin" "${output}"
            DEPENDS mmce-loader_exe "${loader_dir}/mmce-loader.bin" "${root}/tools/embed_loader.py" VERBATIM)
        target_sources(${target} PRIVATE "${output}" "${root}/src/launch.c" "${root}/src/launch_handoff.S")
        target_link_libraries(${target} PRIVATE psx_exe)
    endfunction()
else()
    enable_testing()
    foreach(name psx_exe link_speed loader_bios)
        add_executable(${name}_test tests/${name}_test.c src/${name}.c)
        target_include_directories(${name}_test PRIVATE src "${SDK_ROOT}/src")
        target_compile_options(${name}_test PRIVATE -Wall -Wextra -Werror -UNDEBUG
            -fsanitize=address,undefined -fno-omit-frame-pointer)
        target_link_options(${name}_test PRIVATE -fsanitize=address,undefined)
        add_test(NAME ${name}_test COMMAND ${name}_test)
    endforeach()
    target_compile_definitions(loader_bios_test PRIVATE LOADER_BIOS_TEST)
endif()
