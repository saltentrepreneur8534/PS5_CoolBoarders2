#!/usr/bin/env python3
"""Idempotently patch .deps/cb2-upstream for PS5 (RADV VK_KHR_display, Zen 2 fibers, no OpenGL)."""
import pathlib
import re
import subprocess
import sys

upstream = pathlib.Path(sys.argv[1]).resolve()
ps5_src = pathlib.Path(sys.argv[2]).resolve()

def patch_file(path: pathlib.Path, marker: str, ops: list[tuple[str, str, str]]):
    text = path.read_text(encoding="utf-8")
    if marker in text:
        print(f"ALREADY PATCHED: {path.relative_to(upstream)}")
        return
    for kind, pattern, repl in ops:
        if kind == "lit":
            if pattern not in text:
                raise SystemExit(f"ERROR: literal anchor not found in {path}:\n{pattern[:220]}")
            text = text.replace(pattern, repl, 1)
        elif kind == "re":
            new_text, n = re.subn(pattern, repl, text, count=1, flags=re.MULTILINE | re.DOTALL)
            if n != 1:
                raise SystemExit(f"ERROR: regex anchor not found in {path}:\n{pattern[:220]}")
            text = new_text
    path.write_text(text, encoding="utf-8")
    print(f"PATCHED: {path.relative_to(upstream)}")

# 1. CorrieDivitt CMakeLists.txt
patch_file(
    upstream / "CMakeLists.txt",
    "# PS5_CB2_PATCHED",
    [
        (
            "lit",
            'set(PSX_SETUP_WIZARD ON CACHE BOOL\n    "Advertise first-run setup wizard + Generate & rebuild in recomp-ui" FORCE)',
            '# PS5_CB2_PATCHED\n'
            'if(NOT PS5)\n'
            '    set(PSX_SETUP_WIZARD ON CACHE BOOL\n'
            '        "Advertise first-run setup wizard + Generate & rebuild in recomp-ui" FORCE)\n'
            'endif()'
        ),
        (
            "lit",
            '    EXTRAS_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/src/mods/skip_intro.c"\n'
            '                   "${CMAKE_CURRENT_SOURCE_DIR}/src/mods/loadq_trace.c"\n'
            '                   "${CMAKE_CURRENT_SOURCE_DIR}/src/mods/unlocks.c"\n'
            '                   "${CMAKE_CURRENT_SOURCE_DIR}/src/mods/charge_meter.c"',
            '    EXTRAS_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/src/mods/skip_intro.c"\n'
            '                   "${CMAKE_CURRENT_SOURCE_DIR}/src/mods/loadq_trace.c"\n'
            '                   "${CMAKE_CURRENT_SOURCE_DIR}/src/mods/unlocks.c"'
        ),
    ],
)

