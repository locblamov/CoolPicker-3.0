# -*- coding: utf-8 -*-
"""
CoolPicker 3.0 Universal Automated Pre-Release QA Suite (3ds Max 2021 - 2027)
Runs all 3 QA phases asynchronously via Qt QTimer (100% non-blocking, zero MCP required).
Writes both JSON telemetry and a human-readable .log report to the Scripts/ directory.
"""

import ctypes
import ctypes.wintypes as wt
import json
import os
import sys
import time
import traceback

try:
    from PySide6 import QtWidgets, QtCore, QtGui
    QT_VER = "PySide6"
except ImportError:
    from PySide2 import QtWidgets, QtCore, QtGui
    QT_VER = "PySide2"

import pymxs

rt = pymxs.runtime
user32 = ctypes.windll.user32
k32 = ctypes.windll.kernel32
PID = os.getpid()

# Explicit 64-bit Win32 signatures
user32.SendMessageW.argtypes = [wt.HWND, wt.UINT, wt.WPARAM, ctypes.c_void_p]
user32.SendMessageW.restype = ctypes.c_ssize_t
user32.PostMessageW.argtypes = [wt.HWND, wt.UINT, wt.WPARAM, ctypes.c_void_p]
user32.PostMessageW.restype = wt.BOOL
user32.GetDlgItem.argtypes = [wt.HWND, ctypes.c_int]
user32.GetDlgItem.restype = wt.HWND
user32.GetClassNameW.argtypes = [wt.HWND, wt.LPWSTR, ctypes.c_int]
user32.GetWindowTextW.argtypes = [wt.HWND, wt.LPWSTR, ctypes.c_int]
user32.SetWindowTextW.argtypes = [wt.HWND, wt.LPCWSTR]
user32.IsWindowVisible.argtypes = [wt.HWND]
user32.IsWindowEnabled.argtypes = [wt.HWND]
user32.GetParent.argtypes = [wt.HWND]
user32.GetParent.restype = wt.HWND
user32.GetClientRect.argtypes = [wt.HWND, ctypes.POINTER(wt.RECT)]
user32.GetWindowRect.argtypes = [wt.HWND, ctypes.POINTER(wt.RECT)]
user32.SetCursorPos.argtypes = [ctypes.c_int, ctypes.c_int]
user32.SetForegroundWindow.argtypes = [wt.HWND]
user32.GetGuiResources.argtypes = [wt.HANDLE, wt.DWORD]
user32.GetGuiResources.restype = wt.DWORD

WM_LBUTTONDOWN = 0x0201
WM_LBUTTONUP = 0x0202
WM_MOUSEMOVE = 0x0200
MK_LBUTTON = 0x0001
WM_COMMAND = 0x0111
CB_SETCURSEL = 0x014E
CB_GETCOUNT = 0x0146
CBN_SELCHANGE = 1
EN_KILLFOCUS = 0x0200

IDC_RED_RAMP = 1003
IDC_GREEN_RAMP = 1004
IDC_BLUE_RAMP = 1005
IDC_HUE_RAMP = 1006
IDC_SAT_RAMP = 1007
IDC_VAL_RAMP = 1008
IDC_CYAN_RAMP = 1012
IDC_MAGENTA_RAMP = 1013
IDC_YELLOW_RAMP = 1014
IDC_BLACK_RAMP = 1015
IDC_BIG_PICKER = 1020

IDC_RED_EDIT = 1489
IDC_GREEN_EDIT = 1490
IDC_BLUE_EDIT = 1491
IDC_HUE_EDIT = 1492
IDC_SAT_EDIT = 1493
IDC_VAL_EDIT = 1494
IDC_CYAN_EDIT = 1502
IDC_MAGENTA_EDIT = 1504
IDC_YELLOW_EDIT = 1506
IDC_BLACK_EDIT = 1508
IDC_TEMP_EDIT = 1521
IDC_HEX_EDIT = 1523
IDC_RAL_EDIT = 1525
IDC_ALBEDO_EDIT = 1527

IDC_RAD_R255 = 1022
IDC_RAD_R100 = 1023
IDC_RAD_R1FLOAT = 1029
IDC_COLOR_SPACE_COMBO = 1596

IDC_MODE_PLANE = 1545
IDC_MODE_TRI = 1546
IDC_MODE_MIXER = 1547
IDC_MODE_HARMONY = 1548
IDC_MODE_LIBRARY = 1549
IDC_PLANE_BTN_HV = 1589
IDC_HARMONY_SCHEME = 1537
IDC_HARMONY_SYNC = 1575
IDC_HARMONY_TO_HISTORY = 1576
IDC_HIST_SWATCH1 = 1601

IDOK = 1
IDCANCEL = 2

WNDENUMPROC = ctypes.WINFUNCTYPE(wt.BOOL, wt.HWND, wt.LPARAM)

SCRIPT_DIR = os.path.dirname(os.path.abspath(__file__))


def detect_max_year():
    try:
        mv = rt.maxVersion()
        # mv[0] is release * 1000 (e.g. 23000 -> 2021, 27000 -> 2025)
        rel = int(mv[0]) // 1000
        return str(1998 + rel)
    except Exception:
        return "unknown"


MAX_YEAR = detect_max_year()
JSON_OUT = os.path.join(SCRIPT_DIR, "qa_report_{}.json".format(MAX_YEAR))
LOG_OUT = os.path.join(SCRIPT_DIR, "qa_report_{}.log".format(MAX_YEAR))


def get_gui_counts():
    h = k32.GetCurrentProcess()
    return {
        "gdi": int(user32.GetGuiResources(h, 0)),
        "user": int(user32.GetGuiResources(h, 1)),
    }


def gcls(h):
    b = ctypes.create_unicode_buffer(128)
    user32.GetClassNameW(h, b, 128)
    return b.value


