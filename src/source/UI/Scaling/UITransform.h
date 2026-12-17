#pragma once

namespace UI::Scaling
{
    inline constexpr int DockLogicalBottom = 432;
    // Shared ceiling for "general" (non-HUD-band, non-dock) uniform auto-fit -- PanelTransform's
    // own cap, and RmlUiRuntime.cpp's dp-ratio auto-fit reuses the same number (single source of
    // truth) for every RmlUi document's `dp` unit (i.e. every migrated panel's own text size).
    // Raising this does NOT fix an RmlUi dialog's text looking small: at a *reported* 1024x768
    // the raw fit is only 1.6, well under where this cap ever saturates, so the ceiling never
    // enters the computation. A dialog's text looking small relative to its own theme's sibling
    // windows at a shared resolution is a per-document `font-size` choice, not a global ceiling
    // problem -- don't reach for this constant again without a specific higher-resolution report
    // to test against.
    inline constexpr float MaximumPanelScale = 2.0f;

    struct Transform
    {
        float scaleX;
        float scaleY;
        float offsetX;
        float offsetY;
        float typographyScale;
    };

    struct Viewport
    {
        int x;
        int y;
        int width;
        int height;
    };

    struct Position
    {
        float x;
        float y;
    };

    enum class FontRole
    {
        Normal,
        Bold,
        Big,
        Fixed,
    };

    class ScopedActiveTransform
    {
    public:
        explicit ScopedActiveTransform(const Transform& transform, bool transformMouse = false);
        ~ScopedActiveTransform();
        ScopedActiveTransform(const ScopedActiveTransform&) = delete;
        ScopedActiveTransform& operator=(const ScopedActiveTransform&) = delete;

    private:
        Transform m_previousTransform;
        int m_previousMouseX;
        int m_previousMouseY;
        bool m_restoreMouse;
    };

    // Window pixels at the UI's typography scale: native code that works in pixels runs under it, so
    // its RenderItem3D() rectangles are window pixels and MeasureText() reports window pixels at
    // the native text size.
    class ScopedWindowPixels
    {
    public:
        ScopedWindowPixels(int windowWidth, int windowHeight);

    private:
        ScopedActiveTransform m_scope;
    };

    // The original's screen stretched over the window: native code that draws over the world (name
    // labels, character balloons, the notice band) runs under it.
    class ScopedScreenStretch
    {
    public:
        ScopedScreenStretch(int windowWidth, int windowHeight);

    private:
        ScopedActiveTransform m_scope;
    };

    // Units of the UI scale anchored at the pointer: a sprite drawn at the pointer's logical point
    // (MouseX, MouseY) lands on the real pointer at one scale for both axes, as the cursor draws.
    class ScopedPointerUnits
    {
    public:
        ScopedPointerUnits(int windowWidth, int windowHeight, float pointerX, float pointerY, int logicalX,
                           int logicalY);

    private:
        ScopedActiveTransform m_scope;
    };
    // The scale ScopedPointerUnits draws at.
    float PointerScale(int windowWidth, int windowHeight);