# 2. psxrecomp/runtime/src/gpu_vk_renderer.c
patch_file(
    upstream / "psxrecomp/runtime/src/gpu_vk_renderer.c",
    "PS5_RADV_VK_PATCHED",
    [
        (
            "re",
            r'(#include\s+"psx_sdl\.h"\r?\n)(.*?)(#include\s+<vulkan/vulkan\.h>)',
            r'\1/* PS5_RADV_VK_PATCHED */\n'
            r'#if !defined(PS5)\n'
            r'\2'
            r'#endif\n'
            r'\3\n'
            r'#if defined(PS5)\n'
            r'extern VKAPI_ATTR PFN_vkVoidFunction VKAPI_CALL vk_icdGetInstanceProcAddr(VkInstance instance, const char *pName);\n'
            r'#endif'
        ),
        (
            "lit",
            'static int create_instance(void) {\n'
            '    unsigned ext_count = 0;\n'
            '#if defined(PSX_SDL3)\n'
            '    const char *const *sdl_exts = SDL_Vulkan_GetInstanceExtensions(&ext_count);\n'
            '    if (!sdl_exts)\n'
            '        return vk_die("SDL_Vulkan_GetInstanceExtensions failed");\n'
            '    const char *exts[16];\n'
            '    if (ext_count > 16) ext_count = 16;\n'
            '    for (unsigned i = 0; i < ext_count; ++i) exts[i] = sdl_exts[i];\n'
            '#else\n'
            '    if (!SDL_Vulkan_GetInstanceExtensions(s_win, &ext_count, NULL))\n'
            '        return vk_die("SDL_Vulkan_GetInstanceExtensions(count) failed");\n'
            '    const char *exts[16];\n'
            '    if (ext_count > 16) ext_count = 16;\n'
            '    if (!SDL_Vulkan_GetInstanceExtensions(s_win, &ext_count, exts))\n'
            '        return vk_die("SDL_Vulkan_GetInstanceExtensions(list) failed");\n'
            '#endif',
            'static int create_instance(void) {\n'
            '#if defined(PS5)\n'
            '    const char *exts[2] = {\n'
            '        VK_KHR_SURFACE_EXTENSION_NAME,\n'
            '        VK_KHR_DISPLAY_EXTENSION_NAME,\n'
            '    };\n'
            '    unsigned ext_count = 2;\n'
            '#else\n'
            '    unsigned ext_count = 0;\n'
            '#if defined(PSX_SDL3)\n'
            '    const char *const *sdl_exts = SDL_Vulkan_GetInstanceExtensions(&ext_count);\n'
            '    if (!sdl_exts)\n'
            '        return vk_die("SDL_Vulkan_GetInstanceExtensions failed");\n'
            '    const char *exts[16];\n'
            '    if (ext_count > 16) ext_count = 16;\n'
            '    for (unsigned i = 0; i < ext_count; ++i) exts[i] = sdl_exts[i];\n'
            '#else\n'
            '    if (!SDL_Vulkan_GetInstanceExtensions(s_win, &ext_count, NULL))\n'
            '        return vk_die("SDL_Vulkan_GetInstanceExtensions(count) failed");\n'
            '    const char *exts[16];\n'
            '    if (ext_count > 16) ext_count = 16;\n'
            '    if (!SDL_Vulkan_GetInstanceExtensions(s_win, &ext_count, exts))\n'
            '        return vk_die("SDL_Vulkan_GetInstanceExtensions(list) failed");\n'
            '#endif\n'
            '#endif'
        ),
        (
            "lit",
            'int vk_renderer_init_context(SDL_Window *win) {\n'
            '    s_win = win;\n'
            '#if defined(PSX_SDL3)\n'
            '    if (!SDL_Vulkan_LoadLibrary(NULL))\n'
            '#else\n'
            '    if (SDL_Vulkan_LoadLibrary(NULL) != 0)\n'
            '#endif\n'
            '        return vk_die("SDL_Vulkan_LoadLibrary failed (no Vulkan ICD?)");\n'
            '    p_vkGetInstanceProcAddr =\n'
            '        (PFN_vkGetInstanceProcAddr)SDL_Vulkan_GetVkGetInstanceProcAddr();\n'
            '    if (!p_vkGetInstanceProcAddr) return vk_die("no vkGetInstanceProcAddr from SDL");\n'
            '\n'
            '    if (!load_global_funcs()) return 0;\n'
            '    if (!create_instance()) return 0;\n'
            '    if (!load_instance_funcs()) return 0;\n'
            '#if defined(PSX_SDL3)\n'
            '    if (!SDL_Vulkan_CreateSurface(s_win, s_instance, NULL, &s_surface))\n'
            '#else\n'
            '    if (!SDL_Vulkan_CreateSurface(s_win, s_instance, &s_surface))\n'
            '#endif\n'
            '        return vk_die("SDL_Vulkan_CreateSurface failed");',
            '#if defined(PS5)\n'
            'static int ps5_create_display_surface(void) {\n'
            '    PFN_vkGetPhysicalDeviceDisplayPropertiesKHR p_get_displays =\n'
            '        (PFN_vkGetPhysicalDeviceDisplayPropertiesKHR)p_vkGetInstanceProcAddr(\n'
            '            s_instance, "vkGetPhysicalDeviceDisplayPropertiesKHR");\n'
            '    PFN_vkGetDisplayModePropertiesKHR p_get_modes =\n'
            '        (PFN_vkGetDisplayModePropertiesKHR)p_vkGetInstanceProcAddr(\n'
            '            s_instance, "vkGetDisplayModePropertiesKHR");\n'
            '    PFN_vkCreateDisplayPlaneSurfaceKHR p_create_surf =\n'
            '        (PFN_vkCreateDisplayPlaneSurfaceKHR)p_vkGetInstanceProcAddr(\n'
            '            s_instance, "vkCreateDisplayPlaneSurfaceKHR");\n'
            '    if (!p_get_displays || !p_get_modes || !p_create_surf)\n'
            '        return vk_die("PS5: missing VK_KHR_display entry points");\n'
            '\n'
            '    uint32_t dev_n = 1;\n'
            '    VkPhysicalDevice phys = VK_NULL_HANDLE;\n'
            '    VkResult r = p_vkEnumeratePhysicalDevices(s_instance, &dev_n, &phys);\n'
            '    if ((r != VK_SUCCESS && r != VK_INCOMPLETE) || dev_n == 0)\n'
            '        return vk_die("PS5: no Vulkan physical device");\n'
            '\n'
            '    uint32_t disp_n = 1;\n'
            '    VkDisplayPropertiesKHR disp;\n'
            '    r = p_get_displays(phys, &disp_n, &disp);\n'
            '    if ((r != VK_SUCCESS && r != VK_INCOMPLETE) || disp_n == 0)\n'
            '        return vk_die("PS5: vkGetPhysicalDeviceDisplayPropertiesKHR failed");\n'
            '\n'
            '    uint32_t mode_n = 2;\n'
            '    VkDisplayModePropertiesKHR modes[2];\n'
            '    r = p_get_modes(phys, disp.display, &mode_n, modes);\n'
            '    if ((r != VK_SUCCESS && r != VK_INCOMPLETE) || mode_n == 0)\n'
            '        return vk_die("PS5: vkGetDisplayModePropertiesKHR failed");\n'
            '\n'
            '    VkDisplaySurfaceCreateInfoKHR si = { VK_STRUCTURE_TYPE_DISPLAY_SURFACE_CREATE_INFO_KHR };\n'
            '    si.displayMode = modes[0].displayMode;\n'
            '    si.transform = VK_SURFACE_TRANSFORM_IDENTITY_BIT_KHR;\n'
            '    si.alphaMode = VK_DISPLAY_PLANE_ALPHA_OPAQUE_BIT_KHR;\n'
            '    si.imageExtent = disp.physicalResolution;\n'
            '    if (p_create_surf(s_instance, &si, NULL, &s_surface) != VK_SUCCESS)\n'
            '        return vk_die("PS5: vkCreateDisplayPlaneSurfaceKHR failed");\n'
            '    return 1;\n'
            '}\n'
            '#endif\n'
            '\n'
            'int vk_renderer_init_context(SDL_Window *win) {\n'
            '    s_win = win;\n'
            '#if defined(PS5)\n'
            '    p_vkGetInstanceProcAddr = vk_icdGetInstanceProcAddr;\n'
            '#else\n'
            '#if defined(PSX_SDL3)\n'
            '    if (!SDL_Vulkan_LoadLibrary(NULL))\n'
            '#else\n'
            '    if (SDL_Vulkan_LoadLibrary(NULL) != 0)\n'
            '#endif\n'
            '        return vk_die("SDL_Vulkan_LoadLibrary failed (no Vulkan ICD?)");\n'
            '    p_vkGetInstanceProcAddr =\n'
            '        (PFN_vkGetInstanceProcAddr)SDL_Vulkan_GetVkGetInstanceProcAddr();\n'
            '    if (!p_vkGetInstanceProcAddr) return vk_die("no vkGetInstanceProcAddr from SDL");\n'
            '#endif\n'
            '\n'
            '    if (!load_global_funcs()) return 0;\n'
            '    if (!create_instance()) return 0;\n'
            '    if (!load_instance_funcs()) return 0;\n'
            '#if defined(PS5)\n'
            '    if (!ps5_create_display_surface()) return 0;\n'
            '#else\n'
            '#if defined(PSX_SDL3)\n'
            '    if (!SDL_Vulkan_CreateSurface(s_win, s_instance, NULL, &s_surface))\n'
            '#else\n'
            '    if (!SDL_Vulkan_CreateSurface(s_win, s_instance, &s_surface))\n'
            '#endif\n'
            '        return vk_die("SDL_Vulkan_CreateSurface failed");\n'
            '#endif'
        ),
    ],
)

