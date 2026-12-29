#include "PluginEditor.h"
#include "BinaryData.h"

using namespace juce;
namespace
{
const Colour ivory (0xfff4e8d0), gold (0xffecc98a), ink (0xff2a1a12);
constexpr float pi = MathConstants<float>::pi;
constexpr int W = 1280, H = 700, bar = 56;

Point<float> polar (Point<float> c, float r, float degrees) { const auto t = degrees * pi / 180.0f; return { c.x + r * std::sin (t), c.y - r * std::cos (t) }; }

ColourGradient brass (Rectangle<float> r)
{
    ColourGradient g (Colour (0xfff3dca6), 0, r.getY(), Colour (0xff6f4f22), 0, r.getBottom(), false);
    g.addColour (0.35, Colour (0xffb98d4a)); g.addColour (0.6, Colour (0xffe2bf7e)); return g;
}
void disc (Graphics& g, Point<float> c, float r) { g.fillEllipse (Rectangle<float> (2 * r, 2 * r).withCentre (c)); }
void write (Graphics& g, const String& s, float cx, float baseline, const Font& f, Justification j = Justification::centred, float w = 400)
{
    g.setFont (f);
    const float h = f.getHeight(), top = baseline - f.getAscent();
    const float x = j == Justification::left ? cx : j == Justification::right ? cx - w : cx - w * 0.5f;
    g.drawText (s, Rectangle<float> (x, top, w, h), j.getOnlyHorizontalFlags() | Justification::top, false);
}
String pretty (String s) { return s.replaceCharacter ('-', (juce_wchar) 0x2212); }
Path logo()
{
    Path p; p.startNewSubPath (1, 21); p.cubicTo (6, 21, 5, 9, 8.5f, 9); p.cubicTo (12, 9, 11, 17, 13.5f, 17); p.cubicTo (16, 17, 15.5f, 2, 19, 2);
    p.cubicTo (22.5f, 2, 22, 17, 24.5f, 17); p.cubicTo (27, 17, 26, 9, 29.5f, 9); p.cubicTo (33, 9, 32, 21, 37, 21); return p;
}
void focusRing (Graphics& g, const Component& c, float r = 8.0f)
{
    if (c.hasKeyboardFocus (false) && ! c.isMouseOverOrDragging()) { g.setColour (Colour (0xfff0cf90)); g.drawRoundedRectangle (c.getLocalBounds().toFloat().reduced (1.5f), r, 1.5f); }
}
constexpr float needle (float p) { return -46.0f + 92.0f * p; }
float grPos (float g) { return 1.0f - std::pow (jlimit (0.0f, 20.0f, g) / 20.0f, 0.7f); }
float vuPos (float v) { return jlimit (-0.03f, 1.04f, (std::pow (10.0f, v / 20.0f) - 0.1f) / 1.313f); }
}

//==============================================================================
Look::Look()
{
    medium = Typeface::createSystemTypefaceFor (BinaryData::BarlowSemiCondensed_500Medium_ttf, BinaryData::BarlowSemiCondensed_500Medium_ttfSize);
    semi = Typeface::createSystemTypefaceFor (BinaryData::BarlowSemiCondensed_600SemiBold_ttf, BinaryData::BarlowSemiCondensed_600SemiBold_ttfSize);
    cinzel = Typeface::createSystemTypefaceFor (BinaryData::Cinzel_600SemiBold_ttf, BinaryData::Cinzel_600SemiBold_ttfSize);
    setColour (PopupMenu::backgroundColourId, Colour (0xff2a2425)); setColour (PopupMenu::textColourId, ivory);
    setColour (PopupMenu::headerTextColourId, Colour (0xffc9bba5)); setColour (PopupMenu::highlightedBackgroundColourId, Colour (0xff4a3a3c)); setColour (PopupMenu::highlightedTextColourId, Colours::white);
}
Font Look::text (float px, bool bold) const { return Font (FontOptions().withTypeface (bold ? semi : medium).withPointHeight (px)); }
Font Look::title (float px) const { return Font (FontOptions().withTypeface (cinzel).withPointHeight (px)); }

