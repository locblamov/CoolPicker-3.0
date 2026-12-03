# Changelog

All notable changes to this project will be documented in this file.

## [3.0.226] - 2026-12-03
### Added
- **Full 3ds Max 2027 SDK Support (`MAX_RELEASE >= 29000`):** Implemented `CoolPicker3ModelessWrapper2027`, `LaunchModal2027`, `LaunchModeless2027`, and `CoolPickerWindow::LaunchModalAColor` (preserving float RGB values and the original alpha channel).
- **Native OpenColorIO (OCIO) Pipeline (3ds Max 2024–2027):** Integrated `IColorPipelineMgr` (`GetDefaultViewingPipeline(kCOLOR_PICKER, inverse)`) in `ColorSpaceUtil.h`, synchronized with `ChannelSlidersPanel` and `MaxColPickAdapter`, with a pure Gamma 2.2 fallback for Gamma scenes and 3ds Max 2021–2023.
- **`ColorContext` Propagation (3ds Max 2024–2027):** Correctly bypasses Gamma/OCIO transforms for `COLOR_SPACE_CONTEXT_DATA` and `COLOR_SPACE_CONTEXT_SRGB`.
- **Standalone C++ Unit Tests (`Tests/test_color_math.cpp`):** Added 39 automated checks covering core invariants (`KelvinTable`, Gamma 2.2, Albedo Hue/Sat, `Hue = 360°`, Hue Anchor, exact float `ResetToOriginal`, CMYK channel independence, HEX round-trip).
- **Live Multi-Version Verification:** Verified standalone `CoolPick_V3.dlu` live across 3ds Max 2021, 2023, 2025, and 2027 (OCIO `Rec.709-sRGB` and `ACEScg` matching `Scene Color Selector` 1:1; Gamma 2.2 matching `Corona Color Picker` across all 12 channels).

### Fixed
- **Modal + Modeless Isolation:** Added RAII guards `ScopedCustomControlsState` and `ScopedTabModalGuard` (`PushLibraryModalState` / `PushHarmonyModalState`) in `LaunchModal` / `LaunchModalAColor`, preventing a modal picker from corrupting an open modeless picker (including active `Library` and `Harmony` tabs).
- **Canvas Click Routing (`CanvasSubclassProc`):** Removed the shared static `s_activeCanvasView` pointer and routed mouse events via the owning `CoolPickerWindow*` stored in `DWLP_USER` / `GWLP_USERDATA`, fixing unresponsive canvas clicks when multiple picker instances are active.
- **Accordion Header Font & Shutdown Cleanup:** Added safe font fallback in `TitleLabelSubclassProc` and fixed resource teardown order in `DLL_PROCESS_DETACH`.
- **Hot-Reload Safety in `CoolPickerProxy`:** Added live wrapper tracking (`s_liveProxyWrappers`) and `DetachAllLiveWrappers()` prior to `FreeLibrary`.
- **`InstallNewCB` & Notification Stability:** Reset previous callbacks before switching `m_hSwatchWnd`, rejected ambiguous swatch lookups (`count > 1`), cleaned up system notifications in `CleanupAllNotifications()`, and added an echo filter for `ModifyColor(AColor)` in 3ds Max 2021.
- **Code Review Fixes:** Removed raw `new MCHAR[]` without `CB_ERR` checks in `IPickerMixer.cpp`, fixed `1°` Hue rounding drift and 8-bit quantization in `ColorSpaceUtil.h`, and moved `static HBRUSH` ownership from `initialize_coolpick_windows.h` into `DllEntry.cpp`.

### Changed
- **Standalone Plugin Rename (`CoolPick_V3.dlu`):** Renamed release binaries across all 7 versions (3ds Max 2021–2027) to `CoolPick_V3.dlu` (registered as `CoolPicker 3.0`) for clean side-by-side coexistence with CoolPicker v2.x.
- **Adaptive Color Space Label:** Displays `sRGB` in OCIO-managed scenes and `sRGB (Gamma 2.2)` in legacy Gamma scenes.
- **Single Source of Truth in Color Math:** Consolidated `RgbFloatToHsv`, `RgbFloatToCmyk`, `HsvToAColor`, `CmykNormToAColor`, and `ComputeLinearLuminance` into `CoolPicker3::Math`.
- **Modularized `MaxColPickAdapter`:** Extracted `MaxBridge/HostColorCache.{h,cpp}` and `MaxBridge/HostSwatchLookup.{h,cpp}`; moved `KelvinTable` data into `KelvinTable.cpp`.