# 3. psxrecomp/runtime/runtime.cmake
patch_file(
    upstream / "psxrecomp/runtime/runtime.cmake",
    "# PS5_RUNTIME_PATCHED",
    [
        (
            "lit",
            '    ${PSXRECOMP_ROOT}/runtime/src/gpu_gl_renderer.c',
            '    # PS5_RUNTIME_PATCHED\n'
            '    $<IF:$<BOOL:${PS5}>,' + str(ps5_src / 'gpu_gl_stub.c') + ',${PSXRECOMP_ROOT}/runtime/src/gpu_gl_renderer.c>'
        ),
        (
            "lit",
            '    ${PSXRECOMP_ROOT}/runtime/src/psx_fiber.c',
            '    $<IF:$<BOOL:${PS5}>,' + str(ps5_src / 'psx_fiber_ps5.c') + ',${PSXRECOMP_ROOT}/runtime/src/psx_fiber.c>'
        ),
        (
            "lit",
            '            # No recomp-ui checkout (PSX_RECOMP_UI=OFF): same resolution inline.\n'
            '            find_package(OpenGL)',
            '            # No recomp-ui checkout (PSX_RECOMP_UI=OFF): same resolution inline.\n'
            '            if(NOT PS5)\n'
            '            find_package(OpenGL)'
        ),
        (
            "lit",
            '            elseif(OPENGL_opengl_LIBRARY)\n'
            '                target_link_libraries(${target} PRIVATE "${OPENGL_opengl_LIBRARY}")\n'
            '            endif()\n'
            '        endif()',
            '            elseif(OPENGL_opengl_LIBRARY)\n'
            '                target_link_libraries(${target} PRIVATE "${OPENGL_opengl_LIBRARY}")\n'
            '            endif()\n'
            '            endif()\n'
            '        endif()'
        ),
        (
            "lit",
            '        if(CMAKE_SYSTEM_NAME STREQUAL "Linux")',
            '        if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND NOT PS5)'
        ),
    ],
)

# 4. psxrecomp/runtime/src/debug_server.c: define INADDR_LOOPBACK on PS5
dbg_file = upstream / "psxrecomp/runtime/src/debug_server.c"
dbg_text = dbg_file.read_text(encoding="utf-8")
if "PS5_DEBUG_SERVER_PATCHED" not in dbg_text:
    shim = (
        "/* PS5_DEBUG_SERVER_PATCHED */\n"
        "#if defined(PS5) && !defined(INADDR_LOOPBACK)\n"
        "#define INADDR_LOOPBACK 0x7f000001u\n"
        "#endif\n"
    )
    if '#include "debug_socket_io.h"\n' in dbg_text:
        dbg_text = dbg_text.replace('#include "debug_socket_io.h"\n', '#include "debug_socket_io.h"\n' + shim, 1)
    else:
        dbg_text = shim + dbg_text
    dbg_file.write_text(dbg_text, encoding="utf-8")
    print(f"PATCHED: {dbg_file.relative_to(upstream)}")