//==============================================================================
Knob::Knob (QMProcessor& p, const String& i, const String& l, bool bigKnob, int st, std::vector<std::pair<float, String>> nums, Look& lk)
    : Slider (RotaryVerticalDrag, NoTextBox), proc (p), id (i), label (l), big (bigKnob), steps (st), numbers (std::move (nums)), look (lk), param (*p.params.getParameter (i))
{
    const float R = big ? 56.0f : 53.0f, a = big ? 3.6f : 3.4f; const int n = big ? 12 : 10;
    for (int k = 0; k < 180; ++k)
    {
        const auto q = polar ({}, R + a * std::tanh (1.8f * std::cos ((float) (n * k) * pi / 90.0f)), (float) k * 2.0f);
        if (k == 0) body.startNewSubPath (q); else body.lineTo (q);
    }
    body.closeSubPath();
    setMouseDragSensitivity (steps > 0 ? 160 : 220); setTitle (label); setWantsKeyboardFocus (true);
    setMouseCursor (MouseCursor::UpDownResizeCursor);
    attach = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (p.params, id, *this);
}
void Knob::paint (Graphics& g)
{
    const float n = (float) valueToProportionOfLength (getValue()), ang = -135.0f + 270.0f * n, s = big ? 1.22f : 0.79f;
    {
        Graphics::ScopedSaveState save (g);
        g.addTransform (AffineTransform::scale (s).translated (((float) getWidth() - 200.0f * s) * 0.5f, 0));
        const Point<float> c (100, 104);
        const int count = steps > 0 ? steps - 1 : big ? 24 : 10; const float r = big ? 69.0f : 63.0f;
        g.setColour (ivory);
        for (int i = 0; i <= count; ++i)
        {
            const bool major = steps > 0 || i % (big ? 4 : 5) == 0; const float d = -135.0f + 270.0f * (float) i / (float) count;
            g.drawLine ({ polar (c, r, d), polar (c, r + (major ? 9.0f : 5.0f), d) }, major ? 2.0f : 1.1f);
        }
        for (auto& [q, t] : numbers) { const auto at = polar (c, big ? 88.0f : 86.0f, -135.0f + 270.0f * q); write (g, t, at.x, at.y + (big ? 4.5f : 6.0f), look.text (big ? 13.0f : 18.0f), Justification::centred, 80); }
        g.setColour (Colours::black.withAlpha (0.45f)); g.fillEllipse (Rectangle<float> (big ? 128.0f : 116.0f, big ? 124.0f : 114.0f).withCentre ({ 102, 112 }));
        if (big) { g.setGradientFill (brass ({ 35, 39, 130, 130 })); disc (g, c, 65); g.setColour (Colour (0xff120e0e)); disc (g, c, 62); }
        ColourGradient bake (Colour (0xff5a5250), 78, 66, Colour (0xff0b0909), 78, 168, true); bake.addColour (0.45, Colour (0xff262121));
        g.setGradientFill (bake); g.fillPath (body, AffineTransform::rotation (ang * pi / 180.0f).translated (c));
        ColourGradient cap (Colour (0xff3f3836), 75, 68, Colour (0xff2c2625), 126, 140, false); cap.addColour (0.5, Colour (0xff1b1716));
        g.setGradientFill (cap); disc (g, c, big ? 38.0f : 36.0f);
        if (big) g.setColour (Colours::black.withAlpha (0.5f)); else g.setGradientFill (brass ({ 64, 68, 72, 72 }));
        g.drawEllipse (Rectangle<float> (big ? 76.0f : 72.0f, big ? 76.0f : 72.0f).withCentre (c), big ? 1.0f : 2.5f);
        Path tip; tip.startNewSubPath (polar (c, big ? 26.0f : 28.0f, ang)); tip.lineTo (polar (c, big ? 56.0f : 54.0f, ang));
        g.setColour (Colour (0xfffff3da)); g.strokePath (tip, { big ? 4.5f : 5.5f, PathStrokeType::curved, PathStrokeType::rounded });
    }
    const float cx = (float) getWidth() * 0.5f, y = big ? 247.0f : 165.0f;
    g.setColour (ivory); write (g, label, cx, y, look.text (big ? 20.0f : 18.0f, true));
    g.setColour (gold); write (g, pretty (param.getCurrentValueAsText()), cx, y + 21.0f, look.text (big ? 16.0f : 15.0f));
    focusRing (g, *this);
}

