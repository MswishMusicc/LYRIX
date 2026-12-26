#include "Look.h"
#include <BinaryData.h>

namespace lyrix
{
using namespace juce;

static Typeface::Ptr face (bool bold)
{
    // Owned by the Look (see below) through JUCE's typeface cache, so nothing outlives the plugin.
    return bold ? Typeface::createSystemTypefaceFor (BinaryData::PoppinsBold_ttf, BinaryData::PoppinsBold_ttfSize)
                : Typeface::createSystemTypefaceFor (BinaryData::PoppinsMedium_ttf, BinaryData::PoppinsMedium_ttfSize);
}
struct Faces : DeletedAtShutdown
{
    Typeface::Ptr medium = face (false), bold = face (true);
    ~Faces() override { clearSingletonInstance(); }
    JUCE_DECLARE_SINGLETON_INLINE (Faces, false)
};

Font uiFont (float h, bool bold)
{
    auto* f = Faces::getInstance();
    return Font (FontOptions (bold ? f->bold : f->medium).withHeight (h));
}

Path iconPath (Icon icon, Rectangle<float> r)
{
    Path p;
    const float s = jmin (r.getWidth(), r.getHeight());
    r = r.withSizeKeepingCentre (s, s);
    const float x = r.getX(), y = r.getY(), cx = r.getCentreX(), cy = r.getCentreY();
    auto tri = [&] (float x0, float x1) { p.addTriangle (x0, y + s * 0.1f, x0, y + s * 0.9f, x1, cy); };
    auto line = [&] (std::initializer_list<Point<float>> pts)
    {
        Path l; bool first = true;
        for (auto q : pts) { const Point<float> a (x + q.x * s, y + q.y * s); first ? l.startNewSubPath (a) : l.lineTo (a); first = false; }
        Path st; PathStrokeType (jmax (1.4f, s * 0.12f), PathStrokeType::curved, PathStrokeType::rounded).createStrokedPath (st, l);
        p.addPath (st);
    };
    switch (icon)
    {
        case Icon::play:   tri (x + s * 0.18f, x + s * 0.92f); break;
        case Icon::pause:  p.addRoundedRectangle (x + s * 0.18f, y + s * 0.12f, s * 0.22f, s * 0.76f, 1.5f);
                           p.addRoundedRectangle (x + s * 0.60f, y + s * 0.12f, s * 0.22f, s * 0.76f, 1.5f); break;
        case Icon::stop:   p.addRoundedRectangle (r.reduced (s * 0.16f), 2.0f); break;
        case Icon::prev:   tri (x + s * 0.85f, x + s * 0.28f); p.addRoundedRectangle (x + s * 0.12f, y + s * 0.12f, s * 0.13f, s * 0.76f, 1.0f); break;
        case Icon::next:   tri (x + s * 0.15f, x + s * 0.72f); p.addRoundedRectangle (x + s * 0.75f, y + s * 0.12f, s * 0.13f, s * 0.76f, 1.0f); break;
        case Icon::expand: line ({ { 0.1f, 0.38f }, { 0.1f, 0.1f }, { 0.38f, 0.1f } }); line ({ { 0.62f, 0.1f }, { 0.9f, 0.1f }, { 0.9f, 0.38f } });
                           line ({ { 0.9f, 0.62f }, { 0.9f, 0.9f }, { 0.62f, 0.9f } }); line ({ { 0.38f, 0.9f }, { 0.1f, 0.9f }, { 0.1f, 0.62f } }); break;
        case Icon::shrink: line ({ { 0.1f, 0.38f }, { 0.38f, 0.38f }, { 0.38f, 0.1f } }); line ({ { 0.62f, 0.1f }, { 0.62f, 0.38f }, { 0.9f, 0.38f } });
                           line ({ { 0.9f, 0.62f }, { 0.62f, 0.62f }, { 0.62f, 0.9f } }); line ({ { 0.38f, 0.9f }, { 0.38f, 0.62f }, { 0.1f, 0.62f } }); break;
        case Icon::up:     line ({ { 0.5f, 0.92f }, { 0.5f, 0.1f } }); line ({ { 0.18f, 0.42f }, { 0.5f, 0.1f }, { 0.82f, 0.42f } }); break;
        case Icon::down:   line ({ { 0.5f, 0.08f }, { 0.5f, 0.9f } }); line ({ { 0.18f, 0.58f }, { 0.5f, 0.9f }, { 0.82f, 0.58f } }); break;
        case Icon::minus:  line ({ { 0.15f, 0.5f }, { 0.85f, 0.5f } }); break;
        case Icon::plus:   line ({ { 0.15f, 0.5f }, { 0.85f, 0.5f } }); line ({ { 0.5f, 0.15f }, { 0.5f, 0.85f } }); break;
        case Icon::left:   line ({ { 0.65f, 0.15f }, { 0.32f, 0.5f }, { 0.65f, 0.85f } }); break;
        case Icon::right:  line ({ { 0.35f, 0.15f }, { 0.68f, 0.5f }, { 0.35f, 0.85f } }); break;
        case Icon::gear:   // three faders: audio settings
            for (int i = 0; i < 3; ++i)
            {
                const float fx = 0.16f + 0.34f * (float) i, ky = i == 1 ? 0.66f : 0.32f;
                line ({ { fx, 0.08f }, { fx, 0.92f } });
                p.addEllipse (x + (fx - 0.13f) * s, y + (ky - 0.13f) * s, s * 0.26f, s * 0.26f);
            }
            break;
        case Icon::none: break;
    }
    ignoreUnused (cx);
    p.setUsingNonZeroWinding (true);
    return p;
}

void glowStroke (Graphics& g, const Path& p, Colour c, float w, float amount)
{
    for (int i = 3; i >= 1; --i)
    {
        g.setColour (c.withMultipliedAlpha (0.11f * amount));
        g.strokePath (p, PathStrokeType (w + (float) i * 2.4f, PathStrokeType::curved, PathStrokeType::rounded));
    }
    g.setColour (c);
    g.strokePath (p, PathStrokeType (w, PathStrokeType::curved, PathStrokeType::rounded));
}

void drawPanel (Graphics& g, Rectangle<float> r, float radius)
{
    g.setGradientFill (ColourGradient::vertical (col::panel.brighter (0.03f), r.getY(), col::panel.darker (0.2f), r.getBottom()));
    g.fillRoundedRectangle (r, radius);
    g.setColour (col::edge);
    g.drawRoundedRectangle (r.reduced (0.5f), radius, 1.0f);
}

void drawSpaced (Graphics& g, const String& t, Rectangle<float> r, const Font& font, float tracking, Justification j)
{
    g.setFont (font.withExtraKerningFactor (tracking));
    g.drawText (t, r, j, true);
}

//==============================================================================
Look::Look()
{
    setColour (PopupMenu::textColourId, Colours::white);
    setColour (TextEditor::textColourId, col::pinkHot);
    setColour (TextEditor::highlightColourId, col::pink.withAlpha (0.35f));
    setColour (TextEditor::highlightedTextColourId, Colours::white);
    setColour (CaretComponent::caretColourId, col::pinkHot);
    setColour (ResizableWindow::backgroundColourId, col::bg);
    setColour (DialogWindow::backgroundColourId, col::panel);
    setColour (AlertWindow::backgroundColourId, col::panel);
    setColour (AlertWindow::outlineColourId, col::pink.withAlpha (0.5f));
    setColour (AlertWindow::textColourId, Colours::white);
    setColour (ComboBox::backgroundColourId, col::bg);
    setColour (ComboBox::outlineColourId, col::pink.withAlpha (0.45f));
    setColour (ComboBox::arrowColourId, col::pinkHot);
    setColour (TextButton::buttonColourId, col::bg);
    setColour (TextButton::buttonOnColourId, col::pinkDeep);
    setColour (ListBox::backgroundColourId, col::bg);
    setColour (ListBox::outlineColourId, col::edge);
    setColour (ToggleButton::tickColourId, col::pinkHot);
    setColour (Slider::thumbColourId, col::pinkHot);
}

Typeface::Ptr Look::getTypefaceForFont (const Font& f)
{
    if (f.getTypefaceName() == Font::getDefaultSansSerifFontName())
        return f.isBold() ? Faces::getInstance()->bold : Faces::getInstance()->medium;
    return LookAndFeel_V4::getTypefaceForFont (f);
}

void Look::drawPopupMenuBackgroundWithOptions (Graphics& g, int w, int h, const PopupMenu::Options&)
{
    g.fillAll (col::panel);
    g.setColour (col::pink.withAlpha (0.45f));
    g.drawRect (0, 0, w, h, 1);
}
void Look::getIdealPopupMenuItemSize (const String& t, bool sep, int, int& w, int& h)
{
    if (sep) { w = 60; h = 11; return; }
    h = 36; w = roundToInt (GlyphArrangement::getStringWidth (getPopupMenuFont(), t)) + 64;
}
void Look::drawPopupMenuItem (Graphics& g, const Rectangle<int>& area, bool sep, bool active, bool over, bool ticked, bool,
                              const String& text, const String&, const Drawable*, const Colour*)
{
    if (sep) { g.setColour (col::edge); g.fillRect (area.reduced (12, 0).withSizeKeepingCentre (area.getWidth() - 24, 1)); return; }
    auto r = area.toFloat().reduced (5.0f, 2.0f);
    if (over && active) { g.setColour (col::pink.withAlpha (0.18f)); g.fillRoundedRectangle (r, 7.0f); }
    if (ticked)
    {
        auto dot = Rectangle<float> (6, 6).withCentre ({ r.getX() + 14.0f, r.getCentreY() });
        g.setColour (col::pink.withAlpha (0.3f)); g.fillEllipse (dot.expanded (3));
        g.setColour (col::pinkHot); g.fillEllipse (dot);
    }
    g.setColour (ticked ? col::pinkHot : (active ? Colour (0xffe8e4ec) : col::label.withAlpha (0.4f)));
    g.setFont (getPopupMenuFont());
    g.drawText (text, r.withTrimmedLeft (28.0f), Justification::centredLeft, true);
}
void Look::fillTextEditorBackground (Graphics& g, int w, int h, TextEditor&)
{
    g.setColour (col::bg);
    g.fillRoundedRectangle (0, 0, (float) w, (float) h, 9.0f);
}
void Look::drawTextEditorOutline (Graphics& g, int w, int h, TextEditor& e)
{
    g.setColour (e.hasKeyboardFocus (true) ? col::pink.withAlpha (0.8f) : col::edge.brighter (0.15f));
    g.drawRoundedRectangle (0.5f, 0.5f, (float) w - 1, (float) h - 1, 9.0f, 1.0f);
}
void Look::drawScrollbar (Graphics& g, ScrollBar&, int x, int y, int w, int h, bool vert, int start, int size, bool over, bool)
{
    if (! vert || size <= 0) return;
    g.setColour (col::pink.withAlpha (over ? 0.7f : 0.4f));
    ignoreUnused (y, h);
    g.fillRoundedRectangle ((float) x + (float) w * 0.3f, (float) start, (float) w * 0.4f, (float) size, (float) w * 0.2f);
}

//==============================================================================
void PinkButton::paintButton (Graphics& g, bool over, bool down)
{
    const bool on = getToggleState();
    const float dim = isEnabled() ? 1.0f : 0.35f;
    auto r = getLocalBounds().toFloat().reduced (3.0f);
    const float rad = jmin (10.0f, r.getHeight() * 0.32f);

    Path box; box.addRoundedRectangle (r, rad);
    if (! quiet || on || over)
    {
        const auto base = down ? Colour (0xff060609) : Colour (0xff15151c);
        g.setGradientFill (ColourGradient::vertical (base.brighter (over ? 0.12f : 0.04f), r.getY(), Colour (0xff08080c), r.getBottom()));
        g.fillPath (box);
        if (on || primary) { g.setColour (col::pink.withAlpha ((primary ? 0.16f : 0.11f) * dim)); g.fillPath (box); }
        if (on || primary) glowStroke (g, box, col::pinkHot.withMultipliedAlpha (dim), 1.3f, over ? 1.3f : 0.9f);
        else { g.setColour (col::pink.withAlpha ((over ? 0.75f : 0.38f) * dim)); g.strokePath (box, PathStrokeType (1.0f)); }
    }

    const auto text = ((on || primary) ? Colours::white : (over ? Colour (0xfff2dfeb) : Colour (0xffcbc3d0))).withMultipliedAlpha (dim);
    auto content = r.reduced (8.0f, 0.0f);
    if (led)
    {
        auto dot = Rectangle<float> (6.5f, 6.5f).withCentre ({ content.getX() + 5.0f, r.getCentreY() });
        if (on) for (float e : { 5.0f, 3.0f, 1.5f }) { g.setColour (col::pink.withAlpha (0.16f)); g.fillEllipse (dot.expanded (e)); }
        g.setColour (on ? Colour (0xffff7cc4) : Colour (0xff3a2030)); g.fillEllipse (dot);
        content.removeFromLeft (14.0f);
    }
    const auto label = getButtonText();
    if (icon != Icon::none)
    {
        const float s = jmin (r.getHeight() * 0.42f, 18.0f);
        const auto iconArea = label.isEmpty() ? r.withSizeKeepingCentre (s, s)
                                              : content.removeFromLeft (s).withSizeKeepingCentre (s, s);
        g.setColour ((quiet && ! over ? col::label : col::pinkHot).withMultipliedAlpha (dim));
        g.fillPath (iconPath (icon, iconArea));
        content.removeFromLeft (6.0f);
    }
    if (label.isNotEmpty())
    {
        g.setColour (text);
        g.setFont (uiFont (jlimit (11.0f, 13.5f, r.getHeight() * 0.40f)).withExtraKerningFactor (0.03f));
        g.drawFittedText (label, content.toNearestInt(), icon != Icon::none ? Justification::centredLeft : Justification::centred, 1, 0.75f);
    }
}

//==============================================================================
Knob::Knob (const String& name) : Slider (RotaryHorizontalVerticalDrag, NoTextBox)
{
    setName (name);
    setTitle (name);
    setMouseDragSensitivity (220);
}
void Knob::paint (Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    auto value = r.removeFromBottom (15.0f), label = r.removeFromBottom (15.0f);
    const float d = jmin (r.getWidth(), r.getHeight()) - 4.0f;
    const auto c = r.getCentre();
    const float R = d * 0.5f, body = R * 0.72f;
    const float a0 = MathConstants<float>::pi * 1.25f, a1 = MathConstants<float>::pi * 2.75f;
    const float a = a0 + (float) valueToProportionOfLength (getValue()) * (a1 - a0);
    const bool over = isMouseOverOrDragging();
    const float dim = isEnabled() ? 1.0f : 0.35f;

    Path track; track.addCentredArc (c.x, c.y, R - 3, R - 3, 0, a0, a1, true);
    g.setColour (Colour (0xff2b1523)); g.strokePath (track, PathStrokeType (3.0f, PathStrokeType::curved, PathStrokeType::rounded));

    const float from = getMinimum() < 0 && getMaximum() == -getMinimum() ? (a0 + a1) * 0.5f : a0;
    if (std::abs (a - from) > 0.01f)
    {
        Path arc; arc.addCentredArc (c.x, c.y, R - 3, R - 3, 0, jmin (from, a), jmax (from, a), true);
        glowStroke (g, arc, col::pinkHot.withMultipliedAlpha (dim), 3.0f, over ? 1.6f : 1.1f);
    }

    g.setColour (Colours::black.withAlpha (0.5f)); g.fillEllipse (Rectangle<float> (body * 2, body * 2).withCentre (c.translated (0, 2.0f)));
    auto disc = Rectangle<float> (body * 2, body * 2).withCentre (c);
    g.setGradientFill (ColourGradient::vertical (Colour (0xff2a2a35), disc.getY(), Colour (0xff09090d), disc.getBottom()));
    g.fillEllipse (disc);
    g.setGradientFill (ColourGradient::vertical (Colour (0xff1b1b23), disc.getY(), Colour (0xff101016), disc.getBottom()));
    g.fillEllipse (disc.reduced (2.0f));
    g.setColour (col::pink.withAlpha ((over ? 0.6f : 0.28f) * dim)); g.drawEllipse (disc.reduced (0.5f), 1.0f);

    Path ptr; ptr.startNewSubPath (c.getPointOnCircumference (body * 0.48f, a)); ptr.lineTo (c.getPointOnCircumference (body * 0.80f, a));
    glowStroke (g, ptr, Colour (0xffff7cc4).withMultipliedAlpha (dim), 2.4f, 0.9f);

    g.setColour (col::label.withMultipliedAlpha (dim));
    drawSpaced (g, getName(), label, uiFont (10.5f), 0.06f, Justification::centred);
    g.setColour (col::pinkHot.withMultipliedAlpha (dim));
    drawSpaced (g, getTextFromValue (getValue()), value, uiFont (12.5f), 0.0f, Justification::centred);
}
}