else:
    print(f"ALREADY PATCHED: {dbg_file.relative_to(upstream)}")

# 5. psxrecomp/runtime/src/dma.c: map C11 timespec_get -> clock_gettime on PS5
dma_file = upstream / "psxrecomp/runtime/src/dma.c"
dma_text = dma_file.read_text(encoding="utf-8")
if "PS5_DMA_TIMESPEC_PATCHED" not in dma_text:
    ts_shim = (
        "/* PS5_DMA_TIMESPEC_PATCHED */\n"
        "#if defined(PS5) && !defined(PS5_TIMESPEC_GET_SHIM)\n"
        "#define PS5_TIMESPEC_GET_SHIM 1\n"
        "#include <time.h>\n"
        "#ifndef TIME_UTC\n"
        "#define TIME_UTC 1\n"
        "#endif\n"
        "static inline int ps5_timespec_get(struct timespec *ts, int base) {\n"
        "    (void)base;\n"
        "    return (clock_gettime(CLOCK_REALTIME, ts) == 0) ? TIME_UTC : 0;\n"
        "}\n"
        "#define timespec_get ps5_timespec_get\n"
        "#endif\n"
    )
    if "#include <time.h>\n" in dma_text:
        dma_text = dma_text.replace("#include <time.h>\n", "#include <time.h>\n" + ts_shim, 1)
    else:
        dma_text = ts_shim + dma_text
    dma_file.write_text(dma_text, encoding="utf-8")
    print(f"PATCHED: {dma_file.relative_to(upstream)}")
else:
    print(f"ALREADY PATCHED: {dma_file.relative_to(upstream)}")

# 6. psxrecomp/runtime/src/main.cpp: anchor exe_dir_from_argv() to /app0 on PS5
main_file = upstream / "psxrecomp/runtime/src/main.cpp"
main_text = main_file.read_text(encoding="utf-8")
if "PS5_EXE_DIR_PATCHED" not in main_text:
    anchor = "static std::filesystem::path exe_dir_from_argv(const char* argv0) {\n    namespace fs = std::filesystem;"
    repl = (
        "static std::filesystem::path exe_dir_from_argv(const char* argv0) {\n"
        "    namespace fs = std::filesystem;\n"
        "/* PS5_EXE_DIR_PATCHED */\n"
        "#if defined(PS5)\n"
        "    (void)argv0;\n"
        "    return fs::path(\"/app0\");\n"
        "#endif"
    )
    if anchor not in main_text:
        raise SystemExit("ERROR: exe_dir_from_argv anchor not found in main.cpp")
    main_text = main_text.replace(anchor, repl, 1)
    main_file.write_text(main_text, encoding="utf-8")
    print(f"PATCHED: {main_file.relative_to(upstream)}")
else:
    print(f"ALREADY PATCHED: {main_file.relative_to(upstream)}")

# 7. psxrecomp/runtime/include/regional_launch.h: skip Windows multi-backend catalog on PS5
reg_file = upstream / "psxrecomp/runtime/include/regional_launch.h"
reg_text = reg_file.read_text(encoding="utf-8")
if "PS5_REGIONAL_PATCHED" not in reg_text:
    anchor = "inline int startup(int argc,char** argv) {"
    repl = (
        "inline int startup(int argc,char** argv) {\n"
        "/* PS5_REGIONAL_PATCHED */\n"
        "#if defined(PS5)\n"
        "    (void)argc; (void)argv;\n"
        "    return -1;\n"
        "#endif"
    )
    if anchor not in reg_text:
        raise SystemExit("ERROR: regional::startup anchor not found")
    reg_text = reg_text.replace(anchor, repl, 1)
    reg_file.write_text(reg_text, encoding="utf-8")
    print(f"PATCHED: {reg_file.relative_to(upstream)}")
else:
    print(f"ALREADY PATCHED: {reg_file.relative_to(upstream)}")