//==============================================================================
Lever::Lever (QMProcessor& p, const String& i, const String& l, const String& y, const String& n, bool inv, Look& lk)
    : Button (l), proc (p), id (i), label (l), on (y), off (n), inverted (inv), look (lk), param (*p.params.getParameter (i)),
      attach (param, [this] (float) { setToggleState (isOn(), dontSendNotification); repaint(); })
{ setClickingTogglesState (false); setToggleable (true); setMouseCursor (MouseCursor::PointingHandCursor); attach.sendInitialUpdate(); }
void Lever::clicked() { proc.remember (id); attach.setValueAsCompleteGesture (param.getValue() > 0.5f ? 0.0f : 1.0f); }
void Lever::paintButton (Graphics& g, bool, bool)
{
    const Point<float> c (23, 26); const bool up = isOn();
    g.setGradientFill (brass ({ 10, 13, 26, 26 })); disc (g, c, 13); g.setColour (Colour (0xff1a1010)); disc (g, c, 8);
    const Line<float> l (c.x, up ? 25.0f : 27.0f, c.x, up ? 10.0f : 42.0f);
    Path p; p.addLineSegment (l, 0.1f); const PathStrokeType st (8.0f, PathStrokeType::curved, PathStrokeType::rounded);
    g.setColour (Colours::black.withAlpha (0.4f)); g.strokePath (p, st, AffineTransform::translation (2, 2));
    g.setColour (Colour (0xffead9b8)); g.strokePath (p, st);
    g.setColour (ivory); write (g, label, 50, 24, look.text (16, true), Justification::left, 100);
    g.setColour (gold); write (g, up ? on : off, 50, 42, look.text (15), Justification::left, 100);
    focusRing (g, *this);
}

void Flat::paintButton (Graphics& g, bool over, bool)
{
    auto r = getLocalBounds().toFloat(); const bool sel = getToggleState();
    if (style == arrowLeft || style == arrowRight)
    {
        if (over) { g.setColour (Colour (0xff3a3335)); g.fillRoundedRectangle (r, 8); }
        const auto c = r.getCentre(); const float d = style == arrowLeft ? 1.0f : -1.0f;
        Path p; p.startNewSubPath (c.x + 3 * d, c.y - 5.5f); p.lineTo (c.x - 3 * d, c.y); p.lineTo (c.x + 3 * d, c.y + 5.5f);
        g.setColour (Colour (0xffe9dcc4)); g.strokePath (p, { 1.8f, PathStrokeType::curved, PathStrokeType::rounded }); focusRing (g, *this); return;
    }
    Colour fg = ivory;
    if (style == metal)
    {
        if (sel) { for (int i = 5; i > 0; --i) { g.setColour (Colour (0xffffb450).withAlpha (0.05f)); g.fillRoundedRectangle (r.reduced (6.0f - (float) i), 9); } }
        r = r.reduced (6);
        g.setGradientFill (sel ? ColourGradient (Colour (0xffffd991), 0, r.getY(), Colour (0xffe2a64e), 0, r.getBottom(), false)
                               : ColourGradient (Colour (0xff3a2a2b), 0, r.getY(), Colour (0xff1f1516), 0, r.getBottom(), false));
        g.fillRoundedRectangle (r, 6); fg = sel ? Colour (0xff2a1408) : ivory;
        g.setColour (Colours::white.withAlpha (sel ? 0.5f : 0.15f)); g.drawLine (r.getX() + 6, r.getY() + 0.7f, r.getRight() - 6, r.getY() + 0.7f, 1);
    }
    else if (style == segment) { if (sel) { g.setColour (Colour (0xff574a4a)); g.fillRoundedRectangle (r, 8); } fg = sel ? Colour (0xfffff3da) : Colour (0xffc9bba5); }
    else if (over && isEnabled()) { g.setColour (Colour (0xff3a3335)); g.fillRoundedRectangle (r, 8); }
    const auto f = look.text (style == name ? 17.0f : 15.0f, style != quiet);
    g.setColour (fg.withMultipliedAlpha (isEnabled() ? 1.0f : 0.4f));
    write (g, getButtonText(), r.getCentreX(), r.getCentreY() + (style == name ? 6.0f : 5.3f), f, Justification::centred, r.getWidth());
    focusRing (g, *this);
}

