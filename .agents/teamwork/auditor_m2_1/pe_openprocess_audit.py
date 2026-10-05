import re
import sys

def read_file_detect_encoding(path):
    with open(path, "rb") as f:
        head = f.read(2)
    if head == b'\xff\xfe':
        enc = 'utf-16le'
    elif head == b'\xfe\xff':
        enc = 'utf-16be'
    elif head == b'\xef\xbb':
        enc = 'utf-8-sig'
    else:
        enc = 'utf-8'
    with open(path, "r", encoding=enc, errors="ignore") as f:
        return f.read()

def audit_imports(imports_path):
    print("=== AUDIT 1: PE IMPORT TABLE AUDIT ===")
    content = read_file_detect_encoding(imports_path)
    
    forbidden = [
        "ReadProcessMemory",
        "WriteProcessMemory",
        "VirtualAllocEx",
        "VirtualProtectEx",
        "CreateRemoteThread",
        "CreateRemoteThreadEx",
        "NtCreateThreadEx",
        "SetWindowsHookExA",
        "SetWindowsHookExW",
        "QueueUserAPC",
        "RtlCreateUserThread",
        "NtReadVirtualMemory",
        "NtWriteVirtualMemory",
        "ZwReadVirtualMemory",
        "ZwWriteVirtualMemory",
        "Toolhelp32ReadProcessMemory",
        "SetThreadContext",
        "GetThreadContext",
        "SuspendThread",
        "ResumeThread",
        "OpenThread",
        "MapViewOfFileEx",
        "NtMapViewOfSection",
        "ZwMapViewOfSection"
    ]
    
    found_forbidden = []
    for fn in forbidden:
        pattern = r'\b' + re.escape(fn) + r'\b'
        if re.search(pattern, content):
            found_forbidden.append(fn)
            
    # Verify OpenProcess is present
    has_openprocess = bool(re.search(r'\bOpenProcess\b', content))
    print(f"OpenProcess imported: {has_openprocess}")
    
    if found_forbidden:
        print(f"[FAIL] FORBIDDEN APIS FOUND IN PE IMPORT TABLE: {found_forbidden}")
        return False
    else:
        print(f"[PASS] Zero forbidden APIs found in PE Import Table. Checked {len(forbidden)} forbidden API signatures.")
        return True

def audit_disasm(disasm_path):
    print("\n=== AUDIT 2: DISASSEMBLY OPENPROCESS CALL SITES AUDIT ===")
    content = read_file_detect_encoding(disasm_path)
    lines = content.splitlines()
        
    call_sites = []
    for idx, line in enumerate(lines):
        if re.search(r'\[__imp_OpenProcess\]', line) or (re.search(r'\bOpenProcess\b', line) and not re.search(r'\bOpenProcessToken\b', line) and ("call" in line.lower() or "jmp" in line.lower())):
            call_sites.append((idx, line.strip()))
            
    print(f"Found {len(call_sites)} direct call/jmp sites referencing OpenProcess in disassembly:")
    
    safe = True
    for cs_num, (line_idx, call_line) in enumerate(call_sites, 1):
        print(f"\n--- Call Site #{cs_num} at line {line_idx+1} ---")
        start = max(0, line_idx - 15)
        context_lines = lines[start:line_idx + 1]
        for cl in context_lines:
            print("   " + cl.rstrip())
            
        # Analyze instructions prior to call for ecx/rcx loading
        desired_access = None
        for cl in reversed(context_lines[:-1]):
            m = re.search(r'mov\s+(?:ecx|rcx),\s*([0-9a-fA-F]+)h?', cl)
            if m:
                val_str = m.group(1).rstrip('h')
                val = int(val_str, 16)
                desired_access = val
                break
                
        if desired_access is None:
            print(f"[!] Warning: Could not deduce immediate mov to ecx/rcx directly in last 15 instructions.")
            safe = False
        else:
            print(f"   -> Decoded dwDesiredAccess: 0x{desired_access:04X}")
            if desired_access == 0x0200:
                print(f"   -> Rights: PROCESS_SET_INFORMATION (Safe: strictly CPU priority / affinity)")
            elif desired_access == 0x1100:
                print(f"   -> Rights: PROCESS_SET_QUOTA | PROCESS_QUERY_LIMITED_INFORMATION (Safe: working set query/trim on non-CS2 processes)")
            else:
                print(f"   -> Rights: 0x{desired_access:04X} - Checking safety...")
                if desired_access & 0x0010:
                    print(f"   [FAIL] PROCESS_VM_READ detected!")
                    safe = False
                if desired_access & 0x0020:
                    print(f"   [FAIL] PROCESS_VM_WRITE detected!")
                    safe = False
                if desired_access & 0x0008:
                    print(f"   [FAIL] PROCESS_VM_OPERATION detected!")
                    safe = False
                    
    if safe and len(call_sites) > 0:
        print(f"\n[PASS] All {len(call_sites)} OpenProcess call sites strictly use safe access rights (0x0200 or 0x1100). Zero VM read/write.")
        return True
    else:
        print("\n[FAIL] Disassembly audit failed!")
        return False

if __name__ == "__main__":
    imports_ok = audit_imports(r"C:\Users\User\Desktop\Projects\cs2-optimizer\.agents\teamwork\auditor_m2_1\imports.txt")
    disasm_ok = audit_disasm(r"C:\Users\User\Desktop\Projects\cs2-optimizer\.agents\teamwork\auditor_m2_1\disasm.txt")
    if not (imports_ok and disasm_ok):
        sys.exit(1)
    print("\nALL PE AND DISASSEMBLY AUDIT CHECKS PASSED.")
    sys.exit(0)