# 8. psxrecomp runtime: shrink 26 desktop diagnostic .bss ring buffers on PS5
#    (reduces static .bss from ~567 MiB to ~106 MiB so title fits PS5 memory budget)
# PS5_BSS_SHRINK_PATCHER
bss_targets = [
    ("runtime/include/cdrom.h",            "CDROM_TRACE_CAP",           "256"),
    ("runtime/include/event_ring.h",       "EVENT_RING_CAP",            "256u"),
    ("runtime/include/fntrace.h",          "FNTRACE_RING_CAP",          "256u"),
    ("runtime/include/host_sampler.h",     "HOST_SAMPLER_CAP",          "256u"),
    ("runtime/include/host_span_ring.h",   "HOST_FRAME_STAMP_CAP",      "256"),
    ("runtime/include/pgxp.h",             "PGXP_TRI_RING_CAP",         "256"),
    ("runtime/include/psx_segment_miss.h", "PSX_SEGMENT_MISS_RING_CAP", "256u"),
    ("runtime/include/sio.h",              "SIO_TRACE_CAP",             "256"),
    ("runtime/include/sio.h",              "SIO_TXN_CAP",               "256"),
    ("runtime/include/sio.h",              "SIO_IRQ_RING_CAP",          "256"),
    ("runtime/include/starvation_ring.h",  "STARVATION_RING_CAP",       "256u"),
    ("runtime/src/audio_trace.c",          "EV_RING_CAP",               "256u"),
    ("runtime/src/crash_trace.c",          "UNKNOWN_DISPATCH_CAP",      "256u"),
    ("runtime/src/debug_server.c",         "FP_RING_CAP",               "256"),
    ("runtime/src/debug_server.c",         "REC_CAP",                   "256"),
    ("runtime/src/debug_server.c",         "SIO_PC_TRACE_CAP",          "256"),
    ("runtime/src/debug_server.c",         "SIO_CTRL_REG_TRACE_CAP",    "256"),
    ("runtime/src/debug_server.c",         "RESTORE_TRACE_CAP",         "256"),
    ("runtime/src/debug_server.c",         "UNKNOWN_DISPATCH_CAP",      "256u"),
    ("runtime/src/debug_server.c",         "BIOSCALL_RING_CAP",         "256u"),
    ("runtime/src/device_trace.c",         "DEVTRACE_RING_CAP",         "256u"),
    ("runtime/src/frame_trace.c",          "PSX_FRAME_TRACE_MAX",       "256"),
    ("runtime/src/frame_trace.c",          "PSX_FRAME_TRACE_DEFAULT",   "256"),
    ("runtime/src/guest_cycle_profile.c",  "GCP_CAP",                   "256u"),
    ("runtime/src/overlay_loader.c",       "FP_CAP",                    "256u"),
    ("runtime/src/parity_trace.c",         "PARITY_RING_CAP",           "256u"),
    ("runtime/src/spu.c",                  "SPU_EVENT_CAP",             "256u"),
]

psx_root = upstream / "psxrecomp"
bss_patched = 0
for rel, macro, val in bss_targets:
    fp = psx_root / rel
    text = fp.read_text(encoding="utf-8")
    mtag = f"/* PS5_BSS_SHRINK:{macro} */"
    if mtag in text:
        continue
    lines = text.splitlines(keepends=True)
    out = []
    i = 0
    hit = False
    pat = re.compile(r"^(\s*#\s*define\s+" + re.escape(macro) + r"\b.*)$")
    while i < len(lines):
        line = lines[i]
        if not hit and pat.match(line):
            hit = True
            block = [line]
            in_comment = ("/*" in line and "*/" not in line)
            while in_comment and i + 1 < len(lines):
                i += 1
                block.append(lines[i])
                if "*/" in lines[i]:
                    in_comment = False
            out.append(f"{mtag}\n")
            out.append("#if defined(PS5)\n")
            out.append(f"#define {macro} {val}\n")
            out.append("#else\n")
            out.extend(block)
            out.append("#endif\n")
            bss_patched += 1
        else:
            out.append(line)
        i += 1
    if not hit:
        raise SystemExit(f"ERROR: macro {macro} not found in {fp}")
    fp.write_text("".join(out), encoding="utf-8")

print(f"PS5 .bss shrink check complete ({bss_patched} newly patched)")

# 9. psxrecomp/runtime/src/main.cpp: install PS5 crash signal hook & default DualSense slots
main_cpp = psx_root / "runtime/src/main.cpp"
mt = main_cpp.read_text(encoding="utf-8")
changed_main = False

if "PS5_DIAG_DECLS" not in mt:
    decl = (
        '/* PS5_DIAG_DECLS */\n'
        '#if defined(PS5)\n'
        'extern "C" void ps5_diag_note(const char *fmt, ...);\n'
        'extern "C" void ps5_diag_install_signals(void);\n'
        '#endif\n'
    )
    mt = decl + mt
    changed_main = True

sig_anchor = "    psx_crash_trace_install_handlers();"
if "ps5_diag_install_signals();" not in mt:
    if sig_anchor not in mt:
        raise SystemExit("ERROR: psx_crash_trace_install_handlers anchor not found in main.cpp")
    mt = mt.replace(
        sig_anchor,
        sig_anchor + "\n#if defined(PS5)\n    ps5_diag_install_signals();\n#endif",
        1,
    )
    changed_main = True

pad_anchor = "    refresh_player_devices();  /* open SDL handles to match the player config */"
if "PS5_DEFAULT_GAMEPAD_PATCHED" not in mt:
    if pad_anchor not in mt:
        raise SystemExit("ERROR: refresh_player_devices anchor not found in main.cpp")
    pad_repl = (
        "/* PS5_DEFAULT_GAMEPAD_PATCHED */\n"
        "#if defined(PS5)\n"
        "    for (int ps5_s = 0; ps5_s < PSX_MAX_PLAYERS; ++ps5_s) {\n"
        "        if (g_players[ps5_s].kind != 2) {\n"
        "            g_players[ps5_s].kind = 2;\n"
        "            g_players[ps5_s].guid[0] = '\\0';\n"
        "        }\n"
        "    }\n"
        "#endif\n"
        + pad_anchor
    )
    mt = mt.replace(pad_anchor, pad_repl, 1)
    changed_main = True

