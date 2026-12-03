# -*- coding: utf-8 -*-
"""
CoolPicker 3.0 Multi-Version Comprehensive QA Matrix (3ds Max 2023 / 2025 / 2027)
Supports both PySide2 (2023) and PySide6 (2025/2027), Qt & Win32 SME swatches,
15 real scene objects across CoronaPhysicalMtl+CoronaColor, VRayMtl+VRayColor, PhysicalMaterial,
all UI tabs (Plane, Tri, Mixer, Harmony, Library, History), all scales (0-255, 0-100, 0-1.0),
all spaces (sRGB, Linear, OCIO Rec.709-sRGB, OCIO ACEScg), Modal+Modeless isolation,
Corona Kelvin parity, and GDI/USER stability.
"""

import ctypes
import ctypes.wintypes as wt
import json
import os
import re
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
u = ctypes.windll.user32
k32 = ctypes.windll.kernel32
PID = os.getpid()

u.SendMessageW.argtypes = [wt.HWND, wt.UINT, wt.WPARAM, ctypes.c_void_p]
u.SendMessageW.restype = ctypes.c_ssize_t
u.PostMessageW.argtypes = [wt.HWND, wt.UINT, wt.WPARAM, ctypes.c_void_p]
u.PostMessageW.restype = wt.BOOL
u.GetDlgItem.argtypes = [wt.HWND, ctypes.c_int]
u.GetDlgItem.restype = wt.HWND
u.GetClassNameW.argtypes = [wt.HWND, wt.LPWSTR, ctypes.c_int]
u.GetWindowTextW.argtypes = [wt.HWND, wt.LPWSTR, ctypes.c_int]
u.SetWindowTextW.argtypes = [wt.HWND, wt.LPCWSTR]
u.IsWindowVisible.argtypes = [wt.HWND]
u.GetParent.argtypes = [wt.HWND]
u.GetParent.restype = wt.HWND
u.GetClientRect.argtypes = [wt.HWND, ctypes.POINTER(wt.RECT)]
u.GetWindowRect.argtypes = [wt.HWND, ctypes.POINTER(wt.RECT)]
u.GetGuiResources.argtypes = [wt.HANDLE, wt.DWORD]
u.GetGuiResources.restype = wt.DWORD

WNDENUMPROC = ctypes.WINFUNCTYPE(wt.BOOL, wt.HWND, wt.LPARAM)
SCRIPT_DIR = os.path.dirname(os.path.abspath(__file__))

WM_LBUTTONDOWN = 0x0201
WM_LBUTTONUP = 0x0202
WM_MOUSEMOVE = 0x0200
MK_LBUTTON = 0x0001
WM_COMMAND = 0x0111
CB_SETCURSEL = 0x014E
CB_GETCOUNT = 0x0146
CBN_SELCHANGE = 1
EN_KILLFOCUS = 0x0200
EN_CHANGE = 0x0300
LB_GETCOUNT = 0x018B
LB_SETCURSEL = 0x0186
LBN_SELCHANGE = 1
LBN_DBLCLK = 2

IDC_HUE_RAMP = 1006
IDC_CYAN_RAMP = 1012
IDC_ORIGINAL_SWATCH = 1018
IDC_BIG_PICKER = 1020
IDC_TEMP_RAMP = 1520
IDC_ALBEDO_RAMP = 1526
IDC_FLOW_RAMP = 1620

IDC_RED_EDIT, IDC_GREEN_EDIT, IDC_BLUE_EDIT = 1489, 1490, 1491
IDC_HUE_EDIT, IDC_SAT_EDIT, IDC_VAL_EDIT = 1492, 1493, 1494
IDC_CYAN_EDIT, IDC_MAGENTA_EDIT, IDC_YELLOW_EDIT, IDC_BLACK_EDIT = 1502, 1504, 1506, 1508
IDC_TEMP_EDIT, IDC_HEX_EDIT, IDC_RAL_EDIT, IDC_ALBEDO_EDIT = 1521, 1523, 1525, 1527

IDC_RAD_R255, IDC_RAD_R100, IDC_RAD_R1FLOAT = 1022, 1023, 1029
IDC_COLOR_SPACE_COMBO = 1596

IDC_MODE_PLANE, IDC_MODE_TRI, IDC_MODE_MIXER, IDC_MODE_HARMONY, IDC_MODE_LIBRARY = 1545, 1546, 1547, 1548, 1549
IDC_PLANE_BTN_HS, IDC_PLANE_BTN_SV, IDC_PLANE_BTN_HV = 1586, 1587, 1589
IDC_HARMONY_WHEEL, IDC_HARMONY_SCHEME, IDC_HARMONY_SYNC, IDC_HARMONY_TO_HISTORY = 1536, 1537, 1575, 1576
IDC_HIST_SWATCH1 = 1601
IDC_LIB_CATALOG_COMBO, IDC_LIB_SEARCH_EDIT, IDC_LIB_COLOR_LIST = 1591, 1592, 1593


