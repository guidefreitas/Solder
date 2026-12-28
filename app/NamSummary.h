// What the Train NAM window shows when a model is finished: how close the .nam file is to the amp it learned.
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "../plugin/Theme.h"

class NamSummary : public juce::Component, public juce::SettableTooltipClient
{
public:
    // Amp in neutral chalk, the two networks in a colour pair that stays apart for colour-blind readers
    const juce::Colour screen { 0xff14211c }, gridLine { 0xff274036 }, ampC { theme::chalk }, fullC { 0xffc98a1a }, liteC { 0xff3987e5 };
    void setReport (const juce::var& v) { rep = v; repaint(); }
    static juce::String verdict (double esr) { return esr < 0.01 ? "excellent" : esr < 0.035 ? "good" : esr < 0.1 ? "usable" : "rough"; }

    void mouseMove (const juce::MouseEvent& e) override { hover = e.getPosition(); repaint(); }
    void mouseExit (const juce::MouseEvent&) override { hover = { -1, -1 }; repaint(); }

    void paint (juce::Graphics& g) override
    {
        if (! rep.isObject()) return;
        auto r = getLocalBounds(); auto& models = *rep["models"].getArray();
        // Headline
        const double esr = models[0]["clips"][0]["esr"]; auto top = r.removeFromTop (54);
        g.setColour (theme::chalk); g.setFont (theme::font (20, 600)); g.drawText (rep["name"].toString() + ": " + pct (esr) + " error, " + verdict (esr), top.removeFromTop (28), juce::Justification::centredLeft, true);
        g.setColour (theme::chalkDim); g.setFont (theme::font (14.5f)); g.drawText ("Measured by playing the finished file and the amp side by side on " + juce::String (rep["clips"][0].toString() == "Guitar riff" ? "a guitar riff the training never used." : "playing the training never used."), top.removeFromTop (20), juce::Justification::centredLeft, true);
        auto left = r.removeFromLeft (r.getWidth() * 47 / 100); r.removeFromLeft (20);
        table (g, left, models); auto upper = r.removeFromTop (r.getHeight() * 55 / 100); auto a = upper.removeFromTop (upper.getHeight() / 2);
        for (int i = 0; i < 2; ++i) wave (g, (i ? upper : a).withTrimmedBottom (8), rep["waves"][i]);
        overTime (g, r, models);
    }

private:
    static juce::String pct (double v) { return juce::String (100 * v, v < 0.001 ? 3 : v < 0.1 ? 2 : 1) + "%"; }
    static juce::String sdb (double v, int d = 2) { return (v >= 0 ? "+" : juce::String::fromUTF8 ("\xe2\x88\x92")) + juce::String (std::abs (v), d) + " dB"; }