## [3.0.225] - 2026-11-18
### Fixed
- **Eliminated 3ds Max 2021 Precision Loss for `VRayColor` and `CoronaColor`:**
  - **Root Cause:** In 3ds Max 2021 (SDK 23), legacy `IColorSwatch` controls call `CreateColorPicker(DWORD, ...)` and only override `HSVCallback::ColorChanged(DWORD, BOOL)`, leaving the `AColor` overload as a no-op stub. As a result, float values like `0.46513` were quantized to 8-bit byte `119` (`119 / 255 = 0.467`), whereas 3ds Max 2025+ passes 32-bit `AColor` directly.
  - **Solution:**
    1. Added `FindColorSwatchInHierarchy` in `MaxColPickAdapter` to bind directly to the owning `IColorSwatch` handle (`m_hSwatchWnd`).
    2. In `DispatchColorChanged`, invoked `sw->SetAColor(workACol, TRUE)` after the standard callback so `ParamBlock2` nodes (`VRayColor`, `CoronaColor`) receive exact 32-bit float values (`0.465 -> 0.465`, `0.027 -> 0.027`, `0.038 -> 0.038`) without 8-bit quantization.
    3. Preserved `m_isAColor = true` in material/map contexts even when 3ds Max 2021 initializes via `DWORD`, preventing precision loss on OK or Cancel.

## [3.0.224] - 2026-11-18
### Fixed
- **Eliminated 0.001 Discrepancy Between CoolPicker and `VRayColor` in Linear Mode:**
  - **Root Cause:** `MaxColPickAdapter::OnColorChanged` previously read `state.GetSrgb()` (8-bit `COLORREF` stepped by `1/255`), causing a `0.001` mismatch after Gamma 2.2 conversion compared to the continuous 32-bit float UI sliders.
  - **Solution:** Added `WorkingToDisplayExactAColor(const AColor&)` and `DisplayToWorkingAColor(const AColor&)` so float-based color slots read directly from `state.GetAColor()` in full IEEE 754 float precision.
- **Separated Harmony Schemes (`Tetradic / Rectangle` vs. `Square`) & Closed Wheel Polygons:**
  - Split the combined 4-color harmony entry into two distinct schemes:
    1. `Tetradic / Rectangle (4 colors)` (`0°, 60°, 180°, 240°`).
    2. `Square (4 colors)` (`0°, 90°, 180°, 270°`).
  - Updated `PaintHarmonyWheel` to draw closed geometric perimeters (`0 -> 1 -> 2 -> 3 -> 0`) for `Triadic`, `Tetradic`, and `Square` schemes instead of radial spokes.
  - Extended `PickerSettingsStore` schema bounds to persist `HARMONY_SQUARE`.

## [3.0.223] - 2026-11-17
### Fixed
- **Full CMYK Slider Independence in Linear Mode:**
  - Removed unconditional `ColorSpace::RgbFloatToCmyk` GCR re-projection in `UpdateRamps`, which previously zeroed out one CMY channel and boosted Black whenever any CMYK slider moved.
  - Unified `ApplyCmykChannelNorm`, `UpdateRamps`, `BuildRampPixels`, `OnColorChanged`, and `InitSpinners` on a single active CMYK cache (`m_activeCNorm`, `m_activeMNorm`, `m_activeYNorm`, `m_activeKNorm`), allowing full `0–100%` travel on each channel while keeping the other 3 channels stationary.
- **Verified End-to-End `CoronaColor` (sRGB) and `VRayColor` (Linear) Parity:**
  - Confirmed exact value matching across `0–255`, `0–100`, and `0–1.0` scales in sRGB (Gamma 2.2), Linear (Gamma 1.0), and OCIO modes.

## [3.0.222] - 2026-11-17
### Fixed
- **Restored Real-Time Slider Ramp Gradient Updates While Dragging:**
  - Re-enabled synchronous ramp bitmap regeneration during drag after profiling confirmed all ramp rebuilds complete in `< 0.1 ms` (~300 FPS).
- **Eliminated Tri-Mode Drag Jitter (`HandleTriDrag`):**
  - Added an adaptive subpixel smoothing filter (`m_triSmoothX`, `m_triSmoothY`) to suppress integer mouse-grid staircase oscillation in the non-linear triangle coordinates (`vNorm`, `sNorm`) during slow diagonal drags while preserving zero-latency direct response on fast movement.
- **Eliminated CMYK Feedback Loop & Jitter (Especially on Black `K`):**
  - Introduced active CMYK state buffering (`m_hasActiveCmyk`) to avoid repeated `1 / (1 - K)` division and Gamma 2.2 round-trip noise when dragging `K`.
- **Fixed `Hue = 360°` Resetting to `0°`:**
  - Clamped `hDeg` at `360.0f` instead of wrapping to `0.0f` in `ChannelSlidersPanel.cpp` and `ColorState.cpp`.

