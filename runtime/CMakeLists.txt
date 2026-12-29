# ---------------------------------------------------------------------------
# CBGHPPC: the recompiled game code (generated/ppc), compiled as one static lib.
# ---------------------------------------------------------------------------
file(GLOB CBGH_PPC_SOURCES CONFIGURE_DEPENDS ${CBGH_GENERATED_DIR}/ppc_recomp.*.cpp)
add_library(CBGHPPC STATIC ${CBGH_PPC_SOURCES} ${CBGH_GENERATED_DIR}/ppc_func_mapping.cpp)

target_include_directories(CBGHPPC PUBLIC
    ${CBGH_GENERATED_DIR}
    ${XR_DIR}/thirdparty/simde
    ${CMAKE_CURRENT_SOURCE_DIR}/include)

# Every generated file sees our hooks first (timebase, checked indirect calls).
set(CBGH_HOOKS_HEADER ${CMAKE_CURRENT_SOURCE_DIR}/include/cbgh_ppc_hooks.h)

if(MSVC) # clang-cl
    target_compile_options(CBGHPPC PUBLIC /FI${CBGH_HOOKS_HEADER} -msse4.1)
    # Always optimise the generated code: unoptimised it uses enormous stack frames.
    target_compile_options(CBGHPPC PRIVATE /W0 /O2 /clang:-fno-strict-aliasing)
else()
    target_compile_options(CBGHPPC PUBLIC "SHELL:-include \"${CBGH_HOOKS_HEADER}\"" -msse4.1)
    target_compile_options(CBGHPPC PRIVATE -w -O2 -fno-strict-aliasing)
endif()

# The 113k-line declarations header is included by all ~440 files.
target_precompile_headers(CBGHPPC PRIVATE ${CBGH_GENERATED_DIR}/ppc_recomp_shared.h)

# ---------------------------------------------------------------------------
# CBGHRecomp: the host program
# ---------------------------------------------------------------------------
find_package(Python3 REQUIRED COMPONENTS Interpreter)
find_package(Threads REQUIRED)