    void table (juce::Graphics& g, juce::Rectangle<int> r, juce::Array<juce::var>& m)
    {
        const int c1 = r.getWidth() - 190, w = 92; auto row = [&] (const juce::String& n, const juce::String& a, const juce::String& b, bool strong = false, juce::Colour ca = theme::chalk)
        {
            auto t = r.removeFromTop (24); g.setColour (strong ? theme::chalk : theme::chalkDim); g.setFont (theme::font (14.5f, strong ? 600 : 400)); g.drawText (n, t.withWidth (c1), juce::Justification::centredLeft, true);
            g.setColour (ca); g.setFont (strong ? theme::font (14.5f, 600) : theme::mono (13)); g.drawText (a, t.getX() + c1, t.getY(), w, 24, juce::Justification::centredRight); g.drawText (b, t.getX() + c1 + w + 4, t.getY(), w, 24, juce::Justification::centredRight);
        };
        auto head = r.removeFromTop (22); g.setFont (theme::font (14.5f, 600)); int x = head.getX() + c1;
        for (int k = 0; k < 2; ++k, x += w + 4) { const juce::String n = m[k]["name"].toString(); g.setColour (k ? liteC : fullC); g.fillRoundedRectangle ((float) x + w - (k ? 38.0f : 41.0f), (float) head.getCentreY() - 1.5f, 12, 3, 1); g.setColour (theme::chalk); g.drawText (n, x, head.getY(), w, 22, juce::Justification::centredRight); }
        g.setColour (theme::line); g.drawHorizontalLine (r.getY(), (float) r.getX(), (float) r.getRight()); r.removeFromTop (3);
        auto f = [&] (const char* key, auto fmt) { return std::pair<juce::String, juce::String> (fmt ((double) m[0]["clips"][0][key]), fmt ((double) m[1]["clips"][0][key])); };
        auto put = [&] (const juce::String& n, std::pair<juce::String, juce::String> v) { row (n, v.first, v.second); };
        auto sec = [&] (const juce::String& t) { r.removeFromTop (6); auto l = r.removeFromTop (20); g.setColour (theme::chalk); g.setFont (theme::font (14.5f, 600)); g.drawText (t, l, juce::Justification::centredLeft); };
        sec ("Error");
        put ("Error energy (ESR)", f ("esr", [] (double v) { return pct (v); })); put ("Error below the signal", f ("error_db", [] (double v) { return juce::String (-v, 1) + " dB"; }));
        put ("Waveform correlation", f ("correlation", [] (double v) { return juce::String (100 * v, 2) + "%"; })); put ("Largest miss, of peak level", f ("peak_error", [] (double v) { return pct (v); }));
        if (rep["clips"].size() > 1) row ("ESR on other unseen playing", pct (m[0]["clips"][1]["esr"]), pct (m[1]["clips"][1]["esr"]));
        sec ("Drift from the amp");
        put ("Overall level", f ("level_db", [] (double v) { return sdb (v); })); put ("Level wander (95% of the time)", f ("drift_db", [] (double v) { return juce::String::fromUTF8 ("\xc2\xb1") + juce::String (v, 2) + " dB"; }));
        put ("Worst level wander", f ("drift_max_db", [] (double v) { return juce::String::fromUTF8 ("\xc2\xb1") + juce::String (v, 2) + " dB"; })); put ("Timing", f ("lag", [] (double v) { return juce::String (std::abs (v) < 0.005 ? 0.0 : v, 2) + " samp."; }));
        sec ("Level by frequency"); auto bands = rep["bands"]; for (int i = 0; i < bands.size(); ++i) row (bands[i].toString(), sdb (m[0]["clips"][0]["bands"][i]), sdb (m[1]["clips"][0]["bands"][i]));
        r.removeFromTop (8); g.setColour (theme::chalkDim); g.setFont (theme::font (13.5f)); const int s = rep["seconds"];
        g.drawFittedText (rep["rounds"].toString() + " rounds in " + (s < 90 ? juce::String (s) + " s" : juce::String (s / 60) + " min " + juce::String (s % 60) + " s") + " with " + rep["engine"].toString() + (rep["device"].toString().containsIgnoreCase ("gpu") || rep["device"].toString() == "mps" ? " on the GPU" : "") + ", " + rep["ms_per_step"].toString() + " ms a step.", r.removeFromTop (34), juce::Justification::topLeft, 2);
    }

