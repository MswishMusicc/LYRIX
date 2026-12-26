#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <vector>

namespace lyrix
{
struct Word
{
    juce::String text;
    double stamp = -1.0;            // explicit <mm:ss.xx> time, or -1
    double start = 0.0, end = 0.0;  // resolved
    double weight = 1.0;            // syllable estimate, used to share a line's time
};

struct Line
{
    juce::String text, section;
    bool   gapBefore   = false;
    double time        = -1.0;      // explicit [mm:ss.xx] time, or -1
    double explicitEnd = -1.0;      // from an empty timed line
    std::vector<Word> words;
    double start = 0.0, end = 0.0;  // resolved
    bool isTimed() const { return time >= 0.0; }
};

/** Lyrics plus timing. Reads plain text, LRC, enhanced (word-timed) LRC and SRT. */
class Lyrics
{
public:
    std::vector<Line> lines;

    static Lyrics parse (const juce::String& text);
    static juce::String srtToLrc (const juce::String& srt);
    static bool looksLikeSrt (const juce::String&);
    juce::String toText() const;

    /** Works out a start and end for every line and word.
        Lines without a timestamp are spread evenly; ignoreTimes spreads all of them. */
    void resolve (double secondsPerLine, bool ignoreTimes);

    int    lineAt (double t) const;                 // -1 before the first line
    double lineProgress (int line, double t) const; // 0..1 towards the next line
    double duration() const { return lines.empty() ? 0.0 : lines.back().end; }
    bool   anyTimed() const;

    static juce::String formatTime (double seconds, bool hundredths);
    static double syllables (const juce::String& word);
};

struct Song
{
    juce::String title { "Untitled" };
    juce::String text;
    juce::String audioPath;
    double hostStart = 0.0;   // DAW timeline position where this song begins
    Lyrics lyrics;
    void setText (const juce::String& t) { text = t; lyrics = Lyrics::parse (t); }
};
}