    Transform WindowPixelTransform(int windowWidth, int windowHeight);
    // Uniform units of the UI scale, from the window's top-left: the windows' measuring space
    // (CManager), so MeasureText() reports a panel's reference px wherever the panel stands at the
    // UI scale.
    Transform TypographyUnitsTransform(int windowWidth, int windowHeight);
    Transform ScreenOverlayTransform(int windowWidth, int windowHeight);
    Viewport FullReferenceViewport();
    Transform LegacyUiTransform(int windowWidth, int windowHeight);
    Transform PanelTransform(int windowWidth, int windowHeight);
    // The one scale native text grows by, whatever a window's layout: the UI scale (the panel
    // scale, RmlUi's dp ratio). Every layout's transform carries it as its typographyScale.
    float TypographyScale(int windowWidth, int windowHeight);
    float ViewportFitScale(int windowWidth, int windowHeight, float maximumScale);
    float CompanionRatio(int windowWidth, int windowHeight);
    float BottomHudScale(int windowWidth, int windowHeight);
    Transform DockRightTransform(int windowWidth, int windowHeight);
    // The whole window's height in ScreenOverlayTransform()'s units: a map's weather or a screen dim
    // covers the strip beside a HUD narrower than the window too, and the HUD draws over the rest.
    float ScreenOverlayFullHeight(int windowWidth, int windowHeight);
    Viewport WorldViewport(int windowWidth, int windowHeight, bool topViewEnabled);
    float WorldViewportAspect(int windowWidth, int windowHeight, bool topViewEnabled);
    float PositionX(const Transform& transform, float x);
    float PositionY(const Transform& transform, float y);
    float SizeX(const Transform& transform, float width);
    float SizeY(const Transform& transform, float height);
    float LogicalX(const Transform& transform, float windowX);
    float LogicalY(const Transform& transform, float windowY);
    int MinimumFontPointSize(FontRole role);
    int MaximumFontPointSize(FontRole role);
    // The text size setting ([UI] TextScalePercent) as a factor, 1 at 100 %. The native fonts open at
    // it (CachedFontPointSize()); RCSS font sizes that are not native multiply by it through the
    // --text-scale scale input (RmlScaleInputs.h).
    float TextScaleMultiplier();
    int CachedFontPointSize(FontRole role);
    int FontPointSize(FontRole role, const Transform& transform);
    // Physical pixel size the native text renderer draws `role` text at under `transform` -- what a
    // legacy-theme RmlUi text element must use to match it, independent of the panel's own scale.
    float NativeTextPixelSize(FontRole role, const Transform& transform);
    // The same at TypographyScale(), which every layout shares: no window's transform needed.
    float NativeTextPixelSize(FontRole role, int windowWidth, int windowHeight);
    // NativeTextPixelSize() for a text drawn into a box (RenderText() with a box width): the
    // renderer shrinks a text wider than its box to fit it, down to the role's minimum size.
    // `measuredWidth` is the text's unconstrained width and `boxWidth` the box's, both in the
    // transform's logical units (what MeasureText() returns).
    float NativeTextPixelSizeInBox(FontRole role, const Transform& transform, float measuredWidth, float boxWidth);
    // The same at TypographyScale(), which every layout shares.
    float NativeTextPixelSizeInBox(FontRole role, int windowWidth, int windowHeight, float measuredWidth,
                                   float boxWidth);
    // Physical pixel size of the renderer's smallest `role` text (MinimumFontPointSize()): a text
    // fitted to its box shrinks no further. It follows a text size below 100 % ([UI]
    // TextScalePercent) and stays at its 100 % size above, so a larger text size never leaves a
    // fitted text wider than at 100 %.
    float MinimumTextPixelSize(FontRole role);
    // NativeTextPixelSize() with the text size setting ([UI] TextScalePercent) capped at 100 %: the size
    // a text returns to where a larger text size would wrap it onto more rows than at 100 %.
    float UnenlargedTextPixelSize(FontRole role, int windowWidth, int windowHeight);
    // The box rule behind NativeTextPixelSizeInBox() for any text size: `textPx` scaled by
    // boxWidth / measuredWidth when the text is wider than its box, but not below `minimumPx`
    // (nor above `textPx`). `measuredWidth` is the text's width at `textPx`, in the box's units.
    float FitTextPixelSizeToWidth(float textPx, float measuredWidth, float boxWidth, float minimumPx);
    // How much a window the original drew at fixed pixels (login form, server list, system menu,
    // login/character scene buttons) grows in the legacy theme: as much as the native dialog text
    // (NativeTextPixelSize()) has grown against its size at 1024x768 on a display without content
    // scale, never below 1 -- the original's own size up to 1280x720, larger only where the text is
    // larger, also where the display's content scale enlarges it (a desktop at 200%).
    float SceneWindowScale(int windowWidth, int windowHeight);
    // The rule behind SceneWindowScale() for any text size: textPx / referenceTextPx, not below 1.
    float TextGrowthScale(float textPx, float referenceTextPx);
    // How the character scene's button bar grows: the original's own rule, its 800x600 layout
    // scaled by min(W/800, H/600) clamped to [1, 2] (UI::CharacterSelection::CalculateLayout()),
    // but never less than SceneWindowScale(), so on a display that enlarges text (a desktop at 200%)
    // the bar grows with its text like the login windows. At content scale 1 the original's rule is
    // always the larger.
    float SceneBarScale(int windowWidth, int windowHeight);
    // How a dialog the original drew at fixed pixels in the middle of a scene (character creation)
    // grows: as SceneWindowScale() on a display with content scale (a desktop at 200%), so its text
    // and buttons stay as large as the login windows', and not at all without one (the original's
    // own size). Never so large that a dialogWidth x dialogHeight dialog leaves the window.
    float SceneDialogScale(int windowWidth, int windowHeight, float dialogWidth, float dialogHeight);
    // The rule behind SceneDialogScale(): `growth` with content scale above 1, else 1, capped by the
    // window, never below 1.
    float SceneDialogScaleAt(float contentScale, float growth, int windowWidth, int windowHeight, float dialogWidth,
                             float dialogHeight);
    // The same for a box with a height too (RenderText() with a box height the text is taller than,
    // e.g. the Devil Square rank headers' height of 3): the smaller of the two fits, down to the minimum.
    float NativeTextPixelSizeInBounds(FontRole role, int windowWidth, int windowHeight, float measuredWidth,
                                      float measuredHeight, float boxWidth, float boxHeight);
    // The renderer's scale of a font as opened (CachedFontPointSize()) for a text measured in it:
    // its size at `transform`, shrunk to fit a box (a size of 0 = no box), but not below
    // MinimumTextPixelSize().
    float FontScaleForBounds(FontRole role, const Transform& transform, float measuredWidth, float measuredHeight,
                             float boxWidth, float boxHeight);
    float ContentScaleFromMetrics(float displayScale, float pixelDensity);
    float GetWindowContentScale();
    void SetWindowContentScale(float contentScale);
    Transform GetActiveTransform();
    void SetActiveTransform(const Transform& transform);
}