    juce::Rectangle<float> frame (juce::Graphics& g, juce::Rectangle<int> r, const juce::String& title, const juce::String& right)
    {
        auto cap = r.removeFromTop (20); g.setColour (theme::chalk); g.setFont (theme::font (14, 600)); g.drawText (title, cap, juce::Justification::centredLeft, true); g.setColour (theme::chalkDim); g.setFont (theme::font (13)); g.drawText (right, cap, juce::Justification::centredRight, true);
        g.setColour (screen); g.fillRect (r); return r.toFloat().reduced (8, 7);
    }
    void legend (juce::Graphics& g, juce::Rectangle<float> p, bool amp)      // drawn on the plot's own top line
    {
        float x = p.getX() + 2; g.setFont (theme::font (12.5f, 500)); auto item = [&] (const char* n, juce::Colour c) { g.setColour (c); g.fillRect (x, p.getY() + 6, 12.0f, 2.5f); g.setColour (theme::chalkDim); g.drawText (n, juce::Rectangle<float> (x + 16, p.getY(), 36, 15), juce::Justification::centredLeft); x += 52; };
        if (amp) item ("Amp", ampC); item ("Full", fullC); item ("Lite", liteC);
    }
    void wave (juce::Graphics& g, juce::Rectangle<int> r, const juce::var& w)
    {
        auto p = frame (g, r, w["title"].toString(), "at " + juce::String ((double) w["at"], 2) + " s, 12 ms shown"); g.setColour (gridLine); g.drawHorizontalLine (juce::roundToInt (p.getCentreY()), p.getX(), p.getRight());
        float pk = 1e-6f; for (auto* k : { "amp", "full", "lite" }) for (auto& v : *w[k].getArray()) pk = juce::jmax (pk, std::abs ((float) v));
        auto draw = [&] (const char* k, juce::Colour c, float th) { auto& a = *w[k].getArray(); juce::Path q; for (int i = 0; i < a.size(); ++i) { const float x = p.getX() + p.getWidth() * (float) i / (float) (a.size() - 1), y = p.getCentreY() - (float) a[i] / pk * p.getHeight() * 0.42f; i ? q.lineTo (x, y) : q.startNewSubPath (x, y); } g.setColour (c); g.strokePath (q, juce::PathStrokeType (th, juce::PathStrokeType::curved)); };
        draw ("amp", ampC.withAlpha (0.9f), 3.4f); draw ("lite", liteC, 1.5f); draw ("full", fullC, 1.5f); legend (g, p, true);
        if (r.contains (hover) && p.contains (hover.toFloat()))
        {
            const int n = w["amp"].size(), i = juce::jlimit (0, n - 1, juce::roundToInt ((hover.x - p.getX()) / p.getWidth() * (float) (n - 1))); const float x = p.getX() + p.getWidth() * (float) i / (float) (n - 1); g.setColour (theme::chalk.withAlpha (0.5f)); g.drawVerticalLine ((int) x, p.getY(), p.getBottom());
            const double a = w["amp"][i]; tip (g, p, x, { "Amp " + juce::String (a, 3), "Full " + juce::String ((double) w["full"][i], 3) + ", off by " + pct (std::abs ((double) w["full"][i] - a) / pk) + " of peak", "Lite " + juce::String ((double) w["lite"][i], 3) + ", off by " + pct (std::abs ((double) w["lite"][i] - a) / pk) + " of peak" });
        }
    }
    void overTime (juce::Graphics& g, juce::Rectangle<int> r, juce::Array<juce::var>& m)
    {
        auto axis = r.removeFromBottom (16); auto p = frame (g, r, "Error through the clip", "dB relative to the amp, lower is better").withTrimmedLeft (26); const float lo = -60, hi = 0; auto Y = [&] (float d) { return p.getY() + p.getHeight() * (hi - juce::jlimit (lo, hi, d)) / (hi - lo); };
        g.setFont (theme::mono (11)); for (int d = 0; d >= -60; d -= 20) { g.setColour (gridLine); g.drawHorizontalLine (juce::roundToInt (Y ((float) d)), p.getX(), p.getRight()); g.setColour (theme::chalkDim); g.drawText (juce::String (d), juce::Rectangle<float> (p.getX() - 28, Y ((float) d) - 7, 24, 14), juce::Justification::centredRight); }
        const int n = m[0]["clips"][0]["time"].size(); const double win = rep["window"]; if (n < 2) return;
        for (int k = 1; k >= 0; --k) { auto& a = *m[k]["clips"][0]["time"].getArray(); juce::Path q; bool pen = false; for (int i = 0; i < n; ++i) { if (a[i].isVoid()) { pen = false; continue; } const float x = p.getX() + p.getWidth() * ((float) i + 0.5f) / (float) n, y = Y ((float) a[i]); pen ? q.lineTo (x, y) : q.startNewSubPath (x, y); pen = true; } g.setColour (k ? liteC : fullC); g.strokePath (q, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved)); }
        g.setColour (theme::chalkDim); g.setFont (theme::mono (11)); for (int s = 0; s <= (int) (n * win); s += 2) g.drawText (juce::String (s) + " s", juce::Rectangle<float> (p.getX() + p.getWidth() * (float) (s / (n * win)) - 20, (float) axis.getY() + 1, 40, 14), juce::Justification::centred);
        legend (g, p, false);
        if (r.contains (hover) && p.contains (hover.toFloat())) { const int i = juce::jlimit (0, n - 1, (int) ((hover.x - p.getX()) / p.getWidth() * (float) n)); auto v = [&] (int k) { auto t = m[k]["clips"][0]["time"][i]; return t.isVoid() ? juce::String ("silent") : juce::String ((double) t, 1) + " dB (" + pct (std::pow (10.0, (double) t / 10)) + ")"; }; const float x = p.getX() + p.getWidth() * ((float) i + 0.5f) / (float) n; g.setColour (theme::chalk.withAlpha (0.5f)); g.drawVerticalLine ((int) x, p.getY(), p.getBottom()); tip (g, p, x, { "At " + juce::String ((i + 0.5) * win, 2) + " s", "Full " + v (0), "Lite " + v (1) }); }
    }
    void tip (juce::Graphics& g, juce::Rectangle<float> p, float x, const juce::StringArray& lines)
    {
        const float w = 190, h = 8 + 15.0f * (float) lines.size(); juce::Rectangle<float> b (x + 10 + w > p.getRight() ? x - 10 - w : x + 10, juce::jmax (p.getY(), p.getCentreY() - h / 2), w, h); g.setColour (theme::enamelLo.withAlpha (0.95f)); g.fillRoundedRectangle (b, 3); g.setColour (theme::line); g.drawRoundedRectangle (b, 3, 1); g.setColour (theme::chalk); g.setFont (theme::font (13));
        for (int i = 0; i < lines.size(); ++i) g.drawText (lines[i], b.reduced (8, 4).withTrimmedTop (15.0f * (float) i).withHeight (15), juce::Justification::centredLeft, true);
    }
    juce::var rep; juce::Point<int> hover { -1, -1 };
};