//==============================================================================
Meter::Meter (Look& l) : look (l) { setTitle ("Meter"); setTooltip ("Click to clear the clip light"); setBufferedToImage (false); }
void Meter::setMode (int m) { mode = m; repaint(); }
void Meter::mouseDown (const MouseEvent&) { litUntil = 0; }
void Meter::update (float gr, float inDb, float outDb, bool clip)
{
    const auto now = Time::getMillisecondCounter();
    if (clip) litUntil = now + 1000;
    const bool l = litUntil != 0 && (int32) (litUntil - now) > 0;
    const float to = mode == 0 ? grPos (gr) : vuPos ((mode == 1 ? inDb : outDb) + 18.0f), p = pos + (to - pos) * 0.3f;
    if (std::abs (p - pos) > 0.0004f || l != lit) { pos = p; lit = l; repaint(); }
}
void Meter::paint (Graphics& g)
{
    Path arch; arch.startNewSubPath (14, 262); arch.lineTo (14, 108); arch.cubicTo (60, -10, 400, -10, 446, 108); arch.lineTo (446, 262); arch.closeSubPath();
    g.setColour (Colours::black.withAlpha (0.45f)); g.fillPath (arch, AffineTransform::translation (0, 5));
    ColourGradient face (Colour (0xffffe9b4), 230, 275, Colour (0xffc79d5c), 230, -10, true); face.addColour (0.55, Colour (0xfff3d99c));
    g.setGradientFill (face); g.fillPath (arch);
    g.setGradientFill (brass ({ 0, 10, 460, 258 })); g.strokePath (arch, { 13.0f, PathStrokeType::curved });

    const Point<float> hub (230, 290);
    auto arc = [&] (float r, float a, float b) { Path p; p.addCentredArc (hub.x, hub.y, r, r, 0, needle (a) * pi / 180, needle (b) * pi / 180, true); return p; };
    g.setColour (ink); g.strokePath (arc (196, 0, 1), PathStrokeType (2));
    if (mode != 0) { g.setColour (Colour (0xffa3201d)); g.strokePath (arc (199, vuPos (0), 1), PathStrokeType (7)); }
    static const std::vector<int> grMarks { 20, 15, 10, 7, 5, 3, 1, 0 }, vuMarks { -20, -10, -7, -5, -3, 0, 3 };
    for (int m : mode == 0 ? grMarks : vuMarks)
    {
        const float a = needle (mode == 0 ? grPos ((float) m) : vuPos ((float) m));
        g.setColour (mode != 0 && m > 0 ? Colour (0xffa3201d) : ink); g.drawLine ({ polar (hub, 196, a), polar (hub, 209, a) }, 2.4f);
        const auto t = polar (hub, 223, a); write (g, mode == 0 ? String (m) : pretty ((m > 0 ? "+" : "") + String (m)), t.x, t.y + 4, look.text (17, true), Justification::centred, 60);
    }
    g.setColour (ink); write (g, mode == 0 ? "Gain reduction, dB" : mode == 1 ? "Input level, VU" : "Output level, VU", 230, 168, look.text (17, true));
    write (g, "Clip", 373, 198, look.text (17, true), Justification::right, 60);

    const Point<float> led (394, 192);
    if (lit) { g.setGradientFill (ColourGradient (Colour (0xffff2a1a).withAlpha (0.95f), led.x, led.y, Colour (0x00ff2a1a), led.x + 32, led.y, true)); disc (g, led, 32); }
    g.setGradientFill (brass ({ 381, 179, 26, 26 })); disc (g, led, 13);
    g.setColour (lit ? Colour (0xffff3b26) : Colour (0xff4a0d0c)); disc (g, led, 9.5f);
    g.setColour (Colours::white.withAlpha (lit ? 0.7f : 0.4f)); g.fillEllipse (387, 185.4f, 8, 5.2f);

    const float a = needle (pos);
    { Graphics::ScopedSaveState s (g); g.reduceClipRegion (0, 0, 460, 228);
      g.setColour (Colours::black.withAlpha (0.18f)); g.drawLine (Line<float> (polar (hub, 40, a), polar (hub, 208, a)).withLengthenedStart (0).getStartX() + 5, polar (hub, 40, a).y + 3, polar (hub, 208, a).x + 5, polar (hub, 208, a).y + 3, 3);
      g.setColour (Colour (0xff1a0f0b)); g.drawLine ({ polar (hub, 40, a), polar (hub, 218, a) }, 2.6f); }
    g.setColour (Colour (0xff1a1112)); g.fillRect (20.5f, 226.0f, 419.0f, 29.5f);
    g.setGradientFill (brass ({ 222, 232, 16, 16 })); disc (g, { 230, 240 }, 8);
    Path shine; shine.startNewSubPath (21, 214); shine.lineTo (21, 110); shine.cubicTo (52, 36, 150, 16, 232, 15); shine.cubicTo (150, 44, 74, 104, 60, 214); shine.closeSubPath();
    g.setColour (Colours::white.withAlpha (0.13f)); g.fillPath (shine);
}

