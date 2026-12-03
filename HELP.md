# CoolPicker 3.0 — User Guide & UI Reference

This guide documents every interface element, mode, slider, color management option, and shortcut in **CoolPicker 3.0** for Autodesk 3ds Max (2021–2027).

## Table of Contents
1. [Enabling CoolPicker 3.0 in 3ds Max](#1-enabling-coolpicker-30-in-3ds-max)
2. [Interface Overview](#2-interface-overview)
3. [Picker Modes (Left Workspace)](#3-picker-modes-left-workspace)
   - [Plane](#31-plane-mode)
   - [Tri (Tri-Circle)](#32-tri-tri-circle-mode)
   - [Mixer](#33-mixer-mode)
   - [Harmony](#34-harmony-mode)
   - [Library (RAL & Pantone)](#35-library-mode-ral--pantone)
4. [Channel Sliders & Accordion Groups (Right Panel)](#4-channel-sliders--accordion-groups-right-panel)
5. [History Swatches & Comparison Bar](#5-history-swatches--comparison-bar)
6. [Bottom Action Bar & Color Management](#6-bottom-action-bar--color-management)
7. [Mouse & Keyboard Shortcuts](#7-mouse--keyboard-shortcuts)

---

## 1. Enabling CoolPicker 3.0 in 3ds Max

After copying `CoolPick_V3.dlu` (from `Build\3DSMAX_202X\`) into your 3ds Max `plugins\` folder:
1. Open **Customize &rarr; Preferences... &rarr; General**.
2. In the **Color Selector** dropdown, choose **`CoolPicker 3.0`** and click **OK**.

<p align="center">
  <img src="Images/CoolPicker_v3_001.png" alt="Selecting CoolPicker 3.0 in 3ds Max Preferences" width="520">
</p>

---

## 2. Interface Overview

<p align="center">
  <img src="Images/CoolPicker_v3_003.png" alt="CoolPicker 3.0 Interface Overview" width="600">
</p>

The CoolPicker 3.0 window is divided into four areas:
* **Top-Left Mode Tabs & Workspace:** Switch between **Plane**, **Tri**, **Mixer**, **Harmony**, and **Library**.
* **Right Panel:** Value scale selector (`0-255`, `0-100`, `0-1.0`) and four collapsible accordion groups (**RGB**, **HSV**, **CMYK**, **Advanced**).
* **Lower Strip:** **12 Persistent History Swatches** on the left, and the **Original &rarr; Blend &rarr; Current** comparison bar on the right.
* **Bottom Action Bar:** `About`, Eyedropper tool + sampling radius, Color Space selector, and `Reset` / `OK` / `Cancel` buttons.

---

## 3. Picker Modes (Left Workspace)

### 3.1 Plane Mode

| Plane Workspace (`HV - Hue vs. Value`) | All 9 Plane Submodes |
| :---: | :---: |
| <img src="Images/CoolPicker_v3_002.png" width="380" alt="Plane Mode"> | <img src="Images/CoolPicker_v3_007.png" width="260" alt="Plane Submodes Dropdown"> |

* **2D Color Plane:** Click or drag the circular marker to adjust two color channels simultaneously. The third channel is controlled via the right-hand sliders.
* **Quick Preset Buttons (`HS`, `HV`, `SV`):** One-click shortcuts for the three most common HSV planes:
  * **`HS`** — Hue vs. Saturation
  * **`HV`** — Hue vs. Value
  * **`SV`** — Saturation vs. Value
* **Plane Submode Dropdown:** Switches between all 9 supported 2D projections:
  * HSV planes: `HV`, `HS`, `SV`
  * RGB planes: `RG`, `GB`, `RB`
  * CMY planes: `CM`, `MY`, `CY`

---

### 3.2 Tri (Tri-Circle) Mode

<p align="center">
  <img src="Images/CoolPicker_v3_003.png" alt="Tri-Circle Mode" width="540">
</p>

* **Outer Hue Ring:** Click or drag anywhere along the 360° ring to choose the base Hue. The inner triangle automatically updates to display shades of that Hue.
* **Inner Saturation / Value Triangle:** Drag the inner marker toward the pure-color tip for maximum Saturation/Value, toward the top-left white corner for lighter tints, or toward the bottom-left black corner for darker shades.
* **Subpixel Smoothing:** Slow diagonal drags use adaptive subpixel smoothing to eliminate mouse-grid jitter while keeping fast drags instantaneous.

---

### 3.3 Mixer Mode

| Interactive Mixing Canvas | Clear Canvas Confirmation |
| :---: | :---: |
| <img src="Images/CoolPicker_v3_004.png" width="400" alt="Mixer Mode"> | <img src="Images/CoolPicker_v3_010.png" width="260" alt="Clear Mixer Canvas Dialog"> |

* **Mixing Canvas:** A persistent digital paint palette where you can mix colors naturally just like on a physical palette. Your mixed canvas is automatically saved across sessions.
  * **`LMB` (Left Mouse Button — Paint):** Paints continuous interpolated strokes using the currently active color at the chosen `Flow` opacity.
  * **`RMB` (Right Mouse Button — Blend):** Softly smudges and blends existing pigments on the canvas.
  * **`MMB` (Middle Mouse Button — Pick):** Samples the color directly under the cursor on the canvas and sets it as the active color.
* **`Flow` Slider & Spinner (`0–100`):** Controls pigment opacity per stroke using a perceptual response curve (from subtle 1% glazing to 100% solid coverage).
* **Clear Canvas Button (bucket icon next to `Flow`):** Resets the mixing canvas back to neutral gray after a confirmation prompt.

---

### 3.4 Harmony Mode

| Harmony Wheel (`Square`) | 6 Harmony Schemes |
| :---: | :---: |
| <img src="Images/CoolPicker_v3_005.png" width="380" alt="Harmony Mode"> | <img src="Images/CoolPicker_v3_011.png" width="260" alt="Harmony Schemes Dropdown"> |

* **Interactive Harmony Wheel:** Displays the base color (double-ring handle) and its harmonic companions connected by closed geometric guides. Dragging the handles rotates the scheme in real time.
* **Scheme Dropdown:** Choose from 6 color theory harmonies:
  * **Complementary (2 colors):** Opposite hues (`0°`, `180°`).
  * **Analogous (3 colors):** Adjacent harmonious hues.
  * **Triadic (3 colors):** Three evenly spaced hues (`0°`, `120°`, `240°`).
  * **Split-Complementary (3 colors):** Base hue plus two colors adjacent to its complement.
  * **Tetradic / Rectangle (4 colors):** Two complementary pairs forming a rectangle (`0°`, `60°`, `180°`, `240°`).
  * **Square (4 colors):** Four evenly spaced hues at right angles (`0°`, `90°`, `180°`, `270°`).
* **`Use Current` Button:** Re-anchors the harmony wheel around the currently active color.
* **Harmony Swatch Row (`#HEX`):** Displays each generated color with its HEX code. Click any swatch to immediately load it as the active color.
* **`Save to History` Button:** Saves all colors from the current harmony palette into the 12-slot History bar below.

---

### 3.5 Library Mode (RAL & Pantone)

| Color Library Browser | 4 Built-in Catalogs |
| :---: | :---: |
| <img src="Images/CoolPicker_v3_006.png" width="380" alt="Library Mode"> | <img src="Images/CoolPicker_v3_012.png" width="260" alt="Library Catalogs Dropdown"> |

* **Catalog Dropdown:** Switch between 4 built-in industry standards (3,869 colors total):
  * **RAL Classic** (213 colors)
  * **RAL Design Plus** (1,825 colors)
  * **RAL Effect** (490 colors)
  * **Pantone Uncoated** (1,341 colors)
* **`Search code or name...` Input:** Real-time filter by code (e.g., `4003`, `7016`, `186`) or English color name (e.g., `violet`, `ochre`, `grey`).
* **Color List:** Displays each entry's preview swatch, official code, name, and HEX value. Click any item to apply it immediately. Press **`Ctrl+C`** to copy the selected entry.
* **`Nearest: <Code> (dE: <value>)` Indicator:** Continuously computes the perceptually closest match to your current color in the active catalog using the **CIE $\Delta E_{2000}$** metric.
* **`Nearest` Button:** Scrolls directly to and selects the closest matching catalog swatch.

---

## 4. Channel Sliders & Accordion Groups (Right Panel)

### 4.1 Value Scale (`Values:`)
* **`0-255`:** Classic 8-bit integer display range (useful for web, Photoshop, and Corona sRGB workflows).
* **`0-100`:** Percentage display range.
* **`0-1.0`:** Normalized 32-bit floating-point range (matches `VRayColor`, `CoronaColor`, and OCIO/ACEScg linear workflows).

> Switching display scales never quantizes the underlying color — CoolPicker 3.0 maintains full 32-bit float precision internally.

### 4.2 Collapsible Accordion Headers
Click any amber section header (**`▼ RGB`**, **`▼ HSV`**, **`▼ CMYK`**, **`▼ Advanced`**) to collapse or expand that group. Your layout preference is saved automatically to `CoolPick.ini`.

### 4.3 `RGB` Group
* **`Red`, `Green`, `Blue`:** Live gradient ramps and numeric spinners operating in the selected Color Space (`sRGB`, `Linear`, or `Rendering space`) and Value Scale.

### 4.4 `HSV` Group
* **`Hue` (`0–360°`):** Full 360-degree hue control. Preserves `360°` without snapping back to `0°`, and retains your chosen Hue even on pure white or gray (`Saturation = 0` Hue Anchor).
* **`Saturation` & `Value`:** Continuous float ramps and spinners synchronized with the active color space.

### 4.5 `CMYK` Group
* **`Cyan`, `Magenta`, `Yellow`, `Black`:** Independent subtractive channel sliders with full `0–100%` travel. Moving one channel (including Black `K`) will not zero out or shift the other three channels.

### 4.6 `Advanced` Group
* **`Temp` (Kelvin Temperature):** Correlated color temperature slider and spinner (`1,700 K` warm candlelight to `15,000 K` deep blue sky) for physically plausible lighting and tinting.
* **`Albedo` (Corona Diffuse Albedo):** Real-time diffuse albedo readout and slider (`0.000`–`1.000`) to keep architectural and PBR material reflectance within physically realistic limits (typically `≤ 0.80` for white plaster/paint).
* **`HEX` + `Copy`:** Displays and accepts 6-digit hexadecimal color codes (e.g., `BC509E`). Click **`Copy`** to copy the HEX string to the clipboard.
* **`RAL` Dropdown + `Copy`:** Shows the nearest **RAL Classic** code in real time, lets you pick any RAL Classic shade directly from the compact dropdown without leaving your current tab, and copies the code via **`Copy`**.

---

## 5. History Swatches & Comparison Bar

Located just above the bottom action bar:

* **12 Persistent History Swatches (Left):**
  * **Left-Click:** Loads the stored color into the picker.
  * **Right-Click:** Saves the currently active color into that specific slot.
  * **Hover:** Displays a tooltip with the swatch's HEX and channel values.
  * All 12 slots persist across 3ds Max sessions.
* **Original &rarr; Blend &rarr; Current Bar (Right):**
  * **Left Swatch (Original):** Shows the color as it was when the picker opened.
  * **Center Blend Strip:** An interactive gradient transitioning from the Original color to the Current color. Dragging along this strip lets you smoothly dial in any intermediate mix between the old and new colors.
  * **Right Swatch (Current):** Shows the live active color being sent to 3ds Max.

---

## 6. Bottom Action Bar & Color Management

### 6.1 `About` Button
Opens the About dialog displaying the CoolPicker 3.0 build number, version history, and author credits.

### 6.2 Eyedropper & Sampling Mode

<p align="center">
  <img src="Images/CoolPicker_v3_008.png" alt="Eyedropper Sampling Modes" width="320">
</p>

* **Eyedropper Button (pipette icon):** Activates global screen color picking anywhere across all monitors. Press **`Escape`** (or switch focus) at any time to cancel and safely restore the system cursor.
* **Sampling Dropdown:** Controls the pixel averaging kernel used by the eyedropper:
  * **`Point Sample`** — Exact single pixel under the cursor.
  * **`3x3 Average`** — Averages a 3×3 pixel area.
  * **`5x5 Average`** — Averages a 5×5 pixel area.
  * **`11x11 Average`** — Smooths textured surfaces and photos.
  * **`31x31 Average`** — Broad area color averaging.

### 6.3 Color Space Selector

| OCIO Color Space Menu | Linear (`0-100`) | Rendering Space (`ACEScg`, `0-1.0`) |
| :---: | :---: | :---: |
| <img src="Images/CoolPicker_v3_009.png" width="240" alt="Color Space Dropdown"> | <img src="Images/CoolPicker_v3_013.png" width="240" alt="Linear Mode 0-100"> | <img src="Images/CoolPicker_v3_014.png" width="240" alt="ACEScg Rendering Space 0-1.0"> |

Controls how channel slider values are interpreted and displayed relative to the 3ds Max scene:
* **`sRGB`** *(shown as **`sRGB (Gamma 2.2)`** in legacy Gamma scenes and 3ds Max 2021–2023)*: Display-referred color values matching Corona Color Picker and standard sRGB workflows.
* **`Linear`**: Scene-linear RGB values (Gamma 1.0) matching `VRayColor` and linear shader inputs.
* **`Rendering space (...)`** *(3ds Max 2024–2027 OCIO scenes)*: Uses the active OpenColorIO viewing pipeline via `IColorPipelineMgr` (e.g., `scene-linear Rec.709-sRGB` or `ACEScg`), matching the built-in 3ds Max Scene Color Selector 1:1.

### 6.4 `Reset`, `OK`, and `Cancel`
* **`Reset`:** Restores the exact original 32-bit float color from when the picker was opened (without closing the dialog).
* **`OK`:** Applies the current color and closes the picker.
* **`Cancel`:** Reverts to the original color and closes the picker.

---

## 7. Mouse & Keyboard Shortcuts

| Context | Action | Result |
| :--- | :--- | :--- |
| **Mixer Canvas** | `LMB` Drag | Paint with current color (`Flow` opacity) |
| **Mixer Canvas** | `RMB` Drag | Blend / smudge colors on canvas |
| **Mixer Canvas** | `MMB` Click / Drag | Pick color from canvas |
| **History Swatches** | `LMB` Click | Load saved color |
| **History Swatches** | `RMB` Click | Save current color to clicked slot |
| **Accordion Headers** | `LMB` Click | Collapse / expand RGB, HSV, CMYK, or Advanced group |
| **Library List** | `Ctrl + C` | Copy selected RAL / Pantone color to clipboard |
| **Eyedropper** | `Esc` | Cancel screen picking and restore cursor |
