"""
Common utilities and fixtures for CS2 Optimizer E2E Test Suite.
Includes KeyValues parser, PE import scanner, process security checker,
and sandbox environment helpers.
"""

import os
import sys
import re
import struct
import shutil
import tempfile
import hashlib
import unittest
from pathlib import Path

# Paths
PROJECT_ROOT = Path(__file__).resolve().parent.parent.parent
TESTS_ROOT = Path(__file__).resolve().parent
FIXTURES_ROOT = TESTS_ROOT / "fixtures"
RELEASE_EXE = PROJECT_ROOT / "bin" / "Release" / "cs2-optimizer.exe"

# Authoritative R1 Target Values
EXPECTED_R1_RESOLUTION = {
    "setting.defaultres": "1080",
    "setting.defaultresheight": "950",
    "setting.fullscreen": "0",
    "setting.coop_fullscreen": "1",
    "setting.nowindowborder": "1",
    "setting.aspectratiomode": "0"
}

EXPECTED_R1_HDR_LIGHTING = {
    "setting.videocfg_hdr_detail": "-1",
    "setting.videocfg_dynamic_shadows": "0",
    "setting.videocfg_ao_detail": "0",
    "setting.videocfg_shadow_quality": "0"
}

EXPECTED_R1_FSR_CMAA2 = {
    "setting.videocfg_fsr_detail": "2",
    "setting.r_csgo_cmaa_enable": "1",
    "setting.msaa_samples": "0"
}

EXPECTED_R1_POTATO_LOD = {
    "setting.gpu_mem_level": "0",
    "setting.videocfg_texture_detail": "0",
    "setting.r_texturefilteringquality": "0",
    "Autoconfig": "2"
}

# Forbidden Windows APIs for 100% Faceit AC Safety
FORBIDDEN_AC_APIS = {
    "WriteProcessMemory",
    "ReadProcessMemory",
    "VirtualAllocEx",
    "VirtualProtectEx",
    "CreateRemoteThread",
    "SetWindowsHookExA",
    "SetWindowsHookExW"
}

# Forbidden OpenProcess DesiredAccess flags:
# PROCESS_VM_READ (0x0010), PROCESS_VM_WRITE (0x0020), PROCESS_VM_OPERATION (0x0008), PROCESS_ALL_ACCESS (0x1FFFFF)
FORBIDDEN_PROCESS_RIGHTS_MASK = 0x0010 | 0x0020 | 0x0008


def parse_keyvalues(filepath_or_content):
    """
    Parses a Valve KeyValues text file (e.g. cs2_video.txt) into a dictionary.
    Supports nested blocks, quoted strings, comments, and tab/whitespace separation.
    """
    if os.path.exists(filepath_or_content):
        with open(filepath_or_content, "r", encoding="utf-8", errors="ignore") as f:
            content = f.read()
    else:
        content = filepath_or_content

    kv_map = {}
    lines = content.splitlines()
    pair_regex = re.compile(r'^\s*\"([^\"]+)\"\s+\"([^\"]*)\"')

    for line in lines:
        line_clean = line.strip()
        if not line_clean or line_clean.startswith("//"):
            continue
        m = pair_regex.match(line)
        if m:
            key, val = m.group(1), m.group(2)
            kv_map[key] = val

    return kv_map


def format_keyvalues(root_name, kv_map):
    """
    Formats a dictionary into standard Valve KeyValues text format.
    """
    lines = [f'"{root_name}"', '{']
    for k, v in kv_map.items():
        lines.append(f'\t"{k}"\t\t"{v}"')
    lines.append('}\n')
    return "\n".join(lines)


def create_isolated_steam_sandbox():
    """
    Creates a temporary mock Steam directory structure with userdata and game cfg:
    sandbox/
      userdata/
        1589716496/730/local/cfg/cs2_video.txt
        1589873236/730/local/cfg/cs2_video.txt
      steamapps/
        common/Counter-Strike Global Offensive/game/csgo/cfg/autoexec.cfg
        common/Counter-Strike Global Offensive/game/csgo/pak01_dir.vpk
    """
    temp_dir = tempfile.mkdtemp(prefix="cs2_test_sandbox_")
    
    # User 1 (Active user)
    u1_cfg = Path(temp_dir) / "userdata" / "1589716496" / "730" / "local" / "cfg"
    u1_cfg.mkdir(parents=True, exist_ok=True)
    stock_fixture = FIXTURES_ROOT / "sample_cs2_video_stock.txt"
    shutil.copy(stock_fixture, u1_cfg / "cs2_video.txt")

    # User 2
    u2_cfg = Path(temp_dir) / "userdata" / "1589873236" / "730" / "local" / "cfg"
    u2_cfg.mkdir(parents=True, exist_ok=True)
    shutil.copy(stock_fixture, u2_cfg / "cs2_video.txt")

    # Game cfg
    game_cfg = Path(temp_dir) / "steamapps" / "common" / "Counter-Strike Global Offensive" / "game" / "csgo" / "cfg"
    game_cfg.mkdir(parents=True, exist_ok=True)
    with open(game_cfg / "autoexec.cfg", "w", encoding="utf-8") as f:
        f.write('// Initial autoexec\necho "Hello CS2"\n')

    # Game VPK (for sv_pure 1 check)
    game_vpk = Path(temp_dir) / "steamapps" / "common" / "Counter-Strike Global Offensive" / "game" / "csgo"
    shutil.copy(FIXTURES_ROOT / "mock_game_dir" / "game" / "csgo" / "pak01_dir.vpk", game_vpk / "pak01_dir.vpk")

    return temp_dir