//==============================================================================
void Tube::update (float db, bool on)
{
    // Dark below -36 dB, full amber at -10 dB, white-hot above that.
    const float aim = on ? jlimit (0.0f, 1.35f, (db + 36.0f) / 26.0f) : 0.0f;
    glow += (aim - glow) * (aim > glow ? 0.5f : 0.14f);
    if (std::abs (glow - shown) > 0.006f) { shown = glow; repaint(); }
}
void Tube::paint (Graphics& g)
{
    // The tube is 84 x 226, with room around it for the light it throws on the panel.
    const float lit = jmin (1.0f, glow), hot = jlimit (0.0f, 1.0f, (glow - 0.9f) / 0.4f);
    auto light = [&] (Point<float> c, float rx, float ry, float alpha)
    {
        if (alpha < 0.005f) return;
        Graphics::ScopedSaveState s (g); g.addTransform (AffineTransform::scale (rx, ry).translated (c));
        ColourGradient gr (Colour (0xffffb347).withAlpha (alpha), 0, 0, Colour (0x00ff5a00), 1, 0, true); gr.addColour (0.4, Colour (0xffff7a1c).withAlpha (0.55f * alpha));
        g.setGradientFill (gr); g.fillEllipse (-1, -1, 2, 2);
    };
    g.addTransform (AffineTransform::translation (((float) getWidth() - 84.0f) * 0.5f, ((float) getHeight() - 226.0f) * 0.5f));
    light ({ 42, 113 }, 88, 150, 0.1f * lit * lit + 0.4f * hot);
    const Rectangle<float> slot (2, 2, 80, 222);
    g.setColour (Colour (0xff0c0708)); g.fillRoundedRectangle (slot, 40); g.setGradientFill (brass (slot)); g.drawRoundedRectangle (slot, 40, 4);
    ColourGradient plate (Colour (0xff1d1b1c), 24, 0, Colour (0xff232021), 60, 0, false); plate.addColour (0.45, Colour (0xff6a6567));
    g.setGradientFill (plate); g.fillRoundedRectangle (24, 78, 36, 78, 3);
    g.setColour (Colour (0xff0c0708)); g.fillRect (24.0f, 91.0f, 36.0f, 2.0f); g.fillRect (24.0f, 141.0f, 36.0f, 2.0f); g.setColour (Colour (0xff160c08)); g.fillRoundedRectangle (36, 96, 12, 42, 2);
    { Graphics::ScopedSaveState s (g); Path in; in.addRoundedRectangle (slot.reduced (2), 38); g.reduceClipRegion (in); light ({ 42, 124 }, 37, 98, lit * lit); }
    g.setColour (Colour::fromRGB (255, (uint8) (120 + 80 * lit + 45 * hot), (uint8) (40 + 50 * lit + 130 * hot)).withAlpha (0.1f + 0.9f * lit)); g.fillRoundedRectangle (39.5f, 98, 5, 38, 2.5f);
    g.setColour (Colour (0xff8d8789)); for (float x : { 29.0f, 42.0f, 55.0f }) g.drawLine (x, 156, x, 188, 1.8f);
    Path loop; loop.startNewSubPath (31, 78); loop.lineTo (31, 66); loop.lineTo (53, 66); loop.lineTo (53, 78); g.strokePath (loop, PathStrokeType (1.8f));
    Path glass; glass.startNewSubPath (18, 192); glass.lineTo (18, 66); glass.cubicTo (18, 44, 32, 44, 36, 34); glass.cubicTo (38, 27, 46, 27, 48, 34); glass.cubicTo (52, 44, 66, 44, 66, 66); glass.lineTo (66, 192); glass.closeSubPath();
    ColourGradient sheen (Colours::white.withAlpha (0.28f), 18, 0, Colours::white.withAlpha (0.16f), 66, 0, false); sheen.addColour (0.25, Colours::white.withAlpha (0.03f)); sheen.addColour (0.8, Colours::white.withAlpha (0.02f));
    g.setGradientFill (sheen); g.fillPath (glass); g.setColour (Colours::white.withAlpha (0.25f)); g.strokePath (glass, PathStrokeType (1));
    g.setColour (Colour (0xff221a18)); g.fillRoundedRectangle (15, 188, 54, 16, 3);
}