## [3.0.221] - 2026-11-17
### Fixed
- **Eliminated Saturation & Value Slider Jitter in Tri Mode:**
  - Computed Linear-mode `Saturation` and `Value` strictly from the linear `(fR, fG, fB)` vector via `ColorSpace::RgbFloatToHsv`, resolving conflicts between display Value and linear Value.
  - Removed discrete corner-snapping thresholds (`redge - 2.0f`, `u >= 0.995f`) in `HandleTriDrag` for smooth continuous coordinate transitions near triangle vertices.
  - Prevented the Hue slider from snapping from `360°` back to `0°` at the right edge.

## [3.0.220] - 2026-11-17
### Fixed
- **Continuous Float Pipeline for Plane & Tri Dragging:**
  - Switched `HsvToAColor` in `Math/ColorMath.cpp` to `HsvToFloatRgb`, removing hidden 8-bit quantization steps (`1/255`).
  - Updated `IColRamp::Draw` thumb rendering to use normalized float position (`fPos` in `0.0..1.0`) instead of integer `pPos` (`0..255`).
- **Resolved Linear-Mode CMYK / HSV Feedback Interference:**
  - Unified RGB, HSV, and CMYK calculations in Linear mode onto a single continuous linear `(fR, fG, fB)` vector instead of mixing display-space sRGB CMYK values with linear ramps.
- **Improved Hue Anchor Precision on White/Gray:**
  - Added a `Delta > 0.002` chroma threshold to prevent floating-point noise during Gamma `1 / 2.2` conversion from corrupting Hue at `S = 0`.

## [3.0.219] - 2026-11-17
### Fixed
- **Eliminated Double-Notification Oscillations in Linear / HSV / CMYK:**
  - Added atomic `ColorState::SetAColorExact` to update master state directly from 32-bit float without intermediate `COLORREF` truncation.
  - Removed redundant double `SetRgbChannels` calls in `ApplyHsvChannelNorm`, `ApplyCmykChannelNorm`, and `ApplyRgbChannelNorm`.
  - Updated `ColorState::SyncAllFromRgb` to derive HSV from continuous float `m_aColor`.
- **Extended `IDC_HUE_SPIN` Range to `[0, 360]`:**
  - Expanded spinner upper bound from `359` to `360` and normalized Hue ramp positioning to `slH / 360.0f`.

## [3.0.218] - 2026-11-17
### Fixed
- **Reduced Slider Jitter During Plane & Tri Interaction:**
  - Moved `HsvToAColor` and `ColorMath::HsvToFloatRgb` to a continuous 32-bit float pipeline and added `DisplayToSliderRgbFloat(const AColor&, ...)`.
  - Added `ColorChangeSource::CanvasPlane` and `CanvasHarmony` tracking so continuous canvas coordinates are not overwritten by 8-bit `COLORREF` readbacks.
- **Hue Anchor on White / Gray (`S = 0`):**
  - Preserved `m_hNorm` when `R = G = B` (`S = 0`) and removed early exit on pure white in Linear mode so the Hue slider and wheel rotate freely without jumping to `186°` when Saturation increases.
- **Independent CMYK Channel Editing:**
  - Removed destructive `Math::RgbToCmyk` re-projection in `ApplyCmykChannelNorm` so moving Magenta or Black preserves Cyan and Yellow values smoothly.

## [3.0.216] - 2026-11-17
### Fixed
- **1:1 `VRayColor` Parity (Linear Float, `0–1.0`):**
  - Updated `ChannelSlidersPanel::InitSpinners` and `SyncControlsToState` to display direct linear float RGB values via `DisplayToSliderRgbFloat` instead of gamma-encoded display values.
  - Implemented an end-to-end float input pipeline (`ApplyRgbChannelNorm`) without 8-bit quantization or double-gamma application, and synchronized Linear CMYK channels via `SliderRgbToDisplay`.

## [3.0.215] - 2026-11-16
### Fixed
- **1:1 `CoronaColor` Parity (sRGB 8-bit):**
  - Switched legacy Gamma conversion in `Math/ColorSpaceUtil.h` from piecewise IEC 61966-2-1 sRGB to pure Gamma 2.2 (`DisplayToLinearGamma22` / `LinearToDisplayGamma22`), eliminating progressive mid-tone/dark-tone drift against Corona Renderer.
- **Hot-Reloading in `CoolPickerProxy`:**
  - Added automatic `LastWriteTime` polling on `CoolPick_Core_*.dll` with shadow-copying to `%TEMP%` so developers can recompile without locking files or restarting 3ds Max.
