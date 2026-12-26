#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

namespace lyrix
{
#if JUCE_ANDROID
constexpr bool onAndroid = true;
#else
constexpr bool onAndroid = false;
#endif

namespace col
{
    const juce::Colour bg        { 0xff0a0a0f };
    const juce::Colour panel     { 0xff121219 };
    const juce::Colour panelHi   { 0xff1a1a23 };
    const juce::Colour edge      { 0xff262630 };
    const juce::Colour pink      { 0xffff1493 };
    const juce::Colour pinkHot   { 0xffff2e9e };
    const juce::Colour pinkDeep  { 0xff94115a };
    const juce::Colour label     { 0xffa9a3b0 };
}

enum class Icon { none, prev, next, play, pause, stop, expand, shrink, gear, up, down, minus, plus, left, right };
juce::Path iconPath (Icon, juce::Rectangle<float>);
juce::Font uiFont (float height, bool bold = false);
void glowStroke (juce::Graphics&, const juce::Path&, juce::Colour, float width, float amount);
void drawPanel (juce::Graphics&, juce::Rectangle<float>, float radius = 14.0f);
void drawSpaced (juce::Graphics&, const juce::String&, juce::Rectangle<float>, const juce::Font&, float tracking, juce::Justification);

class Look final : public juce::LookAndFeel_V4
{
public:
    Look();
    juce::Typeface::Ptr getTypefaceForFont (const juce::Font&) override;
    void drawPopupMenuBackgroundWithOptions (juce::Graphics&, int, int, const juce::PopupMenu::Options&) override;
    void drawPopupMenuItem (juce::Graphics&, const juce::Rectangle<int>&, bool, bool, bool, bool, bool,
                            const juce::String&, const juce::String&, const juce::Drawable*, const juce::Colour*) override;
    juce::Font getPopupMenuFont() override { return uiFont (15.0f); }
    void getIdealPopupMenuItemSize (const juce::String&, bool, int, int&, int&) override;
    void drawTextEditorOutline (juce::Graphics&, int, int, juce::TextEditor&) override;
    void fillTextEditorBackground (juce::Graphics&, int, int, juce::TextEditor&) override;
    void drawScrollbar (juce::Graphics&, juce::ScrollBar&, int, int, int, int, bool, int, int, bool, bool) override;
};

/** Black key with a pink edge. Toggles carry an LED. */
class PinkButton final : public juce::Button
{
public:
    PinkButton (const juce::String& label, Icon i = Icon::none) : Button (label), icon (i) { setButtonText (label); }
    Icon icon; bool led = false, primary = false, quiet = false;
    void paintButton (juce::Graphics&, bool over, bool down) override;
};

/** Knob with a glowing arc, its name and its value. Double-click resets it. */
class Knob final : public juce::Slider
{
public:
    explicit Knob (const juce::String& name);
    void paint (juce::Graphics&) override;
};
}
