#pragma once
#ifndef COOLPICKER_COLOR_EVENTS_H
#define COOLPICKER_COLOR_EVENTS_H

namespace CoolPicker3 {
namespace Model {

class ColorState;

enum class ColorChangeSource {
    ExternalMax,    // Color changed by 3ds Max (ModifyColor, viewport click, etc.)
    CanvasPlane,    // Dragging inside 2D plane
    CanvasTri,      // Dragging inside HSV triangle/wheel
    CanvasHarmony,  // Clicking or dragging harmony wheel/swatch
    CanvasMixer,    // Sampling from mixer canvas
    SliderRgb,      // R, G, B slider or spinner
    SliderHsv,      // H, S, V slider or spinner
    SliderCmyk,     // C, M, Y, K slider or spinner
    SliderTemp,     // Kelvin slider
    SliderAlbedo,   // Albedo slider or spinner
    HexInput,       // Typed into Hex edit box
    RalSelection,   // Clicked on RAL catalog list
    SwatchHistory,  // Clicked on recent color swatch
    ResetOriginal,  // Clicked on original color swatch to reset
    MixRamp         // Dragging transition gradient between Original and Current
};

enum class ColorRangeMode {
    Range255 = 255,     // 0..255 integer
    Range100 = 100,     // 0..100 percentage
    RangeFloat = 1      // 0.00..1.00 float
};

enum class CanvasMode {
    Plane = 0,
    TriCircle = 1,
    Mixer = 2,
    Harmony = 3,
    Library = 4
};

enum class PlaneSubmode {
    HV = 0,
    HS = 1,
    VS = 2,
    RG = 3,
    GB = 4,
    RB = 5,
    CM = 6,
    MY = 7,
    CY = 8,
    LI = 9,
    IQ = 10,
    LQ = 11
};

class IColorObserver {
public:
    virtual ~IColorObserver() = default;
    virtual void OnColorChanged(const ColorState& state, ColorChangeSource source) = 0;
    virtual void OnModeChanged(const ColorState& state) = 0;
    virtual void OnRangeChanged(const ColorState& state) = 0;
};

} // namespace Model
} // namespace CoolPicker3

#endif // COOLPICKER_COLOR_EVENTS_H
