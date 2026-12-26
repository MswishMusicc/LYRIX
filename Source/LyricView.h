#pragma once
#include "Processor.h"
#include "Look.h"

namespace lyrix
{
/** The scrolling lyrics. */
class LyricView final : public juce::Component
{
public:
    explicit LyricView (Processor&);
    void paint (juce::Graphics&) override;
    void resized() override { dirty = true; }
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

    /** Moves the animation on and repaints if anything changed. */
    void advance (double seconds);
    /** Jumps straight to where the animation is heading. */
    void settle();
    std::function<void()> onTouch;

private:
    struct Piece { float x, w; int row; juce::Path medium, bold; };
    struct Block
    {
        std::vector<Piece> pieces;
        std::vector<float> rowY;
        juce::Path medium, bold;
        juce::Image glow; juce::Point<float> glowAt; float glowScale = 4.0f;
        float centre = 0, height = 0, width = 0;     // centre: position along the scroll
        float active = 0, opacity = 0.7f;
        juce::String section;
    };
    void layout();
    void makeGlow (Block&);
    void drawBlock (juce::Graphics&, Block&, int index, float y);
    float sideX (float w) const;
    float targetScroll() const;
    bool descending() const { return proc.value ("direction") > 0.5f; }
    int  blockAt (float y) const;

    Processor& proc;
    std::vector<Block> blocks;
    bool dirty = true, dragging = false;
    int  seenVersion = -1;
    float fontPx = 40, rowHeight = 50, margin = 60, lastDragY = 0;
    double scroll = 0, browse = 0, browseHold = 0;
    juce::String lookKey, lastFrame;
    juce::uint32 lastTap = 0;
    std::unique_ptr<juce::VBlankAttachment> vblank;
    double lastTime = 0;
};
}
