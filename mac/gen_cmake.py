import os, re, glob

cpp_dir = "androidstudio/app/src/main/cpp"
with open(os.path.join(cpp_dir, "CMakeLists.txt"), encoding="utf-8", errors="ignore") as f:
    cmake_txt = f.read()

# CMakeLists.txt から機種ごとの if(_MACHINE) ... include(_FILE.txt) ... FLAGS を抽出
blocks = re.findall(r'(?:else)?if\((_[A-Z0-9_]+)\)\s+include\((_[A-Z0-9_]+\.txt)\)\s+set\(CMAKE_CXX_FLAGS\s+"([^"]+)"\)', cmake_txt)

out_lines = [
    'cmake_minimum_required(VERSION 3.10)',
    'project(cscp_mac)',
    'set(CMAKE_CXX_STANDARD 14)',
    'set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -g -O2 -D_MAC -D_Android -D__ANDROID__ -D_RGB565 -Wno-format-security -Wno-write-strings -Wno-sign-compare -Wno-unused-variable -Wno-unused-but-set-variable -Wno-invalid-source-encoding -Wno-narrowing")',
    'find_package(SDL2 REQUIRED)',
    'set(SRC_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../src")',
    'include_directories("${SRC_ROOT}/mac" "${SRC_ROOT}" ${SDL2_INCLUDE_DIRS})',
    'set(MAC_COMMON_SRCS "${SRC_ROOT}/mac/main_mac.cpp" "${SRC_ROOT}/mac/osd_mac.cpp" "${SRC_ROOT}/common.cpp" "${SRC_ROOT}/config.cpp" "${SRC_ROOT}/debugger.cpp" "${SRC_ROOT}/emu.cpp" "${SRC_ROOT}/fifo.cpp" "${SRC_ROOT}/fileio.cpp")',
    'set_source_files_properties(${MAC_COMMON_SRCS} PROPERTIES COMPILE_FLAGS "-include /Users/nohchan/CommonSourceCodeProject/src/mac/Android/osd.h")',
]

count = 0
for cond, inc_file, flags in blocks:
    inc_path = os.path.join(cpp_dir, inc_file)
    if not os.path.exists(inc_path):
        continue
    with open(inc_path, encoding="utf-8", errors="ignore") as f:
        inc_txt = f.read()

    # -Dフラグ抽出（Android固有は除外）
    defs = [d[2:] for d in re.findall(r'-D[A-Za-z0-9_=]+', flags) if d not in ('-D_Android', '-D_RGB565', '-D_EXTEND_MENU', '-D_USE_OPENGL_ES30', '-D_USE_OPENGL_ES20')]
    add_defs = re.findall(r'add_definitions\(([^\)]+)\)', inc_txt)
    for ad in add_defs:
        for d in re.findall(r'-D[A-Za-z0-9_=]+', ad):
            defs.append(d[2:])

    target = cond.lstrip('_').lower() + "_mac"
    out_lines.append(f'\n# === {cond} -> {target} ===')

    if cond == '_X68000':
        out_lines.append('file(GLOB XM6_CORE_SOURCES "${SRC_ROOT}/vm/x68000/xm6/*.cpp")')
        out_lines.append('list(REMOVE_ITEM XM6_CORE_SOURCES "${SRC_ROOT}/vm/x68000/xm6/windrv.cpp")')
        out_lines.append(f'add_executable({target} ${{MAC_COMMON_SRCS}} "${{SRC_ROOT}}/vm/event.cpp" "${{SRC_ROOT}}/vm/x68000/x68000.cpp" ${{XM6_CORE_SOURCES}})')
        out_lines.append(f'target_include_directories({target} PRIVATE "${{SRC_ROOT}}/vm/x68000")')
        out_lines.append(f'set_source_files_properties("${{SRC_ROOT}}/vm/event.cpp" "${{SRC_ROOT}}/vm/x68000/x68000.cpp" PROPERTIES COMPILE_FLAGS "-include /Users/nohchan/CommonSourceCodeProject/src/mac/Android/osd.h")')
    else:
        srcs = re.findall(r'\.\./\.\./\.\./\.\./\.\./src/(vm/[^\s\)]+\.cpp)', inc_txt)
        if not srcs:
            continue
        unique_srcs = list(dict.fromkeys(srcs))
        src_list_str = " ".join([f'"${{SRC_ROOT}}/{s}"' for s in unique_srcs])
        out_lines.append(f'add_executable({target} ${{MAC_COMMON_SRCS}} {src_list_str})')
        out_lines.append(f'target_include_directories({target} PRIVATE "${{SRC_ROOT}}/vm")')
        out_lines.append(f'set_source_files_properties({src_list_str} PROPERTIES COMPILE_FLAGS "-include /Users/nohchan/CommonSourceCodeProject/src/mac/Android/osd.h")')

    out_lines.append(f'target_compile_definitions({target} PRIVATE {" ".join(dict.fromkeys(defs))})')
    out_lines.append(f'target_link_libraries({target} ${{SDL2_LIBRARIES}} pthread)')
    count += 1

with open("mac/CMakeLists.txt", "w", encoding="utf-8") as f:
    f.write("\n".join(out_lines) + "\n")

print(f"Generated {count} targets successfully!")