def cleanup_isolated_sandbox(temp_dir):
    """Safely removes a temporary sandbox directory."""
    if temp_dir and os.path.exists(temp_dir):
        shutil.rmtree(temp_dir, ignore_errors=True)


def get_pe_imported_functions(pe_path):
    """
    Inspects 64-bit PE binary import tables without executing the binary.
    Parses DOS header, PE header, Data Directory (Import Table), and IAT.
    Returns a set of imported function names.
    """
    if not os.path.exists(pe_path):
        return set()

    with open(pe_path, "rb") as f:
        data = f.read()

    if len(data) < 64:
        return set()

    # e_lfanew at 0x3C
    e_lfanew = struct.unpack_from("<I", data, 0x3C)[0]
    if e_lfanew + 24 > len(data):
        return set()

    # Signature "PE\0\0"
    if data[e_lfanew:e_lfanew + 4] != b"PE\x00\x00":
        return set()

    # COFF header
    coff_offset = e_lfanew + 4
    num_sections = struct.unpack_from("<H", data, coff_offset + 2)[0]
    size_opt_header = struct.unpack_from("<H", data, coff_offset + 16)[0]

    opt_offset = coff_offset + 20
    magic = struct.unpack_from("<H", data, opt_offset)[0]
    # 0x20B is PE32+ (64-bit)
    if magic != 0x20B:
        return set()

    # Import Table is DataDirectory[1] at opt_offset + 120 (each entry is 8 bytes: RVA, Size)
    import_rva, import_size = struct.unpack_from("<II", data, opt_offset + 120)
    if import_rva == 0 or import_size == 0:
        return set()

    # Section Headers start right after Optional Header
    sections_offset = opt_offset + size_opt_header
    sections = []
    for i in range(num_sections):
        sec_hdr = sections_offset + i * 40
        if sec_hdr + 40 > len(data):
            break
        sec_name = data[sec_hdr:sec_hdr + 8].rstrip(b"\x00")
        vsize, va, rsize, rptr = struct.unpack_from("<IIII", data, sec_hdr + 8)
        sections.append({"name": sec_name, "va": va, "vsize": vsize, "rptr": rptr, "rsize": rsize})

    def rva_to_offset(rva):
        for s in sections:
            if s["va"] <= rva < s["va"] + max(s["vsize"], s["rsize"]):
                return s["rptr"] + (rva - s["va"])
        return None

    import_desc_offset = rva_to_offset(import_rva)
    if import_desc_offset is None:
        return set()

    imported_names = set()
    current_desc = import_desc_offset

    while current_desc + 20 <= len(data):
        original_first_thunk, _, _, name_rva, first_thunk = struct.unpack_from("<IIIII", data, current_desc)
        if original_first_thunk == 0 and first_thunk == 0:
            break

        thunk_rva = original_first_thunk if original_first_thunk != 0 else first_thunk
        thunk_offset = rva_to_offset(thunk_rva)

        if thunk_offset is not None:
            pos = thunk_offset
            while pos + 8 <= len(data):
                entry = struct.unpack_from("<Q", data, pos)[0]
                if entry == 0:
                    break
                # If high bit not set, it's an RVA to IMAGE_IMPORT_BY_NAME
                if not (entry & 0x8000000000000000):
                    name_ptr = rva_to_offset(entry & 0x7FFFFFFF)
                    if name_ptr is not None and name_ptr + 2 < len(data):
                        # Hint is 2 bytes, followed by null-terminated ASCII string
                        end = data.find(b"\x00", name_ptr + 2)
                        if end != -1:
                            fn_name = data[name_ptr + 2:end].decode("ascii", errors="ignore")
                            imported_names.add(fn_name)
                pos += 8

        current_desc += 20

    return imported_names


def file_sha256(filepath):
    """Computes SHA-256 hash of a file."""
    h = hashlib.sha256()
    with open(filepath, "rb") as f:
        while chunk := f.read(65536):
            h.update(chunk)
    return h.hexdigest()