file(GLOB_RECURSE CBGH_RUNTIME_SOURCES CONFIGURE_DEPENDS
    ${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/*.h)
file(GLOB_RECURSE CBGH_KERNEL_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/src/kernel/*.cpp)

# Logging stubs for every import not implemented under src/kernel.
set(CBGH_STUBS_CPP ${CMAKE_CURRENT_BINARY_DIR}/import_stubs.cpp)
add_custom_command(
    OUTPUT ${CBGH_STUBS_CPP}
    COMMAND Python3::Interpreter ${CBGH_ROOT}/tools/gen_import_stubs.py
            ${CBGH_GENERATED_DIR}/ppc_recomp_shared.h
            ${CMAKE_CURRENT_SOURCE_DIR}/src/kernel
            ${CBGH_STUBS_CPP}
    DEPENDS ${CBGH_ROOT}/tools/gen_import_stubs.py ${CBGH_GENERATED_DIR}/ppc_recomp_shared.h ${CBGH_KERNEL_SOURCES}
    COMMENT "Generating import stubs")

# The renderer bridge is compiled with Xenia's settings (C++17, its include paths).
list(FILTER CBGH_RUNTIME_SOURCES EXCLUDE REGEX "/src/(gpu/xenia_bridge|apu/xenia_apu_bridge)\\.cpp$")
if(CBGH_RENDERER)
    add_library(FrRenderer STATIC ${CMAKE_CURRENT_SOURCE_DIR}/src/gpu/xenia_bridge.cpp
                            ${CMAKE_CURRENT_SOURCE_DIR}/src/apu/xenia_apu_bridge.cpp)
    xe_target(FrRenderer)
    target_include_directories(FrRenderer PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src ${XE_TP}/stb ${CBGH_VERSION_INCLUDE})
    target_link_libraries(FrRenderer PUBLIC xe_gpu xe_apu)
    if(WIN32)
        target_link_libraries(FrRenderer PUBLIC xe_gpu_d3d12 dxguid)
        target_compile_definitions(FrRenderer PRIVATE CBGH_HAVE_D3D12=1)
    endif()
else()
    add_library(FrRenderer STATIC ${CMAKE_CURRENT_SOURCE_DIR}/renderer_stub/renderer_stub.cpp
                            ${CMAKE_CURRENT_SOURCE_DIR}/renderer_stub/apu_stub.cpp)
    target_include_directories(FrRenderer PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
endif()

add_executable(CBGHRecomp ${CBGH_RUNTIME_SOURCES} ${CBGH_STUBS_CPP})
# The F1 menu's pictures, inside the program (menu_art.cpp).
file(GLOB CBGH_ART_FILES CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/launcher/art/*.png)
set_source_files_properties(${CMAKE_CURRENT_SOURCE_DIR}/src/menu_art.cpp PROPERTIES
                            COMPILE_DEFINITIONS "CBGH_ART_DIR=\"${CMAKE_SOURCE_DIR}/launcher\"" OBJECT_DEPENDS "${CBGH_ART_FILES}")
if(WIN32)
    # The game's icon (launcher/game.ico): the exe and its window (Xenia loads MAINICON).
    target_sources(CBGHRecomp PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/cbghrecomp.rc)
    set_source_files_properties(${CMAKE_CURRENT_SOURCE_DIR}/cbghrecomp.rc PROPERTIES
                                OBJECT_DEPENDS "${CMAKE_SOURCE_DIR}/launcher/game.ico;${CMAKE_SOURCE_DIR}/launcher/versioninfo.rc;${CMAKE_BINARY_DIR}/generated_include/cbgh_version_rc.h")
endif()
# XenonUtils headers come via the XenonUtils link (after CBGHPPC, so the generated
# ppc_context.h wins over the template of the same name).
target_include_directories(CBGHRecomp PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src ${XR_DIR}/thirdparty/TinySHA1 ${CBGH_VERSION_INCLUDE})
target_link_libraries(CBGHRecomp PRIVATE CBGHPPC FrRenderer XenonUtils Threads::Threads)

if(CBGH_HAVE_SDL)
    target_link_libraries(CBGHRecomp PRIVATE SDL2::SDL2-static)
    target_compile_definitions(CBGHRecomp PRIVATE CBGH_HAVE_SDL=1)
endif()

if(WIN32)
    target_compile_definitions(CBGHRecomp PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN _CRT_SECURE_NO_WARNINGS)
    if(MINGW)
        target_link_libraries(CBGHRecomp PRIVATE xinput1_4 winmm dxgi mfplat mfreadwrite mfuuid ole32)
        # Guest code recurses deeply; give the main thread a big stack too.
        # The map file lets tools/resolve_profile.py name profiled addresses.
        target_link_options(CBGHRecomp PRIVATE -Wl,--stack,16777216 -Wl,-Map=$<TARGET_FILE_DIR:CBGHRecomp>/CBGHRecomp.map)
        # A windowed app (no console window); main() stays the entry point.
        target_link_options(CBGHRecomp PRIVATE -Wl,--subsystem,windows)
        # Release builds drop the symbol/debug sections (the .map above keeps the names for
        # tools/resolve_profile.py); smaller exe, fewer antivirus false positives.
        target_link_options(CBGHRecomp PRIVATE $<$<CONFIG:Release>:-s>)
    else()
        target_link_libraries(CBGHRecomp PRIVATE xinput winmm dxgi mfplat mfreadwrite mfuuid ole32)
        target_link_options(CBGHRecomp PRIVATE /MAP:$<TARGET_FILE_DIR:CBGHRecomp>/CBGHRecomp.map /SUBSYSTEM:WINDOWS /ENTRY:mainCRTStartup)
    endif()
endif()
if(MSVC)
    target_compile_options(CBGHRecomp PRIVATE /clang:-fno-strict-aliasing -Wno-unused-parameter)
    # Guest code recurses deeply; give the main thread a big stack too.
    target_link_options(CBGHRecomp PRIVATE /STACK:16777216)
else()
    target_compile_options(CBGHRecomp PRIVATE -fno-strict-aliasing -Wall -Wno-unused-parameter -Wno-unused-function)
endif()

# HD replacements for the game's button icons (assets/hd_textures, see prompts.cpp).
if(EXISTS ${CMAKE_SOURCE_DIR}/assets/hd_textures)
    add_custom_command(TARGET CBGHRecomp POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_directory ${CMAKE_SOURCE_DIR}/assets/hd_textures
                $<TARGET_FILE_DIR:CBGHRecomp>/hd_textures)
endif()