def gtxt(h):
    b = ctypes.create_unicode_buffer(256)
    user32.GetWindowTextW(h, b, 256)
    return b.value


def get_cp_hwnd():
    found = [0]

    def cb(h, lp):
        p = wt.DWORD()
        user32.GetWindowThreadProcessId(h, ctypes.byref(p))
        if p.value == PID and user32.IsWindowVisible(h) and gcls(h) == "CoolPickerMainPanel":
            found[0] = int(h)
            return False
        return True

    user32.EnumWindows(WNDENUMPROC(cb), 0)
    return found[0]


def get_sme_hwnd():
    found = [0]

    def cb(h, lp):
        p = wt.DWORD()
        user32.GetWindowThreadProcessId(h, ctypes.byref(p))
        if p.value == PID and user32.IsWindowVisible(h) and "Slate Material Editor" in gtxt(h):
            found[0] = int(h)
            return False
        return True

    user32.EnumWindows(WNDENUMPROC(cb), 0)
    return found[0]


def find_descendant_edit(hParent):
    found = [0]

    def cb(h, lp):
        if gcls(h) == "Edit":
            found[0] = int(h)
            return False
        return True

    user32.EnumChildWindows(hParent, WNDENUMPROC(cb), 0)
    return found[0]


def get_ctrl_text(hDlg, cid):
    h = user32.GetDlgItem(hDlg, cid)
    if not h:
        return ""
    ed = find_descendant_edit(h)
    return gtxt(ed).strip() if ed else gtxt(h).strip()


def read_all_fields(hDlg):
    if not hDlg:
        return {}
    return {
        "R": get_ctrl_text(hDlg, IDC_RED_EDIT),
        "G": get_ctrl_text(hDlg, IDC_GREEN_EDIT),
        "B": get_ctrl_text(hDlg, IDC_BLUE_EDIT),
        "H": get_ctrl_text(hDlg, IDC_HUE_EDIT),
        "S": get_ctrl_text(hDlg, IDC_SAT_EDIT),
        "V": get_ctrl_text(hDlg, IDC_VAL_EDIT),
        "C": get_ctrl_text(hDlg, IDC_CYAN_EDIT),
        "M": get_ctrl_text(hDlg, IDC_MAGENTA_EDIT),
        "Y": get_ctrl_text(hDlg, IDC_YELLOW_EDIT),
        "K": get_ctrl_text(hDlg, IDC_BLACK_EDIT),
        "Temp": get_ctrl_text(hDlg, IDC_TEMP_EDIT),
        "Albedo": get_ctrl_text(hDlg, IDC_ALBEDO_EDIT),
        "HEX": get_ctrl_text(hDlg, IDC_HEX_EDIT),
        "RAL": get_ctrl_text(hDlg, IDC_RAL_EDIT),
    }


def find_button_by_text(hDlg, text):
    found = [0]

    def cb(h, lp):
        if gtxt(h).strip().lower() == text.lower():
            found[0] = int(h)
            return False
        return True

    user32.EnumChildWindows(hDlg, WNDENUMPROC(cb), 0)
    return found[0]