//==============================================================================
Panel::Panel (QMProcessor& p)
    : proc (p), power (p, "bypass", "Power", "On", "Bypassed", true, look), autoGain (p, "auto", "Auto gain", "On", "Off", false, look),
      link (p, "link", "Stereo", "Linked", "Dual mono", false, look), meter (look),
      prev ("Previous preset", Flat::arrowLeft, look), next ("Next preset", Flat::arrowRight, look), preset ("Default", Flat::name, look),
      undo ("Undo", Flat::quiet, look), redo ("Redo", Flat::quiet, look), a ("A", Flat::segment, look), b ("B", Flat::segment, look)
{
    setLookAndFeel (&look); setSize (W, H);
    for (int i = 0; i < 2; ++i) { addAndMakeVisible (tubes[i]); tubes[i].setBounds (i == 0 ? 265 : 835, bar + 20, 180, 306); }
    addAndMakeVisible (meter); meter.setBounds (410, bar + 34, 460, 272);

    auto ends = [] (const char* lo, const char* hi) { return std::vector<std::pair<float, String>> { { 0.0f, lo }, { 1.0f, hi } }; };
    auto scale = [] (int lo, int hi) { std::vector<std::pair<float, String>> v; for (int i = 0; i < 7; ++i) { const int x = lo + (hi - lo) * i / 6; v.push_back ({ (float) i / 6.0f, pretty ((x > 0 ? "+" : "") + String (x)) }); } return v; };
    std::vector<std::pair<float, String>> five; for (int i = 0; i < 5; ++i) five.push_back ({ (float) i / 4.0f, String (i + 1) });
    auto add = [&] (const char* id, const char* name, bool big, int steps, std::vector<std::pair<float, String>> n, Rectangle<int> r)
    { knobs.push_back (std::make_unique<Knob> (p, id, name, big, steps, std::move (n), look)); addAndMakeVisible (*knobs.back()); knobs.back()->setBounds (r); };
    add ("input", "Input", true, 0, scale (-24, 24), { 50, bar + 34, 250, 278 });
    add ("threshold", "Threshold", true, 0, scale (-48, 0), { 980, bar + 34, 250, 278 });
    struct Small { const char *id, *name; int steps; std::vector<std::pair<float, String>> n; };
    const std::vector<Small> row { { "attack", "Attack", 5, five }, { "release", "Release", 5, five }, { "filter", "Sidechain filter", 0, ends ("Off", "250") }, { "drive", "Tube drive", 0, ends ("0", "100") },
                                   { "weight", "Low weight", 0, ends ("0", "100") }, { "makeup", "Makeup", 0, ends ("0", "24") }, { "mix", "Mix", 0, ends ("0", "100") } };
    for (size_t i = 0; i < row.size(); ++i) add (row[i].id, row[i].name, false, row[i].steps, row[i].n, { 48 + roundToInt ((float) i * 169.14f), bar + 402, 169, 194 });

    const int ly = bar + 324;
    for (auto [c, x, w] : { std::tuple<Component*, int, int> { &power, 50, 112 }, { &autoGain, 162, 124 }, { &link, 290, 130 } }) { addAndMakeVisible (c); c->setBounds (x, ly, w, 52); }

    auto button = [&] (Flat& f, Rectangle<int> r, std::function<void()> fn) { addAndMakeVisible (f); f.setBounds (r); f.onClick = std::move (fn); f.setMouseCursor (MouseCursor::PointingHandCursor); };
    button (prev, { 476, 8, 44, 40 }, [this] { const int i = proc.presetIndex(), n = (int) qm::presets.size(); proc.loadPreset (i < 0 ? n - 1 : (i + n - 1) % n); refresh(); });
    button (preset, { 520, 8, 240, 40 }, [this] { presetMenu(); });
    button (next, { 760, 8, 44, 40 }, [this] { proc.loadPreset ((proc.presetIndex() + 1) % (int) qm::presets.size()); refresh(); });
    button (undo, { 1044, 8, 56, 40 }, [this] { proc.undo(); refresh(); }); button (redo, { 1102, 8, 56, 40 }, [this] { proc.redo(); refresh(); });
    button (a, { 1172, 8, 44, 40 }, [this] { proc.compare (0); refresh(); }); button (b, { 1216, 8, 44, 40 }, [this] { proc.compare (1); refresh(); });
    for (int i = 0; i < 3; ++i)
    {
        os.push_back (std::make_unique<Flat> (StringArray { "Off", "2x", "4x" }[i], Flat::segment, look));
        button (*os.back(), { 110 + 46 * i, 10, 46, 36 }, [this, i] { auto* q = proc.params.getParameter ("os"); proc.remember ("os"); q->beginChangeGesture(); q->setValueNotifyingHost (q->convertTo0to1 ((float) i)); q->endChangeGesture(); refresh(); });
        modes.push_back (std::make_unique<Flat> (StringArray { "Reduction", "Input", "Output" }[i], Flat::metal, look));
        button (*modes.back(), { 938 + 86 * i, bar + 324, 90, 52 }, [this, i] { meter.setMode (i); refresh(); });
    }
    lastClip = proc.meters.clipCount.load();
    refresh();
}
Panel::~Panel() { setLookAndFeel (nullptr); }

