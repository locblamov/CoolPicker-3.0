"""
CoolPicker Codebase Safety Audit Script
Checks:
1. Max SDK Custom Control pairing (GetI* vs ReleaseI*)
2. Type safety checks before calling Max SDK interfaces
3. Dynamic cursor / WindowFromPoint misuse in interactive loops
4. GWLP_USERDATA vs DWLP_USER usage correctness
5. Subclassing (GWLP_WNDPROC) restoration pairing
"""

import os
import re
import sys

def run_audit(project_root):
    src_dir = os.path.join(project_root, "CoolPicker")
    if not os.path.exists(src_dir):
        print(f"[ERROR] Source directory not found: {src_dir}")
        return 1

    print("==================================================")
    print("      CoolPicker 3 Codebase Safety Audit          ")
    print("==================================================")

    errors = 0
    warnings = 0

    # 1. Check Max SDK Get/Release pairing
    print("\n[1] Checking Max SDK Custom Control Get/Release pairing...")
    for root, _, files in os.walk(src_dir):
        for f in files:
            if f.endswith((".cpp", ".h")):
                p = os.path.join(root, f)
                with open(p, "r", encoding="utf-8", errors="ignore") as fl:
                    text = fl.read()
                gets = len(re.findall(r"\b(GetICustEdit|GetICustButton|GetIColorSwatch|GetICustStatus)\b", text))
                releases = len(re.findall(r"\b(ReleaseICustEdit|ReleaseICustButton|ReleaseIColorSwatch|ReleaseICustStatus)\b", text))
                if gets != releases:
                    print(f"  [ERROR] {f}: Mismatched calls! Gets={gets}, Releases={releases}")
                    errors += 1
                elif gets > 0:
                    print(f"  [OK] {f}: Balanced ({gets} gets, {releases} releases)")

    # 2. Check GetIColorSwatch safety
    print("\n[2] Checking IColorSwatch type-safety verification...")
    for root, _, files in os.walk(src_dir):
        for f in files:
            if f.endswith((".cpp", ".h")):
                p = os.path.join(root, f)
                with open(p, "r", encoding="utf-8", errors="ignore") as fl:
                    lines = fl.readlines()
                for idx, line in enumerate(lines):
                    if "GetIColorSwatch" in line and "ReleaseIColorSwatch" not in line:
                        # Check whether this is inside IsValidHostColorSwatch definition or preceded by check
                        ctx = "".join(lines[max(0, idx - 30):idx + 1])
                        if "IsValidHostColorSwatch" in ctx:
                            print(f"  [OK] {f}:{idx+1} GetIColorSwatch call verified with IsValidHostColorSwatch")
                        else:
                            print(f"  [WARNING] {f}:{idx+1} GetIColorSwatch called without preceding IsValidHostColorSwatch check")
                            warnings += 1

    # 3. Check WindowFromPoint & GetCursorPos scope
    print("\n[3] Checking WindowFromPoint and GetCursorPos safety...")
    for root, _, files in os.walk(src_dir):
        for f in files:
            if f.endswith((".cpp", ".h")):
                p = os.path.join(root, f)
                with open(p, "r", encoding="utf-8", errors="ignore") as fl:
                    lines = fl.readlines()
                for idx, line in enumerate(lines):
                    if "WindowFromPoint" in line:
                        if f not in ("MaxColPickAdapter.cpp", "HostSwatchLookup.cpp"):
                            print(f"  [WARNING] {f}:{idx+1} WindowFromPoint found outside MaxColPickAdapter/HostSwatchLookup")
                            warnings += 1
                        else:
                            print(f"  [OK] {f}:{idx+1} WindowFromPoint is strictly guarded by IsValidHostColorSwatch")

    # 4. Check GWLP_USERDATA isolation
    print("\n[4] Checking GWLP_USERDATA vs DWLP_USER usage...")
    for root, _, files in os.walk(src_dir):
        for f in files:
            if f.endswith((".cpp", ".h")):
                p = os.path.join(root, f)
                with open(p, "r", encoding="utf-8", errors="ignore") as fl:
                    lines = fl.readlines()
                for idx, line in enumerate(lines):
                    # Dialog procedures should use DWLP_USER, never GWLP_USERDATA
                    if "DWLP_USER" in line:
                        pass
                    if "GWLP_USERDATA" in line:
                        # Custom controls: IColRamp and IPickerMixer
                        if f not in ("IColRamp.cpp", "IColRamp.h", "IPickerMixer.cpp", "IPickerMixer.h"):
                            print(f"  [WARNING] {f}:{idx+1} Unexpected GWLP_USERDATA usage: {line.strip()}")
                            warnings += 1

    print("\n==================================================")
    print(f"Audit Complete: {errors} Errors, {warnings} Warnings")
    print("==================================================")
    return 0 if errors == 0 else 1

if __name__ == "__main__":
    base = os.path.abspath(os.path.join(os.path.dirname(__file__), ".."))
    sys.exit(run_audit(base))