def click_ctrl(hCtrl):
    if not hCtrl:
        return
    r = wt.RECT()
    user32.GetClientRect(hCtrl, ctypes.byref(r))
    cx = max(2, (r.right - r.left) // 2)
    cy = max(2, (r.bottom - r.top) // 2)
    lp = (cy << 16) | (cx & 0xFFFF)
    user32.PostMessageW(hCtrl, WM_LBUTTONDOWN, MK_LBUTTON, lp)
    user32.PostMessageW(hCtrl, WM_LBUTTONUP, 0, lp)


def set_color_space(hDlg, idx):
    if not hDlg:
        return False
    hC = user32.GetDlgItem(hDlg, IDC_COLOR_SPACE_COMBO)
    if not hC:
        return False
    cnt = int(user32.SendMessageW(hC, CB_GETCOUNT, 0, 0))
    if idx >= cnt:
        return False
    user32.SendMessageW(hC, CB_SETCURSEL, idx, 0)
    user32.SendMessageW(hDlg, WM_COMMAND, (CBN_SELCHANGE << 16) | IDC_COLOR_SPACE_COMBO, hC)
    return True


def set_ramp_pos(hDlg, cid, frac):
    if not hDlg:
        return
    hR = user32.GetDlgItem(hDlg, cid)
    if not hR:
        return
    r = wt.RECT()
    user32.GetClientRect(hR, ctypes.byref(r))
    w = max(2, r.right - r.left - 1)
    cy = max(2, (r.bottom - r.top) // 2)
    x = max(0, min(w, int(w * frac)))
    lp = (cy << 16) | (x & 0xFFFF)
    user32.PostMessageW(hR, WM_LBUTTONDOWN, MK_LBUTTON, lp)
    user32.PostMessageW(hR, WM_MOUSEMOVE, MK_LBUTTON, lp)
    user32.PostMessageW(hR, WM_LBUTTONUP, 0, lp)


def set_hex_value(hDlg, hex_str):
    if not hDlg:
        return
    hHex = user32.GetDlgItem(hDlg, IDC_HEX_EDIT)
    if not hHex:
        return
    inner = find_descendant_edit(hHex)
    target = inner if inner else hHex
    user32.SetWindowTextW(target, hex_str)
    user32.SendMessageW(hDlg, WM_COMMAND, (EN_KILLFOCUS << 16) | IDC_HEX_EDIT, hHex)


def close_cp(hDlg, mode="OK"):
    if not hDlg or not user32.IsWindowVisible(hDlg):
        return
    btn = find_button_by_text(hDlg, mode)
    if btn:
        click_ctrl(btn)
    else:
        user32.PostMessageW(hDlg, WM_COMMAND, IDOK if mode == "OK" else IDCANCEL, 0)


def click_sme_swatch(preferred_name=None, prefer_win32_idx=0):
    # 1. Try Qt QMaxColorSwatch (Max 2021-2025 Qt rollouts)
    swatches = []
    for w in QtWidgets.QApplication.allWidgets():
        try:
            if w.isVisible() and "ColorSwatch" in w.metaObject().className():
                win = w.window()
                if win and "Slate Material Editor" in win.windowTitle():
                    swatches.append(w)
        except Exception:
            pass
    target = None
    if preferred_name:
        for w in swatches:
            if preferred_name.lower() in w.objectName().lower():
                target = w
                break
    if not target and swatches:
        target = swatches[0]
    if target:
        pos = QtCore.QPointF(target.width() / 2.0, target.height() / 2.0)
        gpos = target.mapToGlobal(pos.toPoint())
        if QT_VER == "PySide6":
            ev_d = QtGui.QMouseEvent(QtCore.QEvent.MouseButtonPress, pos, QtCore.QPointF(gpos), QtCore.Qt.LeftButton, QtCore.Qt.LeftButton, QtCore.Qt.NoModifier)
            ev_u = QtGui.QMouseEvent(QtCore.QEvent.MouseButtonRelease, pos, QtCore.QPointF(gpos), QtCore.Qt.LeftButton, QtCore.Qt.NoButton, QtCore.Qt.NoModifier)
        else:
            ev_d = QtGui.QMouseEvent(QtCore.QEvent.MouseButtonPress, pos, QtCore.Qt.LeftButton, QtCore.Qt.LeftButton, QtCore.Qt.NoModifier)
            ev_u = QtGui.QMouseEvent(QtCore.QEvent.MouseButtonRelease, pos, QtCore.Qt.LeftButton, QtCore.Qt.NoButton, QtCore.Qt.NoModifier)
        QtWidgets.QApplication.postEvent(target, ev_d)
        QtWidgets.QApplication.postEvent(target, ev_u)
        return "Qt:" + target.objectName()

    # 2. Fallback: Classic Win32 ColorSwatch inside SME (standard in 3ds Max 2021!)
    hSme = get_sme_hwnd()
    win32_sw = []
    if hSme:
        def cb_ch(h, lp):
            if user32.IsWindowVisible(h) and user32.IsWindowEnabled(h) and gcls(h) == "ColorSwatch":
                wr = wt.RECT()
                user32.GetWindowRect(h, ctypes.byref(wr))
                w = wr.right - wr.left
                hh = wr.bottom - wr.top
                if w >= 8 and hh >= 8:
                    ptxt = gtxt(user32.GetParent(h))
                    win32_sw.append((int(h), wr.left, wr.top, w, hh, ptxt))
            return True
        user32.EnumChildWindows(hSme, WNDENUMPROC(cb_ch), 0)
    if win32_sw:
        # In SME, prefer swatches inside Parameter Editor rollouts (exclude View1/Graph), sorted by largest wr.left
        param_sw = [item for item in win32_sw if "view" not in item[5].lower()]
        pool = param_sw if param_sw else win32_sw
        pool.sort(key=lambda item: (-item[1], item[2]))
        idx = prefer_win32_idx if prefer_win32_idx < len(pool) else 0
        hSw, wl, wt_top, w, hh, ptxt = pool[idx]
        sx = wl + w // 2
        sy = wt_top + hh // 2
        cx = w // 2
        cy = hh // 2
        lp = (cy << 16) | (cx & 0xFFFF)
        # 3ds Max 2021 ColorSwatch checks cursor position against window rect on LBUTTONUP (DragDetect/PtInRect)
        user32.SetForegroundWindow(hSme)
        user32.SetCursorPos(sx, sy)
        user32.SendMessageW(hSw, WM_LBUTTONDOWN, MK_LBUTTON, lp)
        user32.SendMessageW(hSw, WM_LBUTTONUP, 0, lp)
        return "Win32:ColorSwatch[{}](total={},pos={},{},parent={})".format(idx, len(win32_sw), sx, sy, ptxt)
    return None


class UniversalQARunner(QtCore.QObject):
    def __init__(self):
        super().__init__()
        self.t_start = time.time()
        self.log_lines = []
        self.results = {
            "status": "RUNNING",
            "max_year": MAX_YEAR,
            "qt_binding": QT_VER,
            "pid": PID,
            "started_at": time.strftime("%Y-%m-%d %H:%M:%S"),
            "gui_baseline": get_gui_counts(),
            "available_plugins": {},
            "tests": [],
            "errors": [],
        }
        self.ctx = {}
        self.steps = []
        self.idx = 0
        self.latencies_ms = []
        self.stress_cycles = 0
        self.timer = QtCore.QTimer(self)
        self.timer.setSingleShot(True)
        self.timer.timeout.connect(self._tick)
        self._log("=== CoolPicker 3.0 Universal QA Suite Started (3ds Max {}, {}, PID={}) ===".format(MAX_YEAR, QT_VER, PID))
        self._setup_scene()
        self._build_steps()
        self._save()

    def _log(self, msg):
        line = "[{}] {}".format(time.strftime("%H:%M:%S"), msg)
        self.log_lines.append(line)
        try:
            rt.format("{}\n".format(line))
        except Exception:
            pass

    def record(self, name, passed, details):
        tag = "PASS" if passed else "FAIL"
        self.results["tests"].append({"name": name, "passed": bool(passed), "details": details})
        self._log("[{}] {} -> {}".format(tag, name, json.dumps(details, ensure_ascii=False)[:220]))
        if not passed:
            self.results["errors"].append("{}: {}".format(name, details))

    def _save(self):
        with open(JSON_OUT, "w", encoding="utf-8") as f:
            json.dump(self.results, f, indent=2, ensure_ascii=False)
        with open(LOG_OUT, "w", encoding="utf-8") as f:
            f.write("\n".join(self.log_lines) + "\n")

    def add(self, delay_ms, fn):
        self.steps.append((delay_ms, fn))

    def start(self):
        self.timer.start(80)

    def _setup_scene(self):
        rt.execute("resetMaxFile #noPrompt")
        has_vray_col = hasattr(rt, "VRayColor") and rt.VRayColor is not None
        has_vray_mtl = hasattr(rt, "VRayMtl") and rt.VRayMtl is not None
        has_cor_col = hasattr(rt, "CoronaColor") and rt.CoronaColor is not None
        has_cor_mtl = hasattr(rt, "CoronaPhysicalMtl") and rt.CoronaPhysicalMtl is not None
        has_cor_leg = hasattr(rt, "CoronaMtl") and rt.CoronaMtl is not None
        has_phys = hasattr(rt, "PhysicalMaterial") and rt.PhysicalMaterial is not None

        self.results["available_plugins"] = {
            "VRayColor": has_vray_col,
            "VRayMtl": has_vray_mtl,
            "CoronaColor": has_cor_col,
            "CoronaPhysicalMtl": has_cor_mtl,
            "CoronaMtl": has_cor_leg,
            "PhysicalMaterial": has_phys,
        }
        self._log("Detected plugins: {}".format(self.results["available_plugins"]))

        self.ctx["mats_for_stress"] = []

        # Create hero objects & materials
        if has_vray_col and has_vray_mtl:
            s1 = rt.Sphere(name="Obj_VRayMtl", pos=rt.Point3(-100, 0, 20), radius=20)
            m1 = rt.VRayMtl(name="Mat_VRay")
            mapV = rt.VRayColor(name="Map_VRayColor", color=rt.color(60, 120, 200))
            m1.texmap_diffuse = mapV
            s1.material = m1
            s1.wirecolor = rt.color(200, 50, 50)
            rt.meditMaterials[0] = m1
            rt.meditMaterials[4] = mapV
            self.ctx["mapV"] = mapV
            self.ctx["mats_for_stress"].append(mapV)

        if has_cor_col and (has_cor_mtl or has_cor_leg):
            s2 = rt.Box(name="Obj_Corona", pos=rt.Point3(-40, 0, 0), length=30, width=30, height=30)
            m2 = rt.CoronaPhysicalMtl(name="Mat_Corona") if has_cor_mtl else rt.CoronaMtl(name="Mat_Corona")
            mapC = rt.CoronaColor(name="Map_CoronaColor", color=rt.color(180, 80, 140))
            if has_cor_mtl:
                m2.baseTexmap = mapC
            else:
                m2.texmapDiffuse = mapC
            s2.material = m2
            s2.wirecolor = rt.color(50, 200, 50)
            rt.meditMaterials[1] = m2
            rt.meditMaterials[5] = mapC
            self.ctx["mapC"] = mapC
            self.ctx["mats_for_stress"].append(mapC)

        if has_phys:
            s3 = rt.Teapot(name="Obj_Physical", pos=rt.Point3(25, 0, 0), radius=18)
            m3 = rt.PhysicalMaterial(name="Mat_Physical")
            m3.base_color = rt.color(40, 160, 120)
            s3.material = m3
            s3.wirecolor = rt.color(50, 100, 220)
            rt.meditMaterials[2] = m3
            self.ctx["matP"] = m3
            self.ctx["mats_for_stress"].append(m3)

        s4 = rt.Cylinder(name="Obj_Standard", pos=rt.Point3(85, 0, 0), radius=15, height=35)
        m4 = rt.Standardmaterial(name="Mat_Standard")
        m4.diffuse = rt.color(210, 170, 40)
        s4.material = m4
        s4.wirecolor = rt.color(220, 180, 40)
        rt.meditMaterials[3] = m4
        self.ctx["matS"] = m4
        self.ctx["mats_for_stress"].append(m4)

        # Open Slate Material Editor
        rt.MatEditor.mode = rt.name("advanced")
        rt.MatEditor.Open()
        view = rt.sme.GetView(rt.sme.activeView)
        if view is None:
            rt.sme.CreateView("CoolPicker_QA")
            view = rt.sme.GetView(rt.sme.activeView)
        y = 0
        for m in self.ctx["mats_for_stress"]:
            view.CreateNode(m, rt.Point2(0, y))
            y += 180

    def _tick(self):
        if self.idx >= len(self.steps):
            self._finish()
            return
        delay_ms, fn = self.steps[self.idx]
        self.idx += 1
        t0 = time.perf_counter()
        try:
            fn()
        except Exception:
            self.record("Step_{}_Exception".format(self.idx), False, traceback.format_exc())
            self._save()
        dt = (time.perf_counter() - t0) * 1000.0
        if self.ctx.get("in_stress"):
            self.latencies_ms.append(round(dt, 2))
        if self.idx < len(self.steps):
            self.timer.start(self.steps[self.idx][0])
        else:
            self._finish()

    def _finish(self):
        self.results["gui_final"] = get_gui_counts()
        self.results["duration_sec"] = round(time.time() - self.t_start, 2)
        total = len(self.results["tests"])
        passed = sum(1 for t in self.results["tests"] if t["passed"])
        self.results["summary"] = {
            "total": total,
            "passed": passed,
            "failed": total - passed,
        }
        self.results["status"] = "DONE"
        self._log("=== QA COMPLETE: {}/{} PASSED ({} FAILED) in {}s ===".format(
            passed, total, total - passed, self.results["duration_sec"]
        ))
        self._log("GDI Baseline={} -> Final={} | USER Baseline={} -> Final={}".format(
            self.results["gui_baseline"]["gdi"], self.results["gui_final"]["gdi"],
            self.results["gui_baseline"]["user"], self.results["gui_final"]["user"],
        ))
        self._log("Reports saved:\n  JSON: {}\n  LOG:  {}".format(JSON_OUT, LOG_OUT))
        self._save()

    def _build_steps(self):
        # ============================================================
        # PHASE 1: MATERIALS, LINEAR PRECISION, RESET, HEX, SCALES
        # ============================================================
        if "mapV" in self.ctx:
            def p1_prep_vray():
                h = get_cp_hwnd()
                if h:
                    close_cp(h, "Cancel")
                m = self.ctx["mapV"]
                m.color = rt.color(60, 120, 200)
                self.ctx["orig_v"] = [float(m.red), float(m.green), float(m.blue)]
                rt.sme.SetMtlInParamEditor(m)
            self.add(150, p1_prep_vray)
            self.add(550, lambda: self.ctx.update(via_v=click_sme_swatch("color", 0)))
            self.add(550, lambda: self.ctx.update(via_v=click_sme_swatch("color", 0)) if not get_cp_hwnd() else None)
            def p1_vray_linear():
                h = get_cp_hwnd()
                if not h:
                    self.record("P1_VRayColor_Open", False, "CoolPicker did not open via {}".format(self.ctx.get("via_v")))
                    return
                self.ctx["cp_title"] = gtxt(h)
                set_color_space(h, 1)  # Linear
                click_ctrl(user32.GetDlgItem(h, IDC_RAD_R1FLOAT))
            self.add(350, p1_vray_linear)
            # Saturation drag (crash regression!) & Hue max-right = 360
            self.add(150, lambda: set_ramp_pos(get_cp_hwnd(), IDC_SAT_RAMP, 0.80))
            self.add(150, lambda: set_ramp_pos(get_cp_hwnd(), IDC_HUE_RAMP, 1.0))
            def p1_hue_and_rgb():
                h = get_cp_hwnd()
                if not h:
                    return
                f = read_all_fields(h)
                self.record("P1_Hue_MaxRight_360", f.get("H") == "360", {"hue_end": f.get("H"), "title": self.ctx.get("cp_title")})
                set_ramp_pos(h, IDC_RED_RAMP, 0.45)
                set_ramp_pos(h, IDC_GREEN_RAMP, 0.25)
                set_ramp_pos(h, IDC_BLUE_RAMP, 0.70)
            self.add(180, p1_hue_and_rgb)
            def p1_check_vray_exact():
                h = get_cp_hwnd()
                if not h:
                    return
                f = read_all_fields(h)
                m = self.ctx["mapV"]
                try:
                    ui = [float(f["R"]), float(f["G"]), float(f["B"])]
                    vr = [float(m.red), float(m.green), float(m.blue)]
                    diff = max(abs(ui[i] - vr[i]) for i in range(3))
                    self.record("P1_VRayColor_Linear_ExactMatch", diff <= 0.0015, {
                        "ui": ui, "vray": [round(x, 4) for x in vr], "max_diff": round(diff, 5)
                    })
                except Exception as e:
                    self.record("P1_VRayColor_Linear_ExactMatch", False, "{}, fields={}".format(e, f))
                click_ctrl(find_button_by_text(h, "Reset"))
            self.add(220, p1_check_vray_exact)
            def p1_check_reset():
                h = get_cp_hwnd()
                if not h:
                    return
                m = self.ctx["mapV"]
                res_v = [float(m.red), float(m.green), float(m.blue)]
                orig_v = self.ctx["orig_v"]
                diff = max(abs(res_v[i] - orig_v[i]) for i in range(3))
                self.record("P1_VRayColor_Reset_ExactFloat", diff <= 0.001, {
                    "orig": [round(x, 5) for x in orig_v], "after_reset": [round(x, 5) for x in res_v], "max_diff": round(diff, 6)
                })
                set_color_space(h, 0)  # sRGB
                click_ctrl(user32.GetDlgItem(h, IDC_RAD_R255))
            self.add(220, p1_check_reset)
            self.add(150, lambda: set_hex_value(get_cp_hwnd(), "3A82F6"))
            def p1_hex_ok():
                h = get_cp_hwnd()
                if not h:
                    return
                self.ctx["f_hex_before"] = read_all_fields(h)
                close_cp(h, "OK")
            self.add(200, p1_hex_ok)
            self.add(300, lambda: click_sme_swatch("color", 0))
            def p1_hex_reopen():
                h = get_cp_hwnd()
                f_re = read_all_fields(h) if h else {}
                if h:
                    close_cp(h, "OK")
                fb = self.ctx.get("f_hex_before", {})
                ok = fb.get("HEX", "").upper() == "3A82F6" and f_re.get("HEX", "").upper() == "3A82F6"
                self.record("P1_VRayColor_HEX_RoundTrip", ok, {
                    "before_ok": {"HEX": fb.get("HEX"), "R": fb.get("R"), "G": fb.get("G"), "B": fb.get("B")},
                    "after_reopen": {"HEX": f_re.get("HEX"), "R": f_re.get("R"), "G": f_re.get("G"), "B": f_re.get("B")},
                })
            self.add(350, p1_hex_reopen)

        if "mapC" in self.ctx:
            def p1_prep_cor():
                m = self.ctx["mapC"]
                m.color = rt.color(180, 80, 140)
                self.ctx["orig_c"] = [float(m.color.r), float(m.color.g), float(m.color.b)]
                rt.sme.SetMtlInParamEditor(m)
            self.add(200, p1_prep_cor)
            self.add(400, lambda: click_sme_swatch("color", 0))
            self.add(350, lambda: (set_color_space(get_cp_hwnd(), 0), set_hex_value(get_cp_hwnd(), "E05A2B")))
            def p1_cor_cancel():
                h = get_cp_hwnd()
                m = self.ctx["mapC"]
                self.ctx["mid_c"] = [float(m.color.r), float(m.color.g), float(m.color.b)]
                if h:
                    close_cp(h, "Cancel")
            self.add(220, p1_cor_cancel)
            def p1_cor_chk_cancel():
                m = self.ctx["mapC"]
                orig = self.ctx["orig_c"]
                mid = self.ctx.get("mid_c", orig)
                aft = [float(m.color.r), float(m.color.g), float(m.color.b)]
                ok = max(abs(aft[i] - orig[i]) for i in range(3)) <= 1.5 and max(abs(mid[i] - orig[i]) for i in range(3)) > 15.0
                self.record("P1_CoronaColor_Cancel_Revert", ok, {"orig": orig, "mid": mid, "after_cancel": aft})
                click_sme_swatch("color", 0)
            self.add(280, p1_cor_chk_cancel)
            self.add(350, lambda: set_hex_value(get_cp_hwnd(), "22CC88"))
            self.add(200, lambda: close_cp(get_cp_hwnd(), "OK"))
            def p1_cor_chk_ok():
                m = self.ctx["mapC"]
                orig = self.ctx["orig_c"]
                fin = [float(m.color.r), float(m.color.g), float(m.color.b)]
                ok = max(abs(fin[i] - orig[i]) for i in range(3)) > 15.0
                self.record("P1_CoronaColor_OK_Apply", ok, {"orig": orig, "final": fin})
            self.add(280, p1_cor_chk_ok)

        if "matP" in self.ctx:
            def p1_prep_phys():
                m = self.ctx["matP"]
                m.base_color = rt.color(40, 160, 120)
                self.ctx["orig_p"] = [float(m.base_color.r), float(m.base_color.g), float(m.base_color.b)]
                rt.sme.SetMtlInParamEditor(m)
            self.add(180, p1_prep_phys)
            self.add(400, lambda: self.ctx.update(via_p=click_sme_swatch("base_color", 0)))
            self.add(350, lambda: set_hex_value(get_cp_hwnd(), "FF6600"))
            self.add(200, lambda: close_cp(get_cp_hwnd(), "OK"))
            def p1_chk_phys():
                m = self.ctx["matP"]
                orig = self.ctx["orig_p"]
                fin = [float(m.base_color.r), float(m.base_color.g), float(m.base_color.b)]
                ok = max(abs(fin[i] - orig[i]) for i in range(3)) > 15.0
                self.record("P1_PhysicalMtl_Apply", ok, {"orig": orig, "new": fin, "via": self.ctx.get("via_p")})
            self.add(280, p1_chk_phys)

        # Scales x Color Spaces + Boundary Colors
        primary_mtl = self.ctx["mats_for_stress"][0]
        self.add(150, lambda: rt.sme.SetMtlInParamEditor(primary_mtl))
        self.add(400, lambda: click_sme_swatch("color", 0))
        def p1_scales_init():
            h = get_cp_hwnd()
            if not h:
                return
            self.ctx["scale_snap"] = {}
            set_hex_value(h, "4682B4")
        self.add(350, p1_scales_init)
        for cs_idx, cs_name in [(0, "sRGB"), (1, "Linear")]:
            for rad_id, rad_name in [(IDC_RAD_R255, "0-255"), (IDC_RAD_R100, "0-100"), (IDC_RAD_R1FLOAT, "0-1.0")]:
                def _set_sc(ci=cs_idx, ri=rad_id):
                    h = get_cp_hwnd()
                    if h:
                        set_color_space(h, ci)
                        click_ctrl(user32.GetDlgItem(h, ri))
                self.add(90, _set_sc)
                def _rd(cn=cs_name, rn=rad_name):
                    h = get_cp_hwnd()
                    if not h:
                        return
                    f = read_all_fields(h)
                    self.ctx.setdefault("scale_snap", {}).setdefault(cn, {})[rn] = {k: f.get(k, "") for k in ("R", "G", "B", "H", "S", "V")}
                self.add(100, _rd)

        self.add(100, lambda: (set_color_space(get_cp_hwnd(), 0), click_ctrl(user32.GetDlgItem(get_cp_hwnd(), IDC_RAD_R255)), set_hex_value(get_cp_hwnd(), "000000")))
        self.add(110, lambda: self.ctx.update(b_black=read_all_fields(get_cp_hwnd())))
        self.add(90, lambda: set_hex_value(get_cp_hwnd(), "FFFFFF"))
        self.add(110, lambda: self.ctx.update(b_white=read_all_fields(get_cp_hwnd())))
        self.add(90, lambda: set_hex_value(get_cp_hwnd(), "808080"))
        def p1_finish():
            b_gray = read_all_fields(get_cp_hwnd())
            snap = self.ctx.get("scale_snap", {})
            ok_fmt = (snap.get("sRGB", {}).get("0-255", {}).get("R", "") != "" and
                      "." not in snap["sRGB"]["0-255"]["R"] and
                      "." in snap.get("Linear", {}).get("0-1.0", {}).get("R", ""))
            self.record("P1_Scales_And_ColorSpaces", ok_fmt, snap)
            bb = self.ctx.get("b_black", {})
            bw = self.ctx.get("b_white", {})
            ok_b = (bb.get("R") == "0" and bw.get("R") == "255" and b_gray.get("R") == "128")
            self.record("P1_Boundary_Colors", ok_b, {"black_R": bb.get("R"), "white_R": bw.get("R"), "gray_R": b_gray.get("R"), "hue_anchor": b_gray.get("H")})
        self.add(120, p1_finish)

        # ============================================================
        # PHASE 2: CMYK LINEAR, PLANE/TRI JITTER, TABS
        # ============================================================
        def p2_cmyk_setup():
            h = get_cp_hwnd()
            if not h:
                return
            set_color_space(h, 1)  # Linear
            click_ctrl(user32.GetDlgItem(h, IDC_RAD_R255))
            for cid, fr in [(IDC_CYAN_RAMP, 0.35), (IDC_MAGENTA_RAMP, 0.55), (IDC_YELLOW_RAMP, 0.25), (IDC_BLACK_RAMP, 0.20)]:
                set_ramp_pos(h, cid, fr)
        self.add(150, p2_cmyk_setup)
        def p2_cmyk_drag_c():
            h = get_cp_hwnd()
            if not h:
                return
            self.ctx["cmyk_before"] = read_all_fields(h)
            set_ramp_pos(h, IDC_CYAN_RAMP, 0.80)
        self.add(200, p2_cmyk_drag_c)
        def p2_cmyk_check():
            h = get_cp_hwnd()
            if not h:
                return
            aft = read_all_fields(h)
            bef = self.ctx.get("cmyk_before", {})
            ok = (bef.get("C") != aft.get("C") and bef.get("M") == aft.get("M") and bef.get("Y") == aft.get("Y") and bef.get("K") == aft.get("K"))
            self.record("P2_CMYK_Linear_Independence", ok, {
                "before": {k: bef.get(k) for k in ("C", "M", "Y", "K")},
                "after_drag_C": {k: aft.get(k) for k in ("C", "M", "Y", "K")},
            })
        self.add(200, p2_cmyk_check)

        # Plane HV drag & jitter check
        self.add(100, lambda: (set_color_space(get_cp_hwnd(), 0), click_ctrl(user32.GetDlgItem(get_cp_hwnd(), IDC_MODE_PLANE))))
        self.add(150, lambda: click_ctrl(user32.GetDlgItem(get_cp_hwnd(), IDC_PLANE_BTN_HV)))
        def p2_plane_start():
            h = get_cp_hwnd()
            if not h:
                return
            hC = user32.GetDlgItem(h, IDC_BIG_PICKER)
            r = wt.RECT()
            user32.GetClientRect(hC, ctypes.byref(r))
            w, hh = max(10, r.right - r.left), max(10, r.bottom - r.top)
            y = int(hh * 0.40)
            self.ctx["plane_samples"] = []
            self.ctx["plane_canvas"] = (hC, w, hh, y)
            user32.PostMessageW(hC, WM_LBUTTONDOWN, MK_LBUTTON, (y << 16) | int(w * 0.15))
        self.add(140, p2_plane_start)
        for sf in [0.25, 0.40, 0.55, 0.70, 0.85]:
            self.add(45, lambda f=sf: user32.PostMessageW(self.ctx["plane_canvas"][0], WM_MOUSEMOVE, MK_LBUTTON, (self.ctx["plane_canvas"][3] << 16) | int(self.ctx["plane_canvas"][1] * f)) if "plane_canvas" in self.ctx else None)
            self.add(45, lambda: self.ctx["plane_samples"].append([read_all_fields(get_cp_hwnd()).get(k, "") for k in ("H", "S", "V")]) if "plane_samples" in self.ctx else None)
        def p2_plane_end():
            if "plane_canvas" not in self.ctx:
                self.record("P2_Plane_HV_NoJitter", False, "No canvas")
                return
            hC, w, hh, y = self.ctx["plane_canvas"]
            user32.PostMessageW(hC, WM_LBUTTONUP, 0, (y << 16) | int(w * 0.85))
            samps = self.ctx["plane_samples"]
            hues = [int(x[0]) for x in samps if x[0].isdigit()]
            vals = [int(x[2]) for x in samps if x[2].isdigit()]
            ok = len(hues) >= 4 and all(hues[i] <= hues[i + 1] for i in range(len(hues) - 1)) and (hues[-1] - hues[0] > 80) and (max(vals) - min(vals) <= 2)
            self.record("P2_Plane_HV_NoJitter", ok, {"samples_HSV": samps})
        self.add(60, p2_plane_end)

        # Tri drag & jitter check
        self.add(120, lambda: click_ctrl(user32.GetDlgItem(get_cp_hwnd(), IDC_MODE_TRI)))
        def p2_tri_start():
            h = get_cp_hwnd()
            if not h:
                return
            hC = user32.GetDlgItem(h, IDC_BIG_PICKER)
            r = wt.RECT()
            user32.GetClientRect(hC, ctypes.byref(r))
            w, hh = max(10, r.right - r.left), max(10, r.bottom - r.top)
            self.ctx["tri_samples"] = []
            self.ctx["tri_canvas"] = (hC, w, hh)
            user32.PostMessageW(hC, WM_LBUTTONDOWN, MK_LBUTTON, (int(hh * 0.50) << 16) | int(w * 0.35))
        self.add(180, p2_tri_start)
        for sf in [0.40, 0.48, 0.56, 0.64, 0.70]:
            self.add(45, lambda f=sf: user32.PostMessageW(self.ctx["tri_canvas"][0], WM_MOUSEMOVE, MK_LBUTTON, (int(self.ctx["tri_canvas"][2] * 0.50) << 16) | int(self.ctx["tri_canvas"][1] * f)) if "tri_canvas" in self.ctx else None)
            self.add(45, lambda: self.ctx["tri_samples"].append([read_all_fields(get_cp_hwnd()).get(k, "") for k in ("H", "S", "V")]) if "tri_samples" in self.ctx else None)
        def p2_tri_end():
            if "tri_canvas" not in self.ctx:
                self.record("P2_Tri_NoJitter", False, "No canvas")
                return
            hC, w, hh = self.ctx["tri_canvas"]
            user32.PostMessageW(hC, WM_LBUTTONUP, 0, (int(hh * 0.50) << 16) | int(w * 0.70))
            samps = self.ctx["tri_samples"]
            sats = [int(x[1]) for x in samps if x[1].isdigit()]
            ok = len(sats) >= 4 and all(sats[i] <= sats[i + 1] + 1 for i in range(len(sats) - 1)) and (sats[-1] - sats[0] > 40)
            self.record("P2_Tri_NoJitter", ok, {"samples_HSV": samps})
        self.add(60, p2_tri_end)

        # Tabs: Mixer, Harmony (6 schemes), Library, History
        self.add(120, lambda: click_ctrl(user32.GetDlgItem(get_cp_hwnd(), IDC_MODE_MIXER)))
        self.add(180, lambda: click_ctrl(user32.GetDlgItem(get_cp_hwnd(), IDC_MODE_HARMONY)))
        def p2_harmony():
            h = get_cp_hwnd()
            if not h:
                return
            hSch = user32.GetDlgItem(h, IDC_HARMONY_SCHEME)
            for i in range(6):
                if hSch:
                    user32.SendMessageW(hSch, CB_SETCURSEL, i, 0)
                    user32.SendMessageW(h, WM_COMMAND, (CBN_SELCHANGE << 16) | IDC_HARMONY_SCHEME, hSch)
            click_ctrl(user32.GetDlgItem(h, IDC_HARMONY_SYNC))
            click_ctrl(user32.GetDlgItem(h, IDC_HARMONY_TO_HISTORY))
        self.add(200, p2_harmony)
        self.add(150, lambda: click_ctrl(user32.GetDlgItem(get_cp_hwnd(), IDC_MODE_LIBRARY)))
        self.add(180, lambda: click_ctrl(user32.GetDlgItem(get_cp_hwnd(), IDC_MODE_TRI)))
        self.add(150, lambda: click_ctrl(user32.GetDlgItem(get_cp_hwnd(), IDC_HIST_SWATCH1)))
        self.add(150, lambda: self.record("P2_Tabs_Mixer_Harmony_Library_History", get_cp_hwnd() != 0, {"fields": read_all_fields(get_cp_hwnd())}))

        # ============================================================
        # PHASE 3: 555 OBJECTS STRESS TEST, GDI/USER LEAKS, SCENE RESET
        # ============================================================
        def p3_build_555():
            rt.disableSceneRedraw()
            mats = [rt.meditMaterials[i] for i in range(4) if rt.meditMaterials[i] is not None]
            cols = [
                rt.color(220, 60, 60), rt.color(60, 200, 80), rt.color(60, 120, 230), rt.color(230, 180, 40),
                rt.color(180, 70, 220), rt.color(50, 200, 200), rt.color(240, 120, 50), rt.color(140, 220, 60),
            ]
            idx = 0
            for gx in range(25):
                for gy in range(22):
                    idx += 1
                    px = (gx - 12) * 35.0
                    py = (gy - 11) * 35.0 + 200.0
                    mtype = idx % 5
                    if mtype == 0:
                        obj = rt.Box(pos=rt.Point3(px, py, 0), length=18, width=18, height=18)
                    elif mtype == 1:
                        obj = rt.Sphere(pos=rt.Point3(px, py, 9), radius=9, segs=12)
                    elif mtype == 2:
                        obj = rt.Cylinder(pos=rt.Point3(px, py, 0), radius=8, height=20, sides=12)
                    elif mtype == 3:
                        obj = rt.Cone(pos=rt.Point3(px, py, 0), radius1=9, radius2=0, height=20, sides=12)
                    else:
                        obj = rt.Teapot(pos=rt.Point3(px, py, 0), radius=8, segments=4)
                    obj.name = "StressObj_{}".format(idx)
                    if mats:
                        obj.material = mats[idx % len(mats)]
                    obj.wirecolor = cols[idx % len(cols)]
            rt.enableSceneRedraw()
            rt.completeRedraw()
            self.results["gui_before_stress"] = get_gui_counts()
            self.ctx["in_stress"] = True
            self._log("Created 550+ objects (total={}), starting 20-cycle stress test...".format(int(rt.objects.count)))
        self.add(150, p3_build_555)

        tabs = [IDC_MODE_PLANE, IDC_MODE_TRI, IDC_MODE_MIXER, IDC_MODE_HARMONY, IDC_MODE_LIBRARY]
        for c in range(20):
            frac = 0.15 + 0.7 * ((c % 10) / 9.0)
            tid = tabs[c % len(tabs)]
            def _cyc(fr=frac, t_id=tid):
                h = get_cp_hwnd()
                if h:
                    set_ramp_pos(h, IDC_SAT_RAMP, fr)
                    set_ramp_pos(h, IDC_HUE_RAMP, 1.0 - fr)
                    click_ctrl(user32.GetDlgItem(h, t_id))
                    self.stress_cycles += 1
            self.add(90, _cyc)

        def p3_record_stress():
            self.ctx["in_stress"] = False
            gui_after = get_gui_counts()
            self.results["gui_after_stress"] = gui_after
            gui_before = self.results.get("gui_before_stress", gui_after)
            gdi_delta = gui_after["gdi"] - gui_before["gdi"]
            user_delta = gui_after["user"] - gui_before["user"]
            avg_ms = round(sum(self.latencies_ms) / max(1, len(self.latencies_ms)), 2)
            max_ms = round(max(self.latencies_ms) if self.latencies_ms else 0.0, 2)
            self.record("P3_555Objects_Stress_And_Leaks", self.stress_cycles >= 18 and gdi_delta <= 25 and user_delta <= 25, {
                "object_count": int(rt.objects.count),
                "completed_cycles": self.stress_cycles,
                "avg_step_ms": avg_ms,
                "max_step_ms": max_ms,
                "gdi_delta": gdi_delta,
                "user_delta": user_delta,
            })
        self.add(150, p3_record_stress)

        # Scene Reset while CoolPicker is open (OnSceneReset safety)
        def p3_scene_reset():
            was_open = get_cp_hwnd() != 0
            rt.execute("resetMaxFile #noPrompt")
            still_open = get_cp_hwnd() != 0
            self.record("P3_SceneReset_While_Open", was_open and not still_open, {
                "was_open_before_reset": was_open,
                "visible_after_reset": still_open,
                "objects_after_reset": int(rt.objects.count),
            })
        self.add(200, p3_scene_reset)


_G_UNIVERSAL_QA = UniversalQARunner()
_G_UNIVERSAL_QA.start()