void Panel::refresh()
{
    auto sel = [] (Flat& f, bool on) { if (f.getToggleState() != on) f.setToggleState (on, dontSendNotification); };
    preset.setButtonText (proc.presetName); undo.setEnabled (proc.canUndo()); redo.setEnabled (proc.canRedo());
    sel (a, proc.slot() == 0); sel (b, proc.slot() == 1);
    const int o = roundToInt (proc.params.getRawParameterValue ("os")->load());
    for (int i = 0; i < 3; ++i) { sel (*os[(size_t) i], o == i); sel (*modes[(size_t) i], meter.mode == i); }
    const int clips = proc.meters.clipCount.load();
    const float l = proc.meters.inputDb[0].load(), r = proc.meters.inputDb[1].load(), heat = 0.05f * proc.params.getRawParameterValue ("drive")->load();
    meter.update (proc.meters.reductionDb.load(), jmax (l, r), proc.meters.outputDb.load(), clips != lastClip); lastClip = clips;
    tubes[0].update (l + heat, power.isOn()); tubes[1].update (r + heat, power.isOn());
}

void Panel::presetMenu()
{
    PopupMenu m; m.setLookAndFeel (&look); String group;
    for (int i = 0; i < (int) qm::presets.size(); ++i)
    {
        const auto& p = qm::presets[(size_t) i];
        if (group != p.group) { if (group.isNotEmpty()) m.addColumnBreak(); group = p.group; m.addSectionHeader (group); }
        m.addItem (i + 1, p.name, true, i == proc.presetIndex());
    }
    m.showMenuAsync (PopupMenu::Options().withTargetComponent (preset).withStandardItemHeight (30),
                     [safe = SafePointer<Panel> (this)] (int r) { if (safe != nullptr && r > 0) { safe->proc.loadPreset (r - 1); safe->refresh(); } });
}

