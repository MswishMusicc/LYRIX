#include "LyricModel.h"

namespace lyrix
{
using juce::String;

// Reads "mm:ss", "mm:ss.xx" or "hh:mm:ss.xx". Returns -1 if it isn't a time.
static double readTime (const String& s)
{
    if (s.isEmpty() || ! s.containsChar (':') || ! juce::CharacterFunctions::isDigit (s[0])
        || ! s.containsOnly ("0123456789:.,"))
        return -1.0;

    auto parts = juce::StringArray::fromTokens (s.replaceCharacter (',', '.'), ":", "");
    double t = 0.0;
    for (auto& p : parts) t = t * 60.0 + p.getDoubleValue();
    return t;
}

double Lyrics::syllables (const String& word)
{
    int groups = 0; bool prev = false;
    const auto w = word.toLowerCase();
    for (auto p = w.getCharPointer(); ! p.isEmpty();)
    {
        const auto c = p.getAndAdvance();
        const bool v = String ("aeiouy").containsChar (c) || c > 0x2e00;
        if (c > 0x2e00 || (v && ! prev)) ++groups;
        prev = v;
    }
    if (groups > 1 && w.endsWithChar ('e') && ! w.endsWith ("le")) --groups;
    return (double) juce::jmax (1, groups);
}

static void addWords (Line& line, const String& body)
{
    double stamp = -1.0;
    String current;
    auto flush = [&]
    {
        if (current.isNotEmpty())
        {
            Word w; w.text = current; w.stamp = stamp; w.weight = Lyrics::syllables (current);
            line.words.push_back (w);
            stamp = -1.0; current.clear();
        }
    };

    for (int i = 0; i < body.length(); ++i)
    {
        const auto c = body[i];
        if (c == '<')
        {
            const int close = body.indexOfChar (i, '>');
            const double t = close > i ? readTime (body.substring (i + 1, close).trim()) : -1.0;
            if (t >= 0.0) { flush(); stamp = t; i = close; continue; }
        }
        if (juce::CharacterFunctions::isWhitespace (c)) flush();
        else current << String::charToString (c);
    }
    flush();
    if (stamp >= 0.0 && ! line.words.empty()) line.explicitEnd = stamp;   // trailing tag closes the line

    juce::StringArray parts;
    for (auto& w : line.words) parts.add (w.text);
    line.text = parts.joinIntoString (" ");
}

Lyrics Lyrics::parse (const String& input)
{
    Lyrics out;
    String section; bool gap = false, repeated = false;
    double offset = 0.0;

    for (auto raw : juce::StringArray::fromLines (input))
    {
        auto s = raw.trim();
        std::vector<double> times;
        bool tagOnly = false;

        while (s.startsWithChar ('['))
        {
            const int close = s.indexOfChar (']');
            if (close < 0) break;
            const auto tag = s.substring (1, close).trim();
            const double t = readTime (tag);
            if (t >= 0.0) { times.push_back (t); s = s.substring (close + 1).trim(); continue; }

            const auto key = tag.upToFirstOccurrenceOf (":", false, false).trim().toLowerCase();
            const bool meta = tag.containsChar (':')
                && juce::StringArray { "ti", "ar", "al", "au", "by", "re", "ve", "length", "offset", "bpm", "la", "#" }.contains (key);
            if (meta)
            {
                if (key == "offset") offset = tag.fromFirstOccurrenceOf (":", false, false).getDoubleValue() / 1000.0;
                tagOnly = true;
            }
            else if (s.substring (close + 1).trim().isEmpty()) { section = tag; tagOnly = true; }
            break;
        }

        if (tagOnly) continue;

        if (s.isEmpty())
        {
            if (! times.empty()) { if (! out.lines.empty()) out.lines.back().explicitEnd = times.front(); }
            else if (! out.lines.empty()) gap = true;
            continue;
        }

        if (times.empty()) times.push_back (-1.0);
        if (times.size() > 1) repeated = true;
        for (auto t : times)
        {
            Line l; l.time = t; l.section = section; l.gapBefore = gap;
            addWords (l, s);
            if (! l.words.empty()) out.lines.push_back (std::move (l));
            section.clear(); gap = false;
        }
    }

    // A positive LRC offset shows the lyrics sooner.
    if (offset != 0.0)
        for (auto& l : out.lines)
        {
            auto shift = [offset] (double& v) { if (v >= 0.0) v = juce::jmax (0.0, v - offset); };
            shift (l.time); shift (l.explicitEnd);
            for (auto& w : l.words) shift (w.stamp);
        }

    if (repeated)
        std::stable_sort (out.lines.begin(), out.lines.end(), [] (const Line& a, const Line& b) { return a.time < b.time; });
    return out;
}

bool Lyrics::looksLikeSrt (const String& s) { return s.contains ("-->"); }

String Lyrics::srtToLrc (const String& srt)
{
    String out, text; double start = -1.0, end = -1.0, lastEnd = -1.0;
    auto flush = [&]
    {
        if (start >= 0.0 && text.isNotEmpty())
        {
            if (lastEnd >= 0.0 && start - lastEnd > 1.0) out << "[" << formatTime (lastEnd, true) << "]\n";
            out << "[" << formatTime (start, true) << "]" << text << "\n";
            lastEnd = end;
        }
        text.clear(); start = -1.0;
    };
    for (auto l : juce::StringArray::fromLines (srt))
    {
        l = l.trim();
        if (l.contains ("-->"))
        {
            text.clear();
            start = readTime (l.upToFirstOccurrenceOf ("-->", false, false).trim());
            end   = readTime (l.fromFirstOccurrenceOf ("-->", false, false).trim().upToFirstOccurrenceOf (" ", false, false));
        }
        else if (l.isEmpty()) flush();
        else if (start >= 0.0) text << (text.isEmpty() ? "" : " ") << l;
    }
    flush();
    return out;
}

String Lyrics::formatTime (double s, bool hundredths)
{
    const auto cs = (juce::int64) std::llround (juce::jmax (0.0, s) * 100.0);
    const auto whole = cs / 100;
    auto r = String (whole / 60).paddedLeft ('0', hundredths ? 2 : 1) + ":" + String (whole % 60).paddedLeft ('0', 2);
    if (hundredths) r << "." << String (cs % 100).paddedLeft ('0', 2);
    return r;
}

String Lyrics::toText() const
{
    String out;
    for (size_t i = 0; i < lines.size(); ++i)
    {
        auto& l = lines[i];
        if (l.gapBefore && i > 0) out << "\n";
        if (l.section.isNotEmpty()) out << "[" << l.section << "]\n";
        if (l.isTimed()) out << "[" << formatTime (l.time, true) << "]";
        bool first = true;
        for (auto& w : l.words)
        {
            if (! first) out << " ";
            if (w.stamp >= 0.0) out << "<" << formatTime (w.stamp, true) << ">";
            out << w.text; first = false;
        }
        out << "\n";
        if (l.explicitEnd >= 0.0) out << "[" << formatTime (l.explicitEnd, true) << "]\n";
    }
    return out;
}

bool Lyrics::anyTimed() const
{
    for (auto& l : lines) if (l.isTimed()) return true;
    return false;
}

void Lyrics::resolve (double spl, bool ignoreTimes)
{
    const int n = (int) lines.size();
    if (n == 0) return;
    const bool even = ignoreTimes || ! anyTimed();

    if (even)
    {
        for (int i = 0; i < n; ++i) lines[(size_t) i].start = i * spl;
    }
    else
    {
        int prev = -1;
        for (int i = 0; i < n; ++i)
        {
            if (! lines[(size_t) i].isTimed()) continue;
            const double t = lines[(size_t) i].time;
            if (prev < 0)
            {
                const double step = i > 0 ? juce::jmin (spl, t / i) : 0.0;
                for (int k = 0; k < i; ++k) lines[(size_t) k].start = t - (i - k) * step;
            }
            else
            {
                const double a = lines[(size_t) prev].start;
                for (int k = prev + 1; k < i; ++k)
                    lines[(size_t) k].start = a + (t - a) * (k - prev) / (double) (i - prev);
            }
            lines[(size_t) i].start = t;
            prev = i;
        }
        for (int k = prev + 1; k < n; ++k)
            lines[(size_t) k].start = lines[(size_t) prev].start + (k - prev) * spl;
        for (int i = 1; i < n; ++i)
            lines[(size_t) i].start = juce::jmax (lines[(size_t) i].start, lines[(size_t) i - 1].start);
    }

    for (int i = 0; i < n; ++i)
    {
        auto& l = lines[(size_t) i];
        double weight = 0.0;
        for (auto& w : l.words) weight += w.weight;

        // Cap a line's sung length so karaoke doesn't crawl through an instrumental break.
        const double sung = juce::jmax (1.5, weight * 0.9);
        const double next = i + 1 < n ? lines[(size_t) i + 1].start : l.start + juce::jmax (spl, 1.0);
        l.end = juce::jmin (next, l.start + sung);
        if (! even && l.explicitEnd > l.start) l.end = juce::jmin (next, l.explicitEnd);

        // Words: stamped ones are fixed, the rest share the space between them.
        const size_t m = l.words.size();
        size_t a = 0; double t0 = l.start;
        while (a < m)
        {
            size_t b = a + 1;
            while (b < m && (even || l.words[b].stamp < 0.0)) ++b;
            if (! even && l.words[a].stamp >= 0.0) t0 = juce::jlimit (t0, juce::jmax (t0, next), l.words[a].stamp);
            const double t1 = b < m ? juce::jmax (t0, l.words[b].stamp) : juce::jmax (t0, l.end);
            double sum = 0.0; for (size_t k = a; k < b; ++k) sum += l.words[k].weight;
            double t = t0;
            for (size_t k = a; k < b; ++k)
            {
                l.words[k].start = t;
                t += (t1 - t0) * l.words[k].weight / sum;
                l.words[k].end = t;
            }
            t0 = t1; a = b;
        }
    }
}

int Lyrics::lineAt (double t) const
{
    auto it = std::upper_bound (lines.begin(), lines.end(), t + 1.0e-6, [] (double v, const Line& l) { return v < l.start; });
    return (int) (it - lines.begin()) - 1;
}

double Lyrics::lineProgress (int i, double t) const
{
    if (i < 0 || i >= (int) lines.size()) return 0.0;
    const auto& l = lines[(size_t) i];
    const double next = i + 1 < (int) lines.size() ? lines[(size_t) i + 1].start : l.end;
    return next > l.start ? juce::jlimit (0.0, 1.0, (t - l.start) / (next - l.start)) : 1.0;
}
}
