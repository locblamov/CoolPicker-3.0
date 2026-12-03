# CoolPicker 3.0 for Autodesk 3ds Max (2021 – 2027)

[![3ds Max 2021](https://img.shields.io/badge/3ds%20Max-2021-blue.svg)](#installation)
[![3ds Max 2022](https://img.shields.io/badge/3ds%20Max-2022-blue.svg)](#installation)
[![3ds Max 2023](https://img.shields.io/badge/3ds%20Max-2023-blue.svg)](#installation)
[![3ds Max 2024](https://img.shields.io/badge/3ds%20Max-2024-blue.svg)](#installation)
[![3ds Max 2025](https://img.shields.io/badge/3ds%20Max-2025-blue.svg)](#installation)
[![3ds Max 2026](https://img.shields.io/badge/3ds%20Max-2026-blue.svg)](#installation)
[![3ds Max 2027](https://img.shields.io/badge/3ds%20Max-2027-blue.svg)](#installation)
[![Platform](https://img.shields.io/badge/platform-Windows%20x64-lightgrey.svg)](#)
[![Release](https://img.shields.io/badge/release-v3.0-green.svg)](CHANGELOG.md)
[![License](https://img.shields.io/badge/license-Freeware-informational.svg)](#license)

A high-precision, artist-friendly Color Picker plugin for **Autodesk 3ds Max 2021, 2022, 2023, 2024, 2025, 2026, and 2027**.

Originally created in the early 2000s, **CoolPicker** has long been valued by 3D artists for its intuitive mixing canvas, expanded channel sliders, and flexible color spaces. Modernized for recent 3ds Max SDKs by **Smiley-Mails** (v2.4), **Version 3.0** by **Kononenko Nikolay** brings a modernized modular architecture with native **OpenColorIO (OCIO) / ACEScg** and **Gamma 2.2** color management, end-to-end 32-bit float precision, built-in **RAL & Pantone** color libraries (3,869 colors), a 6-scheme **Color Harmonies** wheel, an interactive **Mixer** with continuous flow painting, collapsible accordion panels, and full 3ds Max 2021–2027 compatibility.

---

### Preview

<p align="center">
  <img src="Images/CoolPicker_v3_003.png" alt="CoolPicker 3.0 Interface (Tri-Circle Mode)" width="620">
</p>

---

## Interface Modes

| Plane | Tri-Circle | Mixer |
| :---: | :---: | :---: |
| <img src="Images/CoolPicker_v3_002.png" width="280" alt="Plane Mode"> | <img src="Images/CoolPicker_v3_003.png" width="280" alt="Tri-Circle Mode"> | <img src="Images/CoolPicker_v3_004.png" width="280" alt="Mixer Mode"> |

| Harmony | Library (RAL / Pantone) |
| :---: | :---: |
| <img src="Images/CoolPicker_v3_005.png" width="280" alt="Harmony Mode"> | <img src="Images/CoolPicker_v3_006.png" width="280" alt="Library Mode"> |

---

## What's New in Version 3.0

### Industry Color Libraries (3,869 Built-in Colors)
* **Four Full Palettes:**
  * **RAL Classic** (213 standard industrial colors)
  * **RAL Design Plus** (1,825 architectural shades)
  * **RAL Effect** (490 modern industrial coating colors)
  * **Pantone Uncoated** (1,341 graphic design colors)
* **Perceptual Nearest-Color Matching:** Real-time nearest swatch lookup powered by the CIE $\Delta E_{2000}$ color-difference formula.
* **Instant Search & Filtering:** Filter by color name or code as you type.
* **Quick Copy:** Copy color codes directly to the clipboard (`Ctrl+C`).

### Color Harmonies Wheel (6 Schemes)
* Interactive color wheel with closed geometric guides and live swatch synchronization:
  * **Complementary (2 colors)**
  * **Analogous (3 colors)**
  * **Triadic (3 colors)**
  * **Split-Complementary (3 colors)**
  * **Tetradic / Rectangle (4 colors)**
  * **Square (4 colors)**

### Redesigned Mixer with Interactive Flow
* **Dedicated Flow Slider (`CustColorRamp`):** Smooth opacity control directly on the Mixer panel with numeric spinner input.
* **Perceptual Flow Curve:** Predictable pigment buildup from subtle 1% glazing to 100% solid strokes.
* **Continuous Interpolated Painting:** Smooth mouse-drag painting (`LMB: Paint`, `RMB: Blend`, `MMB: Pick`) without legacy timer stepping.
* **Canvas Clear & Persistence:** Mixed canvas state is preserved across sessions.

### Color Management & 32-Bit Float Precision (2021–2027)
* **Native OpenColorIO (OCIO) Pipeline (3ds Max 2024–2027):** Integrated with `IColorPipelineMgr` and `ColorContext`, matching the built-in 3ds Max Scene Color Selector 1:1 in `Rec.709-sRGB`, `ACEScg`, and Linear workflows.
* **Pure Gamma 2.2 Fallback (3ds Max 2021–2023 & Gamma Scenes):** Verified 1:1 channel parity with `CoronaColor` and `VRayColor`, including direct 32-bit float `IColorSwatch::SetAColor` updates in 3ds Max 2021 without 8-bit quantization.
* **Flexible Display Scales:** Seamless switching between `0-255`, `0-100`, and `0-1.0` without slider jitter or rounding drift.
* **Channel Math & Stability:** Preserves Hue at zero saturation ($S = 0$ / gray & white), keeps `Hue = 360°` without snapping to `0°`, maintains independent CMYK sliders without GCR collapse, and isolates simultaneous Modal + Modeless picker windows.

| OCIO Color Space | Linear (`0-100`) | Rendering Space (`ACEScg`, `0-1.0`) |
| :---: | :---: | :---: |
| <img src="Images/CoolPicker_v3_009.png" width="280" alt="OCIO Color Space Selector"> | <img src="Images/CoolPicker_v3_013.png" width="280" alt="Linear 0-100 Mode"> | <img src="Images/CoolPicker_v3_014.png" width="280" alt="Rendering Space ACEScg"> |

### Ergonomic UI, History, Eyedropper & Renderer Metrics
* **Collapsible Accordion Groups:** Expand or collapse **RGB**, **HSV**, **CMYK**, and **Advanced** sections with layout persistence via `CoolPick.ini`.
* **12 Persistent History Swatches:** Right-click any slot to store the active color; hover for HEX/value tooltips.
* **Multi-Sample Eyedropper:** Choose between `Point Sample`, `3x3`, `5x5`, `11x11`, and `31x31 Average` screen sampling with safe cursor restoration on `Escape` or focus loss.
* **Corona Albedo & Kelvin Temperature:** Real-time diffuse albedo percentage and correlated color temperature readout (1,700 K – 15,000 K).

<details>
<summary><strong>More UI Details (Plane Submodes, Eyedropper Averaging, Harmony Schemes & Libraries)</strong></summary>

| Plane Submodes (9 Modes) | Eyedropper Sampling |
| :---: | :---: |
| <img src="Images/CoolPicker_v3_007.png" width="280" alt="Plane Submodes"> | <img src="Images/CoolPicker_v3_008.png" width="280" alt="Eyedropper Sampling Modes"> |

| Harmony Schemes (6 Modes) | Industry Libraries (4 Catalogs) |
| :---: | :---: |
| <img src="Images/CoolPicker_v3_011.png" width="280" alt="Harmony Schemes"> | <img src="Images/CoolPicker_v3_012.png" width="280" alt="Industry Color Libraries"> |

</details>

---

## Installation

1. Close Autodesk 3ds Max if it is running.
2. Pick the compiled plugin matching your 3ds Max version from `Build\`:
   * **3ds Max 2021:** `Build\3DSMAX_2021\CoolPick_V3.dlu`
   * **3ds Max 2022:** `Build\3DSMAX_2022\CoolPick_V3.dlu`
   * **3ds Max 2023:** `Build\3DSMAX_2023\CoolPick_V3.dlu`
   * **3ds Max 2024:** `Build\3DSMAX_2024\CoolPick_V3.dlu`
   * **3ds Max 2025:** `Build\3DSMAX_2025\CoolPick_V3.dlu`
   * **3ds Max 2026:** `Build\3DSMAX_2026\CoolPick_V3.dlu`
   * **3ds Max 2027:** `Build\3DSMAX_2027\CoolPick_V3.dlu`
3. Copy `CoolPick_V3.dlu` into your 3ds Max `plugins\` folder  
   *(e.g., `C:\Program Files\Autodesk\3ds Max 2025\plugins\`)*.
4. Launch 3ds Max and open **Customize** &rarr; **Preferences...** &rarr; **General** tab.
5. Under **Color Selector**, choose **`CoolPicker 3.0`** from the dropdown and click **OK**.

<p align="center">
  <img src="Images/CoolPicker_v3_001.png" alt="3ds Max Preferences - Selecting CoolPicker 3.0" width="520">
</p>

> **Note:** `CoolPick_V3.dlu` uses its own plugin name and ClassID, so it can safely coexist alongside older CoolPicker v2.x installations.

---

## Building from Source & Developer Workflow

### Prerequisites
* Windows 10 / 11 (64-bit)
* Visual Studio 2022 (Desktop development with C++)
* Autodesk 3ds Max SDK (2021 – 2027)

### Build Scripts
* `build_all.bat` — Compiles all 7 standalone release plugins (`Build\3DSMAX_2021\CoolPick_V3.dlu` through `Build\3DSMAX_2027\CoolPick_V3.dlu`).
* `build_2021_2025.bat` / `build_core.bat` / `build_proxy.bat` — Builds the hot-reloadable development proxy and core DLLs (`Build\CoolPickerProxy\CoolPick_Proxy_2021.dlu`, `CoolPick_Core_2021.dll`, `CoolPick_Proxy_2025.dlu`, `CoolPick_Core_2025.dll`).

### Hot-Reloading (For Developers)
1. Copy `Build\CoolPickerProxy\CoolPick_Proxy_2025.dlu` and `CoolPick_Proxy_2025.ini` (or the `_2021` equivalents) into your 3ds Max `plugins\` folder and point the `.ini` path to your local `CoolPick_Core_*.dll`.
2. Edit the C++ sources and run `build_core.bat`.
3. Reopen the color picker in 3ds Max — the proxy shadow-copies and loads the updated core DLL without restarting 3ds Max.

### Unit Tests & Static Audit
* Run `Tests\run_unit_tests.bat` to execute the 39 standalone C++ math and invariant tests (`Tests\test_color_math.cpp`).
* Run `python Scripts\audit_codebase.py` to verify header hygiene, static state safety, and build script consistency.

---

## Version History & Credits

| Version | Author | Contribution |
| :--- | :--- | :--- |
| **v1.0** (2001) | **Daniel Rind** (`daniel.rind@chello.at`) | Initial creation and core algorithms. |
| **v2.04** (2005) | **Chris Johnson** (`info@idigitalhouse.com`) | Major feature expansion, UI improvements, and 3ds Max updates. |
| **v2.3** (2010) | **David Baker** (`dave@maxplugins.de`) | 64-bit architecture port, bug fixes, Slate Material Editor support. |
| **v2.4** (2024) | **Smiley-Mails** ([GitHub](https://github.com/Smiley-Mails/CoolPicker)) | Modernization for 3ds Max 2024–2025 SDKs, Color Management foundation, Hot-reload Proxy architecture. |
| **v3.0** (2026) | **Kononenko Nikolay** (`212678@gmail.com`) | Modular v3 architecture, 3ds Max 2021–2027 support, native OCIO/ACEScg & 32-bit float pipeline, RAL (Classic, Design Plus, Effect) & Pantone libraries with $\Delta E_{2000}$ matching, 6-scheme Harmonies wheel, Mixer Flow painting, Accordion UI, 12 History swatches, Corona Albedo & Kelvin readout, unit tests & stability overhaul. |

See [HELP.pdf](HELP.pdf) (or [HELP.md](HELP.md)) for the full illustrated UI reference and [CHANGELOG.md](CHANGELOG.md) for the release history.

---

## License

CoolPicker is distributed as **freeware** for personal and commercial use in Autodesk 3ds Max. All original copyrights belong to their respective authors.