def detect_year():
    return str(1998 + int(rt.maxVersion()[0]) // 1000)


def has_ocio():
    try:
        _ = rt.ColorPipelineMgr.Mode
        return True
    except Exception:
        return False


def get_gui_counts():
    hProc = k32.GetCurrentProcess()
    return (int(u.GetGuiResources(hProc, 0)), int(u.GetGuiResources(hProc, 1)))


def gcls(h):
    b = ctypes.create_unicode_buffer(128)
    u.GetClassNameW(h, b, 128)
    return b.value


def gtxt(h):
    b = ctypes.create_unicode_buffer(256)
    u.GetWindowTextW(h, b, 256)
    return b.value


def find_cp_windows():
    found = []
    def cb(h, lp):
        pid = wt.DWORD()
        u.GetWindowThreadProcessId(h, ctypes.byref(pid))
        if pid.value == PID and u.IsWindowVisible(h):
            if gcls(h) == "CoolPickerMainPanel" or "CoolPicker" in gtxt(h):
                found.append(h)
        return True
    u.EnumWindows(WNDENUMPROC(cb), 0)
    return found


def get_cp_hwnd():
    w = find_cp_windows()
    return w[0] if w else None


def find_desc(hParent, cid):
    h = u.GetDlgItem(hParent, cid)
    if h:
        return h
    out = []
    def cb(ch, lp):
        if u.GetDlgCtrlID(ch) == cid:
            out.append(ch)
            return False
        return True
    u.EnumChildWindows(hParent, WNDENUMPROC(cb), 0)
    return out[0] if out else None


def find_desc_class(hParent, cls_name):
    out = []
    def cb(ch, lp):
        if gcls(ch) == cls_name and u.IsWindowVisible(ch):
            out.append(ch)
            return False
        return True
    u.EnumChildWindows(hParent, WNDENUMPROC(cb), 0)
    return out[0] if out else None


def find_edit(hParent):
    out = []
    def cb(ch, lp):
        if gcls(ch) == "Edit":
            out.append(ch)
            return False
        return True
    u.EnumChildWindows(hParent, WNDENUMPROC(cb), 0)
    return out[0] if out else None


def gctrl(hDlg, cid):
    h = find_desc(hDlg, cid)
    if not h:
        return None
    t = gtxt(h)
    if t == "":
        he = find_edit(h)
        if he:
            t = gtxt(he)
    return t


def read_all(hDlg):
    ids = {
        "R": IDC_RED_EDIT, "G": IDC_GREEN_EDIT, "B": IDC_BLUE_EDIT,
        "H": IDC_HUE_EDIT, "S": IDC_SAT_EDIT, "V": IDC_VAL_EDIT,
        "C": IDC_CYAN_EDIT, "M": IDC_MAGENTA_EDIT, "Y": IDC_YELLOW_EDIT, "K": IDC_BLACK_EDIT,
        "Temp": IDC_TEMP_EDIT, "Albedo": IDC_ALBEDO_EDIT, "HEX": IDC_HEX_EDIT, "RAL": IDC_RAL_EDIT,
    }
    return {k: gctrl(hDlg, cid) for k, cid in ids.items()}


def click_ctrl(hCtrl):
    if not hCtrl:
        return False
    r = wt.RECT()
    u.GetClientRect(hCtrl, ctypes.byref(r))
    lp = (max(2, (r.bottom - r.top) // 2) << 16) | max(2, (r.right - r.left) // 2)
    u.SendMessageW(hCtrl, WM_LBUTTONDOWN, MK_LBUTTON, lp)
    u.SendMessageW(hCtrl, WM_LBUTTONUP, 0, lp)
    return True


def drag_ctrl(hCtrl, x1f, y1f, x2f, y2f, steps=6):
    if not hCtrl:
        return False
    r = wt.RECT()
    u.GetClientRect(hCtrl, ctypes.byref(r))
    w, h = max(4, r.right - r.left), max(4, r.bottom - r.top)
    u.SendMessageW(hCtrl, WM_LBUTTONDOWN, MK_LBUTTON, (int(h * y1f) << 16) | int(w * x1f))
    for i in range(1, steps + 1):
        t = i / float(steps)
        x, y = int(w * (x1f + (x2f - x1f) * t)), int(h * (y1f + (y2f - y1f) * t))
        u.SendMessageW(hCtrl, WM_MOUSEMOVE, MK_LBUTTON, (y << 16) | x)
    u.SendMessageW(hCtrl, WM_LBUTTONUP, 0, (int(h * y2f) << 16) | int(w * x2f))
    return True


def set_ramp_pos(hDlg, cid, frac):
    hr = u.GetDlgItem(hDlg, cid)
    if not hr:
        return False
    r = wt.RECT()
    u.GetClientRect(hr, ctypes.byref(r))
    w, h = max(2, r.right - r.left - 1), max(2, r.bottom - r.top)
    x = max(0, min(w, int(w * frac)))
    lp = ((h // 2) << 16) | (x & 0xFFFF)
    u.PostMessageW(hr, WM_LBUTTONDOWN, MK_LBUTTON, lp)
    u.PostMessageW(hr, WM_MOUSEMOVE, MK_LBUTTON, lp)
    u.PostMessageW(hr, WM_LBUTTONUP, 0, lp)
    QtWidgets.QApplication.processEvents()
    time.sleep(0.03)
    QtWidgets.QApplication.processEvents()
    return True


def set_cs(hDlg, idx):
    hc = u.GetDlgItem(hDlg, IDC_COLOR_SPACE_COMBO)
    if not hc:
        return False
    cnt = int(u.SendMessageW(hc, CB_GETCOUNT, 0, 0))
    if idx >= cnt:
        return False
    u.SendMessageW(hc, CB_SETCURSEL, idx, 0)
    u.SendMessageW(hDlg, WM_COMMAND, (CBN_SELCHANGE << 16) | IDC_COLOR_SPACE_COMBO, hc)
    return True


def set_hex(hDlg, hex_str):
    hHex = u.GetDlgItem(hDlg, IDC_HEX_EDIT)
    if not hHex:
        return False
    he = find_edit(hHex) or hHex
    u.SetWindowTextW(he, hex_str)
    u.SendMessageW(hDlg, WM_COMMAND, (EN_KILLFOCUS << 16) | IDC_HEX_EDIT, hHex)
    return True


def close_cp(hDlg, mode="OK"):
    if hDlg and u.IsWindowVisible(hDlg):
        u.PostMessageW(hDlg, WM_COMMAND, 1 if mode == "OK" else 2, 0)


def click_sme_swatch(preferred_name=None):
    # 1. Try Qt widgets (2023/2025/2027 PhysicalMaterial, CoronaColor, VRayColor)
    for w in QtWidgets.QApplication.allWidgets():
        try:
            cls = w.metaObject().className()
            if ("ColorSwatch" in cls or "ColorPicker" in cls) and w.isVisible() and w.width() > 8 and w.height() > 8:
                obj_name = (w.objectName() or "").lower()
                if preferred_name and preferred_name.lower() not in obj_name:
                    continue
                pos = QtCore.QPoint(w.width() // 2, w.height() // 2)
                if QT_VER == "PySide6":
                    for et, btns in [(QtCore.QEvent.MouseButtonPress, QtCore.Qt.LeftButton), (QtCore.QEvent.MouseButtonRelease, QtCore.Qt.NoButton)]:
                        ev = QtGui.QMouseEvent(et, QtCore.QPointF(pos), QtCore.QPointF(w.mapToGlobal(pos)), QtCore.Qt.LeftButton, btns, QtCore.Qt.NoModifier)
                        QtWidgets.QApplication.sendEvent(w, ev)
                else:
                    for et, btns in [(QtCore.QEvent.MouseButtonPress, QtCore.Qt.LeftButton), (QtCore.QEvent.MouseButtonRelease, QtCore.Qt.NoButton)]:
                        ev = QtGui.QMouseEvent(et, pos, w.mapToGlobal(pos), QtCore.Qt.LeftButton, btns, QtCore.Qt.NoModifier)
                        QtWidgets.QApplication.sendEvent(w, ev)
                return f"Qt:{obj_name or cls}"
        except Exception:
            pass
    # 2. Fallback: Win32 ColorSwatch inside SME ParamEditor (excluding View1 canvas)
    sme_wins = []
    def cb_top(h, lp):
        p = wt.DWORD()
        u.GetWindowThreadProcessId(h, ctypes.byref(p))
        if p.value == PID and u.IsWindowVisible(h) and "Slate Material Editor" in gtxt(h):
            sme_wins.append(h)
        return True
    u.EnumWindows(WNDENUMPROC(cb_top), 0)
    for hSme in sme_wins:
        swatches = []
        def cb_ch(ch, lp):
            if u.IsWindowVisible(ch) and gcls(ch) == "ColorSwatch":
                par_txt = gtxt(u.GetParent(ch))
                if par_txt != "View1":
                    swatches.append((ch, par_txt))
            return True
        u.EnumChildWindows(hSme, WNDENUMPROC(cb_ch), 0)
        if swatches:
            hSw, ptxt = swatches[0]
            click_ctrl(hSw)
            return f"Win32:ColorSwatch(parent={ptxt})"
    return None


def sample_corona_kelvin(kelvin):
    mxs = f"""
    (
        local cc = CoronaColor()
        cc.method = 2
        cc.temperature = {kelvin}
        local bm = bitmap 4 4
        renderMap cc into:bm size:[4,4] filter:false
        local px = (getPixels bm [0,0] 1)[1]
        close bm
        #(px.r, px.g, px.b)
    )
    """
    res = rt.execute(mxs)
    lin = [float(res[0]) / 255.0, float(res[1]) / 255.0, float(res[2]) / 255.0]
    return [round((max(0.0, min(1.0, c)) ** (1.0 / 2.2)) * 255.0, 2) for c in lin]


def parse_kelvin_table(kelvin):
    path = os.path.join(os.path.dirname(SCRIPT_DIR), "CoolPicker", "Math", "KelvinTable.cpp")
    target = f"// {int(kelvin)}K"
    with open(path, "r", encoding="utf-8") as f:
        for line in f:
            if target in line:
                m = re.search(r"\{\s*(\d+)\s*,\s*(\d+)\s*,\s*(\d+)\s*\}", line)
                if m:
                    return [int(m.group(1)), int(m.group(2)), int(m.group(3))]
    return None


class MultiVersionQARunner:
    def __init__(self):
        self.year = detect_year()
        self.ocio_supported = has_ocio()
        self.orig_cm = str(rt.ColorPipelineMgr.Mode) if self.ocio_supported else "Gamma"
        self.orig_rs = str(rt.ColorPipelineMgr.RenderingColorSpace) if self.ocio_supported else "Gamma 2.2"
        self.t0 = time.time()
        self.gdi0, self.usr0 = get_gui_counts()
        self.results = []
        self.logs = []
        self.queue = []
        self.ctx = {}

    def log(self, msg):
        line = f"[{time.strftime('%H:%M:%S')}] {msg}"
        self.logs.append(line)
        print(line)

    def rec(self, name, passed, details):
        self.results.append({"test": name, "passed": bool(passed), "details": details})
        self.log(f"[{'PASS' if passed else 'FAIL'}] {name} -> {json.dumps(details, ensure_ascii=False)}")

    def enq(self, ms, fn):
        self.queue.append((ms, fn))

    def start(self):
        self.log(f"=== CoolPicker 3.0 Matrix QA (3ds Max {self.year}, {QT_VER}, PID={PID}, OCIO={self.ocio_supported}) ===")
        self._plan()
        self._next()

    def _next(self):
        if not self.queue:
            self._finish()
            return
        delay, fn = self.queue.pop(0)
        QtCore.QTimer.singleShot(delay, lambda: self._run(fn))

    def _run(self, fn):
        try:
            fn()
        except Exception as e:
            self.rec("UNHANDLED_EXCEPTION", False, {"error": str(e), "tb": traceback.format_exc()})
        self._next()

    def _close_any(self):
        for h in find_cp_windows():
            close_cp(h, "CANCEL")

    def _open_in_sme(self, node, map_obj):
        self._close_any()
        self.sme_view.SelectNone()
        node.selected = True
        rt.sme.SetMtlInParamEditor(map_obj)

    def _plan(self):
        self.enq(100, self.step_setup_15_objects)
        # Full UI & Tabs check on VRayColor
        self.enq(400, lambda: self._open_in_sme(self.n_vc, self.vray_map))
        self.enq(450, lambda: click_sme_swatch())
        self.enq(500, self.step_ui_tabs_and_all_controls)
        self.enq(300, self.step_ui_library_history_modal_modeless)
        self.enq(350, self.step_reset_and_cancel_corona_open)
        self.enq(500, self.step_reset_and_cancel_corona_verify)

        # Color Management Matrix
        cm_modes = [("Gamma_22", "Gamma", None)]
        if self.ocio_supported:
            cm_modes.append(("OCIO_Rec709", "OCIO_Default", "scene-linear Rec.709-sRGB"))
            cm_modes.append(("OCIO_ACEScg", "OCIO_Default", "ACEScg"))

        for lbl, cm, rs in cm_modes:
            self.enq(350, lambda l=lbl, c=cm, r=rs: self.step_set_mode(l, c, r))
            self.enq(500, lambda: self._open_in_sme(self.n_cc, self.corona_map))
            self.enq(450, lambda: click_sme_swatch())
            self.enq(450, lambda l=lbl: self.step_apply_map(l, "CoronaColor", self.corona_map))
            self.enq(350, lambda: self._open_in_sme(self.n_vc, self.vray_map))
            self.enq(450, lambda: click_sme_swatch())
            self.enq(450, lambda l=lbl: self.step_apply_map(l, "VRayColor", self.vray_map))
            self.enq(350, lambda: self._open_in_sme(self.n_pm, self.phys_mtl))
            self.enq(450, lambda: click_sme_swatch(preferred_name="base_color"))
            self.enq(450, lambda l=lbl: self.step_apply_map(l, "PhysicalMaterial", self.phys_mtl))
            self.enq(300, lambda l=lbl: self.step_verify_mode_parity(l))

        self.enq(300, self.step_kelvin_parity_and_restore)

    def step_setup_15_objects(self):
        rt.resetMaxFile(rt.Name("noPrompt"))
        self.corona_map = rt.CoronaColor(name="QA_CoronaColor")
        self.corona_map.method = 0
        self.corona_map.color = rt.Color(120, 160, 200)
        self.corona_mtl = rt.CoronaPhysicalMtl(name="QA_CoronaPhysMtl")
        self.corona_mtl.baseTexmap = self.corona_map

        self.vray_map = rt.VRayColor(name="QA_VRayColor")
        self.vray_map.red, self.vray_map.green, self.vray_map.blue = 0.25, 0.50, 0.75
        self.vray_mtl = rt.VRayMtl(name="QA_VRayMtl")
        self.vray_mtl.texmap_diffuse = self.vray_map

        self.phys_mtl = rt.PhysicalMaterial(name="QA_PhysMtl")
        self.phys_mtl.base_color = rt.Color(80, 140, 100)

        # Create 15 real scene objects (5 per renderer material)
        for i in range(5):
            b = rt.Box(name=f"QA_CoronaBox_{i+1}", pos=rt.Point3(i * 30, -40, 0), length=15, width=15, height=15)
            b.material = self.corona_mtl
            s = rt.Sphere(name=f"QA_VRaySphere_{i+1}", pos=rt.Point3(i * 30, 0, 0), radius=9)
            s.material = self.vray_mtl
            t = rt.Teapot(name=f"QA_PhysTeapot_{i+1}", pos=rt.Point3(i * 30, 40, 0), radius=9)
            t.material = self.phys_mtl

        rt.sme.Open()
        v = rt.sme.GetView(rt.sme.activeView)
        if not v:
            rt.sme.CreateView("QA_Matrix")
            v = rt.sme.GetView(rt.sme.activeView)
        self.sme_view = v
        self.n_cc = v.CreateNode(self.corona_map, rt.Point2(0, 0))
        self.n_vc = v.CreateNode(self.vray_map, rt.Point2(250, 0))
        self.n_pm = v.CreateNode(self.phys_mtl, rt.Point2(500, 0))

        self.rec("SETUP_15_Objects_3_Renderers", len(rt.objects) == 15, {
            "object_count": len(rt.objects),
            "materials": ["CoronaPhysicalMtl+CoronaColor (5x Box)", "VRayMtl+VRayColor (5x Sphere)", "PhysicalMaterial (5x Teapot)"]
        })

    def step_ui_tabs_and_all_controls(self):
        h = get_cp_hwnd()
        if not h:
            self.rec("UI_All_Tabs_And_Scales", False, "CoolPicker did not open on VRayColor")
            return
        title = gtxt(h)

        # 1. Plane HV/HS/SV
        click_ctrl(u.GetDlgItem(h, IDC_MODE_PLANE))
        set_cs(h, 0)
        click_ctrl(u.GetDlgItem(h, IDC_RAD_R255))
        set_hex(h, "#3A82F6")
        plane = {}
        for nm, cid in [("HV", IDC_PLANE_BTN_HV), ("HS", IDC_PLANE_BTN_HS), ("SV", IDC_PLANE_BTN_SV)]:
            click_ctrl(u.GetDlgItem(h, cid))
            drag_ctrl(u.GetDlgItem(h, IDC_BIG_PICKER), 0.25, 0.35, 0.65, 0.45, steps=5)
            f = read_all(h)
            plane[nm] = {"H": f["H"], "S": f["S"], "V": f["V"]}

        # 2. Tri drag (Hue stable)
        click_ctrl(u.GetDlgItem(h, IDC_MODE_TRI))
        h0 = read_all(h)["H"]
        drag_ctrl(u.GetDlgItem(h, IDC_BIG_PICKER), 0.35, 0.45, 0.55, 0.55, steps=5)
        h1 = read_all(h)["H"]

        # 3. Mixer + Flow
        click_ctrl(u.GetDlgItem(h, IDC_MODE_MIXER))
        QtWidgets.QApplication.processEvents()
        hMix = find_desc_class(h, "CustPickerMixer")
        mix_ok = drag_ctrl(hMix, 0.2, 0.3, 0.75, 0.65, steps=6) if hMix else False
        flow_ok = drag_ctrl(find_desc(h, IDC_FLOW_RAMP), 0.2, 0.5, 0.7, 0.5, steps=4)

        # 4. Harmony (6 schemes + wheel + To History + Sync)
        click_ctrl(u.GetDlgItem(h, IDC_MODE_HARMONY))
        QtWidgets.QApplication.processEvents()
        hSch = find_desc(h, IDC_HARMONY_SCHEME)
        sch_cnt = int(u.SendMessageW(hSch, CB_GETCOUNT, 0, 0)) if hSch else 0
        for si in range(min(6, sch_cnt)):
            u.SendMessageW(hSch, CB_SETCURSEL, si, 0)
            u.SendMessageW(u.GetParent(hSch), WM_COMMAND, (CBN_SELCHANGE << 16) | IDC_HARMONY_SCHEME, hSch)
        wheel_ok = drag_ctrl(find_desc(h, IDC_HARMONY_WHEEL), 0.5, 0.2, 0.7, 0.4, steps=4)
        click_ctrl(find_desc(h, IDC_HARMONY_TO_HISTORY))
        click_ctrl(find_desc(h, IDC_HARMONY_SYNC))

        # 5. All combinations: (sRGB, Linear) x (0-255, 0-100, 0-1.0) on #4682B4
        click_ctrl(u.GetDlgItem(h, IDC_MODE_PLANE))
        set_cs(h, 0)
        set_hex(h, "#4682B4")
        combos = {}
        for cs_idx, cs_name in [(0, "sRGB"), (1, "Linear")]:
            set_cs(h, cs_idx)
            combos[cs_name] = {}
            for sc_name, sc_cid in [("0-255", IDC_RAD_R255), ("0-100", IDC_RAD_R100), ("0-1.0", IDC_RAD_R1FLOAT)]:
                click_ctrl(u.GetDlgItem(h, sc_cid))
                sf = read_all(h)
                combos[cs_name][sc_name] = {k: sf[k] for k in ["R", "G", "B", "H", "S", "V"]}
        set_cs(h, 0)
        click_ctrl(u.GetDlgItem(h, IDC_RAD_R255))

        # 6. Temp, Albedo (Hue/Sat preserved), Hue=360, Hue Anchor, RAL=2008, CMYK Linear independence
        set_hex(h, "#FF6600")
        ral_orange = read_all(h)["RAL"]
        set_hex(h, "#4682B4")
        a0 = read_all(h)
        set_ramp_pos(h, IDC_ALBEDO_RAMP, 0.30)
        a1 = read_all(h)
        alb_ok = (abs(int(a0["H"]) - int(a1["H"])) <= 1 and abs(int(a0["S"]) - int(a1["S"])) <= 2)
        set_ramp_pos(h, IDC_TEMP_RAMP, 0.15)
        tf = read_all(h)
        temp_ok = int(tf["R"]) >= int(tf["G"]) >= int(tf["B"])
        set_ramp_pos(h, IDC_HUE_RAMP, 1.0)
        hue_360 = read_all(h)["H"]
        set_hex(h, "#4682B4")
        set_hex(h, "#000000"); hb = read_all(h)["H"]
        set_hex(h, "#FFFFFF"); hw = read_all(h)["H"]
        set_hex(h, "#808080"); hg = read_all(h)["H"]
        anchor_ok = (hb == "207" and hw == "207" and hg == "207")
        set_cs(h, 1)
        set_hex(h, "#6482B4")
        c0 = read_all(h)
        set_ramp_pos(h, IDC_CYAN_RAMP, 0.80)
        c1 = read_all(h)
        cmyk_ok = (c0["M"] == c1["M"] and c0["Y"] == c1["Y"] and c0["K"] == c1["K"] and c0["C"] != c1["C"])

        ok = bool(h0 == h1 and mix_ok and flow_ok and sch_cnt == 6 and wheel_ok and ral_orange == "2008" and alb_ok and temp_ok and hue_360 == "360" and anchor_ok and cmyk_ok)
        self.rec("UI_All_Tabs_Scales_Controls", ok, {
            "title": title, "tri_hue_stable": (h0 == h1, h0, h1),
            "mixer_ok": mix_ok, "flow_ok": flow_ok, "harmony_schemes": sch_cnt,
            "ral_orange": ral_orange, "albedo_ok": alb_ok, "temp_ok": temp_ok,
            "hue_360": hue_360, "hue_anchor": (hb, hw, hg), "cmyk_linear_ok": cmyk_ok,
            "combos": combos
        })

    def step_ui_library_history_modal_modeless(self):
        h = get_cp_hwnd()
        if not h:
            self.rec("UI_Library_History_ModalModeless", False, "CoolPicker closed")
            return
        set_cs(h, 0)
        click_ctrl(u.GetDlgItem(h, IDC_RAD_R255))
        click_ctrl(u.GetDlgItem(h, IDC_MODE_LIBRARY))
        QtWidgets.QApplication.processEvents()

        # Open modal colorPickerDlg on Library tab on top of modeless Library, then close modal
        def close_modal():
            ws = [w for w in find_cp_windows() if w != h]
            if ws:
                click_ctrl(u.GetDlgItem(ws[0], IDC_MODE_LIBRARY))
                QtWidgets.QApplication.processEvents()
                close_cp(ws[0], "CANCEL")

        QtCore.QTimer.singleShot(350, close_modal)
        rt.colorPickerDlg(rt.Color(200, 60, 60), "QA Modal Library")
        QtWidgets.QApplication.processEvents()

        # Now search "3020" and double-click in STILL-OPEN modeless Library
        hSearch = find_desc(h, IDC_LIB_SEARCH_EDIT)
        hList = find_desc(h, IDC_LIB_COLOR_LIST)
        hCat = find_desc(h, IDC_LIB_CATALOG_COMBO)
        cats = int(u.SendMessageW(hCat, CB_GETCOUNT, 0, 0)) if hCat else 0
        matches = 0
        if hSearch and hList:
            he = find_edit(hSearch) or hSearch
            u.SetWindowTextW(he, "3020")
            u.SendMessageW(u.GetParent(hSearch), WM_COMMAND, (EN_CHANGE << 16) | IDC_LIB_SEARCH_EDIT, hSearch)
            QtWidgets.QApplication.processEvents()
            matches = int(u.SendMessageW(hList, LB_GETCOUNT, 0, 0))
            if matches > 0:
                u.SendMessageW(hList, LB_SETCURSEL, 0, 0)
                u.SendMessageW(u.GetParent(hList), WM_COMMAND, (LBN_DBLCLK << 16) | IDC_LIB_COLOR_LIST, hList)
                QtWidgets.QApplication.processEvents()
        f_lib = read_all(h)
        click_ctrl(u.GetDlgItem(h, IDC_HIST_SWATCH1))
        QtWidgets.QApplication.processEvents()
        f_hist = read_all(h)
        click_ctrl(u.GetDlgItem(h, IDC_MODE_PLANE))
        close_cp(h, "CANCEL")

        ok = bool(cats == 4 and matches == 1 and f_lib["HEX"] == "B81D13" and f_lib["RAL"] == "3020")
        self.rec("UI_Library_History_ModalModeless", ok, {
            "catalogs": cats, "matches_after_modal": matches,
            "after_lib_dblclk": {"HEX": f_lib["HEX"], "RAL": f_lib["RAL"]},
            "after_history_click": f_hist["HEX"]
        })

    def step_reset_and_cancel_corona_open(self):
        self._open_in_sme(self.n_cc, self.corona_map)
        QtCore.QTimer.singleShot(300, lambda: click_sme_swatch())

    def step_reset_and_cancel_corona_verify(self):
        h = get_cp_hwnd()
        if not h:
            self.rec("UI_Reset_Cancel_Revert", False, "CoolPicker did not open on CoronaColor")
            return
        set_hex(h, "#FF1122")
        click_ctrl(u.GetDlgItem(h, IDC_ORIGINAL_SWATCH))
        QtWidgets.QApplication.processEvents()
        f_rst = read_all(h)
        set_hex(h, "#11FF22")
        close_cp(h, "CANCEL")
        QtWidgets.QApplication.processEvents()
        c = [round(float(self.corona_map.color.r), 2), round(float(self.corona_map.color.g), 2), round(float(self.corona_map.color.b), 2)]
        ok = (abs(c[0] - 120.0) < 0.5 and abs(c[1] - 160.0) < 0.5 and abs(c[2] - 200.0) < 0.5)
        self.rec("UI_Reset_Cancel_Revert", ok, {"after_reset_hex": f_rst["HEX"], "corona_after_cancel": c})

    def step_set_mode(self, lbl, cm, rs):
        self._close_any()
        self.ctx[lbl] = {}
        if self.ocio_supported:
            rt.ColorPipelineMgr.Mode = rt.Name(cm)
            if rs:
                rt.ColorPipelineMgr.RenderingColorSpace = rs

    def step_apply_map(self, lbl, kind, obj):
        h = get_cp_hwnd()
        if not h:
            self.ctx[lbl][kind] = {"error": "did not open"}
            return
        click_ctrl(u.GetDlgItem(h, IDC_RAD_R1FLOAT))
        set_cs(h, 0)
        set_hex(h, "#3A82F6")
        f_srgb = read_all(h)
        set_cs(h, 1)
        f_lin = read_all(h)
        f_ocio = None
        if set_cs(h, 2):
            f_ocio = read_all(h)
        close_cp(h, "OK")
        QtWidgets.QApplication.processEvents()
        if kind == "CoronaColor":
            val = [round(obj.color.r / 255.0, 5), round(obj.color.g / 255.0, 5), round(obj.color.b / 255.0, 5)]
        elif kind == "VRayColor":
            val = [round(float(obj.red), 5), round(float(obj.green), 5), round(float(obj.blue), 5)]
        else:
            val = [round(obj.base_color.r / 255.0, 5), round(obj.base_color.g / 255.0, 5), round(obj.base_color.b / 255.0, 5)]
        self.ctx[lbl][kind] = {
            "stored_01": val,
            "ui_srgb": [f_srgb["R"], f_srgb["G"], f_srgb["B"]],
            "ui_lin": [f_lin["R"], f_lin["G"], f_lin["B"]],
            "ui_ocio": [f_ocio["R"], f_ocio["G"], f_ocio["B"]] if f_ocio else None
        }

    def step_verify_mode_parity(self, lbl):
        d = self.ctx.get(lbl, {})
        if not all(k in d and "stored_01" in d[k] for k in ("CoronaColor", "VRayColor", "PhysicalMaterial")):
            self.rec(f"PARITY_{lbl}", False, d)
            return
        c, v, p = d["CoronaColor"]["stored_01"], d["VRayColor"]["stored_01"], d["PhysicalMaterial"]["stored_01"]
        ui_lin = [float(x) for x in d["VRayColor"]["ui_lin"]]
        d_cv = max(abs(a - b) for a, b in zip(c, v))
        d_cp = max(abs(a - b) for a, b in zip(c, p))
        d_ui = max(abs(a - b) for a, b in zip(ui_lin, v))
        # In 3ds Max 2023 (pre-OCIO), VRayColor uses 8-bit ColorSwatch (step ~0.004) while CoronaColor uses AColor
        tol = 0.005 if int(self.year) <= 2023 else 0.001
        ok = (d_cv <= tol and d_cp <= tol and d_ui <= tol)
        self.rec(f"PARITY_{lbl}", ok, {
            "CoronaColor": c, "VRayColor": v, "PhysicalMtl": p,
            "UI_Linear": ui_lin, "UI_OCIO": d["VRayColor"]["ui_ocio"],
            "diff_Corona_VRay": round(d_cv, 6), "diff_Corona_Phys": round(d_cp, 6), "diff_UI_VRay": round(d_ui, 6)
        })

    def step_kelvin_parity_and_restore(self):
        if self.ocio_supported:
            rt.ColorPipelineMgr.Mode = rt.Name("Gamma")
        samples = {}
        max_err = 0.0
        for k in (2000, 3200, 5000, 6500, 10000):
            cp = parse_kelvin_table(k)
            co = sample_corona_kelvin(k)
            err = max(abs(a - b) for a, b in zip(cp, co)) if cp else 999.0
            max_err = max(max_err, err)
            samples[f"{k}K"] = {"CoolPicker": cp, "CoronaColor": co, "diff": round(err, 2)}
        self.rec("CORONA_Kelvin_Parity", max_err <= 8.0, {"max_diff_255": round(max_err, 2), "samples": samples})
        if self.ocio_supported:
            rt.ColorPipelineMgr.Mode = rt.Name(self.orig_cm)
            try:
                rt.ColorPipelineMgr.RenderingColorSpace = self.orig_rs
            except Exception:
                pass

    def _finish(self):
        self._close_any()
        gdi1, usr1 = get_gui_counts()
        passed = sum(1 for r in self.results if r["passed"])
        total = len(self.results)
        elapsed = round(time.time() - self.t0, 2)
        self.log(f"=== MATRIX QA {self.year} COMPLETE: {passed}/{total} PASSED ({total - passed} FAILED) in {elapsed}s ===")
        self.log(f"GDI: {self.gdi0} -> {gdi1} (delta={gdi1 - self.gdi0}) | USER: {self.usr0} -> {usr1} (delta={usr1 - self.usr0})")
        jp = os.path.join(SCRIPT_DIR, f"qa_matrix_{self.year}.json")
        lp = os.path.join(SCRIPT_DIR, f"qa_matrix_{self.year}.log")
        with open(jp, "w", encoding="utf-8") as f:
            json.dump({"year": self.year, "passed": passed, "total": total, "elapsed_s": elapsed,
                       "gdi_delta": gdi1 - self.gdi0, "user_delta": usr1 - self.usr0, "results": self.results}, f, indent=2)
        with open(lp, "w", encoding="utf-8") as f:
            f.write("\n".join(self.logs) + "\n")


_MATRIX_RUNNER = MultiVersionQARunner()
_MATRIX_RUNNER.start()