if changed_main:
    main_cpp.write_text(mt, encoding="utf-8")
    print("Patched main.cpp (PS5 crash signal hook + default DualSense slots)")
# 10. Widescreen 3D frustum clipper fix (SCUS_943.58 func_80020E1C -> 0x800502CC/D0 + gpu.c)
gpu_c = psx_root / "runtime/src/gpu.c"
gpu_orig = gpu_c.read_text(encoding="utf-8")
if "CB2_WS_FRUSTUM_FIX" in gpu_orig:
    print(f"ALREADY PATCHED: {gpu_c.relative_to(upstream)} (CB2_WS_FRUSTUM_FIX)")
else:
    anchor_pos = gpu_orig.find("ws_xnum = n / a;")
    if anchor_pos == -1:
        raise SystemExit("ERROR: ws_xnum = n / a; anchor not found in gpu.c")
    fns = list(re.finditer(r"^(?:static\s+)?void\s+(\w+)\s*\([^)]*\)\s*\{", gpu_orig[:anchor_pos], re.M))
    if not fns:
        raise SystemExit("ERROR: enclosing setter function not found in gpu.c")
    m_fn = fns[-1]
    depth = 0
    end_idx = None
    for idx in range(m_fn.end() - 1, len(gpu_orig)):
        ch = gpu_orig[idx]
        if ch == "{":
            depth += 1
        elif ch == "}":
            depth -= 1
            if depth == 0:
                end_idx = idx
                break
    if end_idx is None:
        raise SystemExit("ERROR: closing brace not found for gpu_ws_configure in gpu.c")
    helper = (
        "/* CB2_WS_FRUSTUM_FIX: widen Cool Boarders 2 3D frustum clipper (0x80020E1C -> 0x800502CC/D0) */\n"
        "extern void psx_mod_write_word(uint32_t address, uint32_t value);\n"
        "static int32_t  s_cb2_frustum_w  = 0;\n"
        "static int32_t  s_cb2_frustum_h  = 0;\n"
        "static uint32_t s_cb2_frustum_gp = 0;\n"
        "\n"
        "static void cb2_ws_frustum_apply_ram(void) {\n"
        "    if (s_cb2_frustum_w <= 0 || s_cb2_frustum_h <= 0 || s_cb2_frustum_gp == 0)\n"
        "        return;\n"
        "    int32_t w = s_cb2_frustum_w;\n"
        "    if (ws_xnum > 0 && ws_xden > ws_xnum) {\n"
        "        w = (int32_t)(((int64_t)w * ws_xden + ws_xnum - 1) / ws_xnum) + 6;\n"
        "    }\n"
        "    int32_t half_w = w / 2;\n"
        "    if (half_w <= 0) return;\n"
        "    int32_t slope_x     = (int32_t)(((int64_t)half_w << 12) / s_cb2_frustum_h);\n"
        "    int32_t inv_slope_x = (int32_t)(((int64_t)s_cb2_frustum_h << 12) / half_w);\n"
        "    psx_mod_write_word(s_cb2_frustum_gp + 88u, (uint32_t)slope_x);\n"
        "    psx_mod_write_word(s_cb2_frustum_gp + 92u, (uint32_t)inv_slope_x);\n"
        "    fprintf(stderr, \"[cb2-ws] frustum sync: orig_w=%d -> w=%d H=%d slope=%d inv=%d (x=%d/%d)\\n\",\n"
        "            s_cb2_frustum_w, w, s_cb2_frustum_h, slope_x, inv_slope_x, ws_xnum, ws_xden);\n"
        "}\n"
        "\n"
        "uint32_t cb2_ws_frustum_widen_a1(uint32_t a1_w, uint32_t a3_h, uint32_t gp) {\n"
        "    int32_t w = (int32_t)a1_w;\n"
        "    int32_t h = (int32_t)a3_h;\n"
        "    if (w > 0 && h > 0) {\n"
        "        s_cb2_frustum_w  = w;\n"
        "        s_cb2_frustum_h  = h;\n"
        "        s_cb2_frustum_gp = gp;\n"
        "        if (ws_xnum > 0 && ws_xden > ws_xnum) {\n"
        "            int32_t wide_w = (int32_t)(((int64_t)w * ws_xden + ws_xnum - 1) / ws_xnum) + 6;\n"
        "            fprintf(stderr, \"[cb2-ws] frustum init: orig_w=%d -> wide_w=%d H=%d gp=0x%08x (x=%d/%d)\\n\",\n"
        "                    w, wide_w, h, gp, ws_xnum, ws_xden);\n"
        "            return (uint32_t)wide_w;\n"
        "        }\n"
        "    }\n"
        "    return a1_w;\n"
        "}\n"
        "\n"
    )
    body = gpu_orig[m_fn.start():end_idx]
    body = re.sub(r"\breturn\s*;", "{ cb2_ws_frustum_apply_ram(); return; }", body)
    gpu_new = gpu_orig[:m_fn.start()] + helper + body + "\n    cb2_ws_frustum_apply_ram();\n" + gpu_orig[end_idx:]
    gpu_c.write_text(gpu_new, encoding="utf-8")
    print(f"PATCHED: {gpu_c.relative_to(upstream)} (CB2_WS_FRUSTUM_FIX)")