void Panel::paint (Graphics& g)
{
    const float px = jlimit (0.5f, 4.0f, g.getInternalContext().getPhysicalPixelScaleFactor());
    if (backdrop.isNull() || std::abs (px - backdropScale) > 0.001f)
    {
        backdropScale = px; backdrop = Image (Image::RGB, roundToInt (W * px), roundToInt (H * px), true);
        Graphics b2 (backdrop); b2.addTransform (AffineTransform::scale (px));
        b2.fillAll (Colour (0xff1b1718));
        const Rectangle<float> face (0, bar, W, H - bar);
        { Graphics::ScopedSaveState s (b2); b2.reduceClipRegion (face.toNearestInt());
          ColourGradient red (Colour (0xff74222d), 0, 0, Colour (0xff330c13), 1, 0, true); red.addColour (0.48, Colour (0xff541720));
          b2.addTransform (AffineTransform::scale (1536, 580).translated (640, bar)); b2.setGradientFill (red); b2.fillRect (-1.0f, -0.1f, 2.0f, 1.3f); }
        Image grain (Image::ARGB, 640, 322, true); Random rnd (7);
        { Image::BitmapData d (grain, Image::BitmapData::writeOnly); for (int y = 0; y < 322; ++y) for (int x = 0; x < 640; ++x) d.setPixelColour (x, y, Colours::black.withAlpha (rnd.nextFloat() * rnd.nextFloat() * 0.3f)); }
        b2.setOpacity (1.0f); b2.drawImage (grain, face);
        for (int i = 0; i < 30; ++i) { b2.setColour (Colours::black.withAlpha (0.011f * (float) i * 0.8f)); b2.drawRect (face.expanded ((float) (i - 30) + 1.0f), 1.0f); }
        b2.setColour (Colour (0xffffd2be).withAlpha (0.28f)); b2.fillRect (0, bar, W, 2); b2.setColour (Colours::black.withAlpha (0.5f)); b2.fillRect (0, H - 3, W, 3);
        const Rectangle<float> frame (20.5f, bar + 17.5f, 1239, 607);
        b2.setColour (Colours::black.withAlpha (0.45f)); b2.drawRoundedRectangle (frame.translated (0, 1), 16, 3); b2.setGradientFill (brass (frame)); b2.drawRoundedRectangle (frame, 16, 1.6f);
        b2.setColour (Colour (0xffd9b06a).withAlpha (0.45f)); b2.fillRect (60, bar + 392, 1160, 1);
        const float turns[] { 24, -38, 71, 8 }; int k = 0;
        for (auto c : { Point<float> (42, bar + 40), { 1238, bar + 40 }, { 42, bar + 603 }, { 1238, bar + 603 } })
        {
            b2.setColour (Colours::black.withAlpha (0.5f)); disc (b2, c.translated (0, 1.5f), 10); b2.setGradientFill (brass (Rectangle<float> (19, 19).withCentre (c))); disc (b2, c, 9.5f);
            const auto t = turns[k++]; b2.setColour (Colour (0xff3b2810)); b2.drawLine ({ polar (c, 6, t + 90), polar (c, 6, t - 90) }, 2.2f);
        }
        b2.setColour (Colour (0xff2a2425)); b2.fillRoundedRectangle (110, 10, 138, 36, 8); b2.fillRoundedRectangle (476, 8, 328, 40, 8); b2.fillRoundedRectangle (1172, 8, 88, 40, 8);
        const auto f = look.title (31).withExtraKerningFactor (0.05f); const float tw = GlyphArrangement::getStringWidth (f, "QUEEN MONARCA"), x0 = 640 - (tw + 58) * 0.5f;
        b2.setColour (Colours::black.withAlpha (0.55f)); write (b2, "QUEEN MONARCA", x0 + 58, bar + 363, f, Justification::left, tw + 10);
        b2.setColour (Colour (0xfff0d396)); write (b2, "QUEEN MONARCA", x0 + 58, bar + 361, f, Justification::left, tw + 10);
        b2.setColour (gold); b2.strokePath (logo(), { 2, PathStrokeType::curved, PathStrokeType::rounded }, AffineTransform::scale (1.16f).translated (x0, bar + 336));
        b2.setColour (ivory); write (b2, "Meter", 930, bar + 356, look.text (16, true), Justification::right, 80);
        b2.setColour (Colour (0xffc9bba5)); write (b2, "Oversampling", 20, 33, look.text (15), Justification::left, 100);
    }
    g.drawImage (backdrop, getLocalBounds().toFloat());
    const double sr = proc.getSampleRate();
    if (sr > 0) { g.setColour (Colour (0xffc9bba5)); write (g, String (sr / 1000.0, std::fmod (sr, 1000.0) == 0.0 ? 0 : 1) + " kHz", 262, 33, look.text (15), Justification::left, 100); }
}

//==============================================================================
QMEditor::QMEditor (QMProcessor& p) : AudioProcessorEditor (p), panel (p), proc (p)
{
    addAndMakeVisible (panel);
    setResizable (true, true); setResizeLimits (768, 420, 1920, 1050); getConstrainer()->setFixedAspectRatio ((double) W / H);
    setSize (p.windowWidth, roundToInt (p.windowWidth * (double) H / W));
    startTimerHz (30);
}
void QMEditor::resized() { panel.setTransform (AffineTransform::scale ((float) getWidth() / (float) W)); proc.windowWidth = getWidth(); }
