#include "LyricView.h"

namespace lyrix
{
using namespace juce;
static constexpr float kFocus = 0.45f;   // height of the current line in the window
static constexpr float kGrow  = 0.20f;   // how much larger the current line is

LyricView::LyricView (Processor& p) : proc (p)
{
    setOpaque (false);
    setTitle ("Lyrics");
    vblank = std::make_unique<VBlankAttachment> (this, [this]
    {
        const double t = Time::getMillisecondCounterHiRes() * 0.001;
        const double dt = lastTime > 0 ? jlimit (0.0, 0.1, t - lastTime) : 0.016;
        lastTime = t;
        advance (dt);
    });
}

float LyricView::sideX (float w) const
{
    return proc.value ("left") > 0.5f ? margin : ((float) getWidth() - w) * 0.5f;
}

void LyricView::layout()
{
    dirty = false;
    seenVersion = proc.songVersion();
    const auto& lines = proc.song().lyrics.lines;
    const float w = (float) getWidth(), h = (float) getHeight();
    if (w < 40 || h < 40) return;

    const float fit = jlimit (0.52f, 2.4f, jmin (h / 470.0f, w / 860.0f));
    fontPx = proc.value ("size") * fit;
    rowHeight = fontPx * 1.16f;
    margin = jlimit (22.0f, 90.0f, w * 0.055f);
    const float maxW = (w - margin * 2.0f) / (1.0f + kGrow);
    const float gap = fontPx * (0.25f + proc.value ("spacing") * 0.016f);
    const auto med = uiFont (fontPx), bold = uiFont (fontPx, true);
    const float space = GlyphArrangement::getStringWidth (bold, "a a") - 2.0f * GlyphArrangement::getStringWidth (bold, "a");
    const float ascent = bold.getAscent();

    std::vector<Block> old; old.swap (blocks);
    float y = 0;
    for (size_t i = 0; i < lines.size(); ++i)
    {
        Block b;
        b.section = lines[i].section.toUpperCase();
        std::vector<float> rowW; float x = 0, xm = 0;
        std::vector<float> mx;
        int row = 0; float widest = 0;
        std::vector<float> rowMed;
        for (auto& word : lines[i].words)
        {
            Piece pc;
            GlyphArrangement gb, gm;
            gb.addLineOfText (bold, word.text, 0, ascent); gb.createPath (pc.bold);
            gm.addLineOfText (med,  word.text, 0, ascent); gm.createPath (pc.medium);
            pc.w = GlyphArrangement::getStringWidth (bold, word.text);
            float wm = GlyphArrangement::getStringWidth (med, word.text);
            if (pc.w > maxW)                                    // one very long word: shrink it to fit
            {
                const auto s = AffineTransform::scale (maxW / pc.w, maxW / pc.w, 0, ascent);
                pc.bold.applyTransform (s); pc.medium.applyTransform (s);
                wm *= maxW / pc.w; pc.w = maxW;
            }
            if (x > 0 && x + pc.w > maxW) { rowW.push_back (x - space); rowMed.push_back (xm - space); x = xm = 0; ++row; }
            pc.x = x; pc.row = row; mx.push_back (xm);
            x += pc.w + space; xm += wm + space;
            b.pieces.push_back (std::move (pc));
        }
        rowW.push_back (x - space); rowMed.push_back (xm - space);
        for (auto v : rowW) widest = jmax (widest, v);

        const bool left = proc.value ("left") > 0.5f;
        for (int r = 0; r <= row; ++r) b.rowY.push_back ((float) r * rowHeight);
        for (size_t k = 0; k < b.pieces.size(); ++k)
        {
            auto& pc = b.pieces[k];
            const auto ry = b.rowY[(size_t) pc.row];
            const float ox = left ? 0.0f : (widest - rowW[(size_t) pc.row]) * 0.5f;
            const float omx = left ? 0.0f : (widest - rowMed[(size_t) pc.row]) * 0.5f;
            pc.x += ox;
            b.bold.addPath (pc.bold, AffineTransform::translation (pc.x, ry));
            b.medium.addPath (pc.medium, AffineTransform::translation (mx[k] + omx, ry));
            pc.bold.clear(); pc.medium.clear();
        }
        b.width = widest;
        b.height = (float) (row + 1) * rowHeight;
        if (i < old.size()) { b.active = old[i].active; b.opacity = old[i].opacity; }

        if (i > 0)
        {
            y += gap;
            if (lines[i].gapBefore) y += fontPx * 0.55f;
        }
        const float label = b.section.isNotEmpty() ? fontPx * 0.72f : 0.0f;
        y += descending() ? 0.0f : label;
        b.centre = y + b.height * 0.5f;
        y += b.height + (descending() ? label : 0.0f);
        blocks.push_back (std::move (b));
    }
}

static void boxBlur (Image& img, int radius)
{
    Image::BitmapData d (img, Image::BitmapData::readWrite);
    const int w = d.width, h = d.height;
    std::vector<uint8> tmp ((size_t) jmax (w, h));
    auto pass = [&] (uint8* p, int n, int stride)
    {
        int sum = 0; const int win = radius * 2 + 1;
        for (int i = -radius; i <= radius; ++i) sum += (i >= 0 && i < n) ? p[i * stride] : 0;
        for (int i = 0; i < n; ++i)
        {
            tmp[(size_t) i] = (uint8) (sum / win);
            const int a = i + radius + 1, b = i - radius;
            sum += (a < n ? p[a * stride] : 0) - (b >= 0 ? p[b * stride] : 0);
        }
        for (int i = 0; i < n; ++i) p[i * stride] = tmp[(size_t) i];
    };
    for (int k = 0; k < 3; ++k)
    {
        for (int y = 0; y < h; ++y) pass (d.getLinePointer (y), w, d.pixelStride);
        for (int x = 0; x < w; ++x) pass (d.getPixelPointer (x, 0), h, d.lineStride);
    }
}

// The neon halo is blurred once at low resolution, then reused every frame.
void LyricView::makeGlow (Block& b)
{
    const float div = jmax (2.0f, fontPx / 14.0f), pad = fontPx * 0.8f;
    b.glowScale = div;
    b.glowAt = { -pad, -pad };
    const int w = jmax (1, roundToInt ((b.width + pad * 2) / div)), h = jmax (1, roundToInt ((b.height + pad * 2) / div));
    b.glow = Image (Image::SingleChannel, w, h, true, SoftwareImageType());
    {
        Graphics g (b.glow);
        g.addTransform (AffineTransform::translation (pad, pad).scaled (1.0f / div));
        g.setColour (Colours::white);
        g.fillPath (b.bold);
        g.strokePath (b.bold, PathStrokeType (fontPx * 0.05f));
    }
    boxBlur (b.glow, 2);
}

float LyricView::targetScroll() const
{
    if (blocks.empty()) return 0;
    const int last = (int) blocks.size() - 1;
    if (proc.isTapping()) return blocks[(size_t) jlimit (0, last, proc.tapIndex())].centre;
    const int a = proc.activeLine();
    if (a < 0) return blocks[0].centre;
    const auto& b = blocks[(size_t) jmin (a, last)];
    if (proc.mode() == SyncMode::autoScroll && a < last)     // teleprompter: never stops moving
        return b.centre + (blocks[(size_t) a + 1].centre - b.centre) * (float) proc.song().lyrics.lineProgress (a, proc.lyricTime());
    return b.centre;
}

void LyricView::settle()
{
    advance (0.0);
    scroll = targetScroll();
    browse = 0;
    for (int i = 0; i < 400; ++i) advance (0.03);
}

void LyricView::advance (double dt)
{
    String key;
    for (auto* id : { "size", "spacing", "left", "direction" }) key << proc.value (id) << "|";
    if (key != lookKey) { lookKey = key; dirty = true; }
    if (dirty || seenVersion != proc.songVersion())
    {
        const float before = fontPx;
        layout();
        if (before > 0 && std::abs (before - fontPx) > 0.01f) scroll *= fontPx / before;
        lastFrame.clear();
    }
    if (blocks.empty()) { if (lastFrame != "empty") { lastFrame = "empty"; repaint(); } return; }

    const float target = targetScroll();
    // Smoothness sets the glide time: snappy at 0%, long and floating at 100%.
    const double tau = proc.mode() == SyncMode::autoScroll ? 0.05 : 0.05 + 0.0040 * proc.value ("smooth");
    const double k = 1.0 - std::exp (-dt / tau);
    scroll += (target - scroll) * k;
    if (std::abs (target - scroll) < 0.05) scroll = target;

    if (browse != 0 && ! dragging)
    {
        browseHold -= dt;
        if (browseHold <= 0) { browse *= std::exp (-dt / 0.18); if (std::abs (browse) < 0.3) browse = 0; }
    }

    const int active = proc.isTapping() ? proc.tapIndex() - 1 : proc.activeLine();
    const double kf = 1.0 - std::exp (-dt / 0.09);
    double sum = 0;
    for (size_t i = 0; i < blocks.size(); ++i)
    {
        auto& b = blocks[i];
        const bool isActive = (int) i == active;
        const float op = isActive ? 1.0f : ((int) i < active ? 0.40f : 0.70f);
        b.active += (float) (((isActive ? 1.0 : 0.0) - b.active) * kf);
        b.opacity += (float) ((op - b.opacity) * kf);
        if (std::abs (b.active - (isActive ? 1.0f : 0.0f)) < 0.002f) b.active = isActive ? 1.0f : 0.0f;
        if (std::abs (b.opacity - op) < 0.002f) b.opacity = op;
        sum += (b.active + b.opacity * 3.0) * (double) (i + 1);
    }

    // Only repaint when the picture would differ.
    String frame;
    frame << String (scroll + browse, 1) << "|" << String (sum, 3) << "|" << active << "|" << proc.value ("glow") << proc.value ("mirror")
          << proc.value ("karaoke") << proc.value ("countin") << proc.tapIndex() << getWidth() << "x" << getHeight();
    if (proc.isPlaying() && (proc.value ("karaoke") > 0.5f || proc.value ("countin") > 0.5f)) frame << String (proc.lyricTime(), 2);
    else if (! proc.isPlaying()) frame << String (proc.lyricTime(), 2);
    if (frame != lastFrame) { lastFrame = frame; repaint(); }
}

void LyricView::drawBlock (Graphics& g, Block& b, int index, float y)
{
    const float s = 1.0f + kGrow * b.active;
    const float x = sideX (b.width);
    const float anchorX = proc.value ("left") > 0.5f ? 0.0f : b.width * 0.5f;
    const auto place = AffineTransform::scale (s, s, anchorX, b.height * 0.5f).translated (x, y - b.height * 0.5f);
    const float glow = proc.value ("glow") * 0.01f;

    if (b.section.isNotEmpty())
    {
        const float fh = jlimit (10.0f, 26.0f, fontPx * 0.32f);
        const auto font = uiFont (fh, true).withExtraKerningFactor (0.22f);
        const float ly = y - b.height * 0.5f * s - fh * 1.55f;
        g.setColour (col::pink.withAlpha (0.62f * jmax (0.55f, b.opacity)));
        g.setFont (font);
        g.drawText (b.section, Rectangle<float> (margin, ly, (float) getWidth() - margin * 2, fh * 1.4f),
                    proc.value ("left") > 0.5f ? Justification::centredLeft : Justification::centred);
    }

    Graphics::ScopedSaveState save (g);
    g.addTransform (place);

    const bool karaoke = proc.value ("karaoke") > 0.5f && proc.mode() != SyncMode::manual && ! proc.isTapping();
    if (glow > 0.0f && b.glow.isNull()) makeGlow (b);
    auto halo = [&] (float alpha)
    {
        if (glow <= 0.0f) return;
        const auto t = AffineTransform::scale (b.glowScale).translated (b.glowAt.x, b.glowAt.y);
        // Full strength lays the halo down twice, for a brighter core.
        for (float a = alpha * glow * 1.7f; a > 0.01f; a -= 1.0f)
        {
            g.setColour (col::pink.withAlpha (jmin (1.0f, a)));
            g.drawImageTransformed (b.glow, t, true);
        }
    };

    const auto plain = col::pink.withAlpha (b.opacity);
    if (b.active < 1.0f)
    {
        halo (b.opacity * 0.34f * (1.0f - b.active));
        g.setColour (plain.withMultipliedAlpha (1.0f - b.active)); g.fillPath (b.medium);
    }
    if (b.active > 0.0f)
    {
        if (! karaoke)
        {
            halo (b.active);
            g.setColour (col::pinkHot.withAlpha (b.active)); g.fillPath (b.bold);
        }
        else
        {
            halo (b.active * 0.40f);
            g.setColour (Colour (0xffb8166e).withAlpha (b.active)); g.fillPath (b.bold);

            const auto& words = proc.song().lyrics.lines[(size_t) index].words;
            const double t = proc.lyricTime();
            RectangleList<float> sung;
            const float pad = fontPx;
            float edge = 0; int edgeRow = -1;
            for (size_t k = 0; k < jmin (words.size(), b.pieces.size()); ++k)
            {
                if (t < words[k].start) break;
                const double len = words[k].end - words[k].start;
                const float part = len > 0 ? (float) jlimit (0.0, 1.0, (t - words[k].start) / len) : 1.0f;
                edge = b.pieces[k].x + b.pieces[k].w * part; edgeRow = b.pieces[k].row;
            }
            for (int r = 0; r <= edgeRow; ++r)
            {
                const float top = r == 0 ? -pad : b.rowY[(size_t) r];
                const float bottom = r + 1 == (int) b.rowY.size() ? b.height + pad : b.rowY[(size_t) r] + rowHeight;
                sung.addWithoutMerging ({ -pad, top, (r == edgeRow ? edge : b.width + pad) + pad, bottom - top });
            }
            if (! sung.isEmpty())
            {
                // The halo fades out across the singing point instead of stopping dead.
                constexpr int steps = 8;
                const float soft = fontPx * 0.9f, slice = soft / (float) steps;
                for (int s0 = 0; s0 <= steps; ++s0)
                {
                    Graphics::ScopedSaveState clip (g);
                    Path region;
                    for (int r = 0; r < sung.getNumRectangles(); ++r)
                    {
                        const auto full = sung.getRectangle (r);
                        const bool last = r == edgeRow;
                        const float x0 = edge - soft * 0.5f + slice * (float) (s0 - 1);
                        if (s0 == 0) region.addRectangle (last ? full.withRight (edge - soft * 0.5f) : full);
                        else if (last) region.addRectangle (Rectangle<float> (x0, full.getY(), slice, full.getHeight()));
                    }
                    g.reduceClipRegion (region);
                    halo (b.active * 0.9f * (1.0f - (float) s0 / (float) (steps + 1)));
                }
                Graphics::ScopedSaveState clip (g);
                Path region; for (auto& r : sung) region.addRectangle (r);
                g.reduceClipRegion (region);
                g.setColour (Colour (0xffff4fae).withAlpha (b.active)); g.fillPath (b.bold);
            }
        }
    }
}

void LyricView::paint (Graphics& g)
{
    if (dirty || seenVersion != proc.songVersion()) layout();
    const float w = (float) getWidth(), h = (float) getHeight();
    if (blocks.empty())
    {
        g.setColour (col::pinkHot.withAlpha (0.9f)); g.setFont (uiFont (jmin (26.0f, w * 0.055f), true));
        g.drawText ("No lyrics yet", 0, (int) (h * 0.5f) - 34, (int) w, 32, Justification::centred);
        g.setColour (col::label); g.setFont (uiFont (jmin (15.0f, w * 0.036f)));
        g.drawText ("Open EDIT, then paste your words or import a file.", 0, (int) (h * 0.5f) + 4, (int) w, 24, Justification::centred);
        return;
    }

    Graphics::ScopedSaveState save (g);
    if (proc.value ("mirror") > 0.5f) g.addTransform (AffineTransform::scale (-1.0f, 1.0f, w * 0.5f, 0));

    const float focus = h * kFocus, dir = descending() ? -1.0f : 1.0f;
    const float at = (float) (scroll + browse);
    for (int pass = 0; pass < 2; ++pass)           // the current line goes on top
        for (size_t i = 0; i < blocks.size(); ++i)
        {
            auto& b = blocks[i];
            if ((b.active > 0.5f) != (pass == 1)) continue;
            const float y = focus + (b.centre - at) * dir;
            if (y + b.height < -rowHeight || y - b.height > h + rowHeight) continue;
            drawBlock (g, b, (int) i, y);
        }

    // Count-in: three dots go out over the last three seconds of a gap
    if (proc.value ("countin") > 0.5f && proc.isPlaying() && ! proc.isTapping() && proc.mode() != SyncMode::autoScroll)
    {
        const auto& ls = proc.song().lyrics.lines;
        const double t = proc.lyricTime();
        const int next = proc.activeLine() + 1;
        if (next < (int) ls.size())
        {
            const double free = ls[(size_t) next].start - (next > 0 ? ls[(size_t) next - 1].end : -10.0);
            const double left = ls[(size_t) next].start - t;
            if (free > 3.4 && left > 0 && left <= 3.0)
            {
                const auto& b = blocks[(size_t) next];
                const float y = focus + (b.centre - at) * dir;
                const float d = jlimit (7.0f, 18.0f, fontPx * 0.22f), step = d * 2.1f;
                const float x0 = jmax (step * 0.5f, sideX (b.width) - step * 3.2f);
                const bool room = sideX (b.width) - step * 3.2f > 4.0f;
                const float cy = room ? y : y + (b.height * 0.5f + d * 1.2f);
                const float sx = room ? x0 : w * 0.5f - step;
                for (int i = 0; i < 3; ++i)
                {
                    const bool lit = left > (double) i;
                    auto dot = Rectangle<float> (d, d).withCentre ({ sx + step * (float) i, cy });
                    if (lit) { g.setColour (col::pink.withAlpha (0.2f)); g.fillEllipse (dot.expanded (d * 0.45f)); g.fillEllipse (dot.expanded (d * 0.2f)); }
                    g.setColour (lit ? Colour (0xffff4fae) : col::pinkDeep.withAlpha (0.5f)); g.fillEllipse (dot);
                }
            }
        }
    }

    // Lines melt into the background at the top and bottom
    const float fade = h * 0.17f;
    const auto bg = findColour (ResizableWindow::backgroundColourId);
    g.setGradientFill (ColourGradient::vertical (bg, 0, bg.withAlpha (0.0f), fade));
    g.fillRect (0.0f, 0.0f, w, fade);
    g.setGradientFill (ColourGradient::vertical (bg.withAlpha (0.0f), h - fade, bg, h));
    g.fillRect (0.0f, h - fade, w, fade + 1.0f);
}

//==============================================================================
int LyricView::blockAt (float y) const
{
    const float dir = descending() ? -1.0f : 1.0f;
    for (size_t i = 0; i < blocks.size(); ++i)
    {
        const float by = (float) getHeight() * kFocus + (blocks[i].centre - (float) (scroll + browse)) * dir;
        if (std::abs (y - by) < blocks[i].height * 0.5f + fontPx * 0.25f) return (int) i;
    }
    return -1;
}

void LyricView::mouseDown (const MouseEvent& e)
{
    if (onTouch) onTouch();
    lastDragY = e.position.y; dragging = false;
    if (proc.isTapping()) proc.tap();              // on the way down, so the timing is tight
}
void LyricView::mouseDrag (const MouseEvent& e)
{
    if (proc.isTapping() || blocks.empty()) return;
    if (! dragging && e.getDistanceFromDragStart() < 8) return;
    dragging = true;
    const double lo = blocks.front().centre - scroll, hi = blocks.back().centre - scroll;
    browse = jlimit (jmin (lo, hi), jmax (lo, hi), browse - (e.position.y - lastDragY) * (descending() ? -1.0 : 1.0));
    lastDragY = e.position.y; browseHold = 2.5;
}
void LyricView::mouseUp (const MouseEvent& e)
{
    if (dragging) { dragging = false; return; }
    if (proc.isTapping() || lastTap + 60 > Time::getMillisecondCounter()) return;
    lastTap = Time::getMillisecondCounter();
    if (proc.mode() == SyncMode::manual) proc.step (e.position.x < (float) getWidth() * 0.3f ? -1 : 1);
    else if (proc.canSeek())
        if (const int i = blockAt (e.position.y); i >= 0) { proc.goToLine (i); browse = 0; }
}
void LyricView::mouseWheelMove (const MouseEvent&, const MouseWheelDetails& d)
{
    if (blocks.empty()) return;
    const double lo = blocks.front().centre - scroll, hi = blocks.back().centre - scroll;
    browse = jlimit (jmin (lo, hi), jmax (lo, hi), browse - d.deltaY * 260.0 * (descending() ? -1.0 : 1.0));
    browseHold = 2.5;
}
}