scus_04 = upstream / "generated/SCUS_943.58_full_04.c"
if scus_04.exists():
    scus_orig = scus_04.read_text(encoding="utf-8")
    if "CB2_WS_FRUSTUM_FIX" in scus_orig:
        print(f"ALREADY PATCHED: {scus_04.relative_to(upstream)} (CB2_WS_FRUSTUM_FIX)")
    else:
        anchor = "    { uint32_t _pgx1 = cpu->gpr[5]; cpu->gpr[3] = (uint32_t)cpu->gpr[5] >> 31;"
        fn_pos = scus_orig.find("void func_80020E1C(CPUState* cpu)")
        if fn_pos == -1:
            raise SystemExit("ERROR: func_80020E1C not found in SCUS_943.58_full_04.c")
        hit_pos = scus_orig.find(anchor, fn_pos)
        if hit_pos == -1 or hit_pos - fn_pos >= 2500:
            raise SystemExit("ERROR: func_80020E1C anchor not found in SCUS_943.58_full_04.c")
        inject = (
            "    /* CB2_WS_FRUSTUM_FIX: widen 3D clipper width for active widescreen aspect */\n"
            "    { extern uint32_t cb2_ws_frustum_widen_a1(uint32_t, uint32_t, uint32_t);\n"
            "      cpu->gpr[5] = cb2_ws_frustum_widen_a1(cpu->gpr[5], cpu->gpr[7], cpu->gpr[28]); }\n"
        )
        scus_04.write_text(scus_orig[:hit_pos] + inject + scus_orig[hit_pos:], encoding="utf-8")
        print(f"PATCHED: {scus_04.relative_to(upstream)} (CB2_WS_FRUSTUM_FIX)")
# 11. Apply v0.2.0 4K RADV visual overhaul + 16:9 / 6x / 8x runtime patchset
overhaul_patch = ps5_src.parent / "patches" / "v0.2.0-4k-radv-overhaul.patch"
if not overhaul_patch.is_file():
    raise SystemExit(f"ERROR: missing patch file: {overhaul_patch}")

vk_probe = psx_root / "runtime/src/gpu_vk_renderer.c"
if vk_probe.exists() and "PS5_XBRZ_ATLAS_HOOK" in vk_probe.read_text(encoding="utf-8"):
    print("ALREADY PATCHED: psxrecomp (v0.2.0-4k-radv-overhaul.patch; superseded by v0.3.0)")
elif subprocess.run(
    ["git", "apply", "--check", "--reverse", "--whitespace=nowarn", str(overhaul_patch)],
    cwd=psx_root, capture_output=True, text=True, check=False,
).returncode == 0:
    print("ALREADY PATCHED: psxrecomp (v0.2.0-4k-radv-overhaul.patch)")
else:
    fwd_chk = subprocess.run(
        ["git", "apply", "--check", "--whitespace=nowarn", str(overhaul_patch)],
        cwd=psx_root, capture_output=True, text=True, check=False,
    )
    if fwd_chk.returncode != 0:
        raise SystemExit(f"ERROR: v0.2.0-4k-radv-overhaul.patch failed to apply:\n{fwd_chk.stderr}")
    subprocess.run(
        ["git", "apply", "--whitespace=nowarn", str(overhaul_patch)],
        cwd=psx_root, check=True,
    )
    print("PATCHED: psxrecomp (v0.2.0-4k-radv-overhaul.patch)")

# 12. Fix Vulkan s_work_pool command buffer leak (reuses one persistent work CB)
vk_c = psx_root / "runtime/src/gpu_vk_renderer.c"
if vk_c.exists():
    vk_orig = vk_c.read_text(encoding="utf-8")
    if "PS5_WORK_CB_REUSE_FIX" in vk_orig:
        print(f"ALREADY PATCHED: {vk_c.relative_to(upstream)} (PS5_WORK_CB_REUSE_FIX)")
    else:
        old_block = (
            "static VkCommandBuffer s_work_cb;\n\n"
            "static VkCommandBuffer begin_oneshot(void) {\n"
            "    s_perf_cur.oneshots++;\n"
            "    if (s_work_cb) return s_work_cb;\n"
            "    VkCommandBufferAllocateInfo ai = { VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO };\n"
            "    ai.commandPool = s_work_pool;\n"
            "    ai.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;\n"
            "    ai.commandBufferCount = 1;\n"
            "    VkCommandBuffer cb;\n"
            "    if (p_vkAllocateCommandBuffers(s_dev, &ai, &cb) != VK_SUCCESS) return VK_NULL_HANDLE;\n"
            "    VkCommandBufferBeginInfo bi = { VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO };\n"
            "    bi.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;\n"
            "    p_vkBeginCommandBuffer(cb, &bi);\n"
            "    s_work_cb = cb;\n"
            "    return cb;\n"
            "}\n\n"
            "/* Finish a logical operation but keep the shared command buffer open. */\n"
            "static void end_oneshot(VkCommandBuffer cb) {\n"
            "    (void)cb;\n"
            "    s_work_pending = 1;\n"
            "}\n\n"
            "static void flush_work(void) {\n"
            "    if (!s_work_cb) return;\n"
            "    p_vkEndCommandBuffer(s_work_cb);\n"
            "    VkSubmitInfo si = { VK_STRUCTURE_TYPE_SUBMIT_INFO };\n"
            "    si.commandBufferCount = 1;\n"
            "    si.pCommandBuffers = &s_work_cb;\n"
            "    p_vkQueueSubmit(s_queue, 1, &si, VK_NULL_HANDLE);\n"
            "    s_perf_cur.submits++;\n"
            "    s_work_cb = VK_NULL_HANDLE;\n"
            "}"
        )
        new_block = (
            "/* PS5_WORK_CB_REUSE_FIX: reuse one persistent work CB instead of leaking a new\n"
            " * VkCommandBuffer handle into s_work_pool on every gpu_sync(). */\n"
            "static VkCommandBuffer s_work_cb;\n"
            "static VkCommandBuffer s_work_cb_handle;\n\n"
            "static VkCommandBuffer begin_oneshot(void) {\n"
            "    s_perf_cur.oneshots++;\n"
            "    if (s_work_cb) return s_work_cb;\n"
            "    if (!s_work_cb_handle) {\n"
            "        VkCommandBufferAllocateInfo ai = { VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO };\n"
            "        ai.commandPool = s_work_pool;\n"
            "        ai.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;\n"
            "        ai.commandBufferCount = 1;\n"
            "        if (p_vkAllocateCommandBuffers(s_dev, &ai, &s_work_cb_handle) != VK_SUCCESS)\n"
            "            return VK_NULL_HANDLE;\n"
            "    }\n"
            "    VkCommandBufferBeginInfo bi = { VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO };\n"
            "    bi.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;\n"
            "    p_vkBeginCommandBuffer(s_work_cb_handle, &bi);\n"
            "    s_work_cb = s_work_cb_handle;\n"
            "    return s_work_cb;\n"
            "}\n\n"
            "/* Finish a logical operation but keep the shared command buffer open. */\n"
            "static void end_oneshot(VkCommandBuffer cb) {\n"
            "    (void)cb;\n"
            "    s_work_pending = 1;\n"
            "}\n\n"
            "static void flush_work(void) {\n"
            "    if (!s_work_cb) return;\n"
            "    p_vkEndCommandBuffer(s_work_cb);\n"
            "    VkSubmitInfo si = { VK_STRUCTURE_TYPE_SUBMIT_INFO };\n"
            "    si.commandBufferCount = 1;\n"
            "    si.pCommandBuffers = &s_work_cb;\n"
            "    p_vkQueueSubmit(s_queue, 1, &si, VK_NULL_HANDLE);\n"
            "    s_perf_cur.submits++;\n"
            "    s_work_pending = 1;\n"
            "    s_work_cb = VK_NULL_HANDLE;\n"
            "}"
        )
        old_reset = "        p_vkResetCommandPool(s_dev, s_work_pool, VK_COMMAND_POOL_RESET_RELEASE_RESOURCES_BIT);"
        new_reset = "        p_vkResetCommandPool(s_dev, s_work_pool, 0);"
        old_destroy = "    if (s_work_pool) p_vkDestroyCommandPool(s_dev, s_work_pool, NULL);"
        new_destroy = (
            "    if (s_work_pool) { p_vkDestroyCommandPool(s_dev, s_work_pool, NULL); s_work_pool = VK_NULL_HANDLE; }\n"
            "    s_work_cb_handle = VK_NULL_HANDLE; s_work_cb = VK_NULL_HANDLE;"
        )
        for label, needle in [("begin_oneshot/flush_work", old_block), ("reset pool", old_reset), ("destroy pool", old_destroy)]:
            if needle not in vk_orig:
                raise SystemExit(f"ERROR: PS5_WORK_CB_REUSE_FIX anchor not found: {label}")
        vk_new = vk_orig.replace(old_block, new_block, 1).replace(old_reset, new_reset, 1).replace(old_destroy, new_destroy, 1)
        vk_c.write_text(vk_new, encoding="utf-8")
        print(f"PATCHED: {vk_c.relative_to(upstream)} (PS5_WORK_CB_REUSE_FIX)")

# 13. v0.3.0 Flicker, Geometry Seam & Zen 2 4x xBRZ 1.9 Cache Overhaul
v030_patch = pathlib.Path(__file__).resolve().parent.parent / "patches" / "v0.3.0-flicker-seam-xbrz.patch"
if vk_c.exists() and v030_patch.exists():
    vk_cur = vk_c.read_text(encoding="utf-8")
    if "PS5_XBRZ_ATLAS_HOOK" in vk_cur:
        print(f"ALREADY PATCHED: {vk_c.relative_to(upstream)} (v0.3.0-flicker-seam-xbrz)")
    else:
        import subprocess as _sp
        _sp.run(["patch", "-p1", "--forward", "-i", str(v030_patch)], cwd=str(upstream), check=True)
        print("PATCHED: v0.3.0-flicker-seam-xbrz.patch (seam expand + 3D aniso + 4x xBRZ atlas)")
