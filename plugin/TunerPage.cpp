#include "TunerPage.h"
using namespace solder;

// The reference pitch belongs to the computer, next to the quality setting
static juce::PropertiesFile::Options plain() { juce::PropertiesFile::Options o; o.millisecondsBeforeSaving = -1; return o; }

TunerPage::TunerPage (SolderProcessor& p) : proc (p)
{
    setTitle ("Tuner"); setWantsKeyboardFocus (true); setOpaque (true);
    reference.setRange (430, 450, 1); reference.setTextValueSuffix (" Hz"); reference.setColour (juce::Slider::trackColourId, theme::line); reference.setTitle ("Pitch of A4"); reference.setTooltip ("The pitch everything is tuned to. 440 Hz is standard. Double-click to go back to it."); reference.setDoubleClickReturnValue (true, 440);
    reference.setValue (QualityMode::file().existsAsFile() ? juce::PropertiesFile (QualityMode::file(), plain()).getDoubleValue ("tunerA4", 440) : 440, juce::dontSendNotification);
    reference.onValueChange = [this] { reading.clear(); repaint(); QualityMode::file().getParentDirectory().createDirectory(); juce::PropertiesFile f (QualityMode::file(), plain()); f.setValue ("tunerA4", a4()); f.save(); };
    close.setTooltip ("Close the tuner and turn the sound back on (T or Esc)"); close.onClick = [this] { if (onClose) onClose(); }; addAndMakeVisible (reference); addAndMakeVisible (close);
}
void TunerPage::open (bool yes)
{
    setVisible (yes); proc.tuner.on = yes; if (! yes) { stopTimer(); return; }
    reading.clear(); lastWrite = -1; silent = 0; running = true; lastTick = juce::Time::getMillisecondCounter(); startTimerHz (30); toFront (false); if (isShowing()) grabKeyboardFocus();       // so keys don't reach the drawing underneath
}
void TunerPage::timerCallback() { const auto now = juce::Time::getMillisecondCounter(); listen (juce::jlimit (0.001, 1.0, (now - std::exchange (lastTick, now)) * 0.001)); }
void TunerPage::listen (double dt)
{
    const double rate = proc.getSampleRate(); const int w = rate > 0 ? proc.tuner.latest (heard, PitchFinder::needed (rate)) : lastWrite;
    silent = w == lastWrite ? silent + dt : 0; lastWrite = w; const bool was = running; running = rate > 0 && silent < 0.5; const double hz = reading.hz, cents = reading.cents; const bool sounding = reading.sounding;
    if (silent > 0 && running) return;       // big buffers: nothing new yet
    double e = 0; for (float x : heard) e += (double) x * x; const double level = running && ! heard.empty() ? std::sqrt (e / (double) heard.size()) : 0;
    reading.add (level > 0.0003 ? finder.find (heard.data(), (int) heard.size(), rate) : PitchFinder::Pitch(), level, dt + silent, a4());
    if (was != running || hz != reading.hz || cents != reading.cents || sounding != reading.sounding) repaint (sheet);
}
void TunerPage::resized()
{
    auto r = getLocalBounds().reduced (14, 10); auto top = r.removeFromTop (28); close.setBounds (top.removeFromRight (70)); top.removeFromRight (16); reference.setBounds (top.removeFromRight (90).reduced (0, 2)); top.removeFromRight (6); refLabel = top.removeFromRight (70); heading = top; r.removeFromTop (8); sheet = r;
}
void TunerPage::paint (juce::Graphics& g)
{
    g.fillAll (theme::enamel); auto h = heading; g.setColour (theme::chalk); g.setFont (theme::font (16, 600)); g.drawText ("Tuner", h.removeFromLeft (56), juce::Justification::centredLeft); g.setFont (theme::font (14.5f)); g.setColour (theme::chalkDim); g.drawText ("The sound is muted while the tuner is open.", h, juce::Justification::centredLeft, true); g.drawText ("A4", refLabel, juce::Justification::centredRight);
    g.setColour (theme::paper); g.fillRect (sheet);
    const auto p = sheet.toFloat(); const float unit = juce::jmin (p.getHeight() / 460, p.getWidth() / 800), cx = p.getCentreX(), half = juce::jmin (p.getWidth() * 0.42f, 420 * unit), y = p.getCentreY() + 60 * unit; auto x = [&] (double cents) { return cx + half * (float) (juce::jlimit (-50.0, 50.0, cents) / 50); };
    const juce::Colour good { 0xff3c7a35 }; const bool have = reading.hz > 0, there = have && std::abs (reading.cents) <= inTune; const float a = reading.sounding ? 1.0f : 0.4f;
    // The scale, in cents
    g.setColour (good.withAlpha (there ? 0.45f * a + 0.1f : 0.16f)); g.fillRect (juce::Rectangle<float> (x (-inTune), y - 34 * unit, x (inTune) - x (-inTune), 68 * unit));
    for (int c = -50; c <= 50; ++c) { const float l = (c % 10 == 0 ? 24.0f : c % 5 == 0 ? 15.0f : 8.0f) * unit; g.setColour (c % 10 == 0 ? theme::ink : theme::inkSoft.withAlpha (0.7f)); g.fillRect (juce::Rectangle<float> (c % 10 == 0 ? 1.6f : 1.0f, l).withCentre ({ x (c), y })); }
    g.setFont (theme::mono (juce::jmax (12.0f, 13 * unit))); g.setColour (theme::ink); for (int c = -50; c <= 50; c += 10) g.drawText ((c > 0 ? "+" : "") + juce::String (c), juce::Rectangle<float> (50, 18).withCentre ({ x (c), y + 34 * unit + 14 }), juce::Justification::centred);
    const juce::Rectangle<float> name (p.getX(), y - 220 * unit, p.getWidth(), 170 * unit), words (p.getX(), y + 34 * unit + 34, p.getWidth(), 34 * unit);
    if (! have)
    {
        g.setColour (theme::inkSoft); g.setFont (theme::font (juce::jmax (18.0f, 26 * unit))); g.drawText (running ? "Play one string." : "No audio is running.", name, juce::Justification::centred); return;
    }
    // The note, with its octave, and its other name if it has one
    const juce::String sharp (reading.note.sharp()), flat (reading.note.flat()); const auto big = theme::font (165 * unit, 600), small = theme::font (38 * unit, 500); juce::GlyphArrangement ga; ga.addLineOfText (big, sharp, 0, 0); const float w = ga.getBoundingBox (0, -1, true).getWidth(), base = name.getBottom() - 32 * unit;
    g.setColour ((there ? good : theme::ink).withAlpha (a)); g.setFont (big); g.drawSingleLineText (sharp, juce::roundToInt (cx - w / 2), juce::roundToInt (base)); g.setFont (small); g.drawSingleLineText (juce::String (reading.note.octave()), juce::roundToInt (cx + w / 2 + 10 * unit), juce::roundToInt (base));
    if (flat != sharp) { g.setColour (theme::inkSoft.withAlpha (a)); g.drawText ("or " + flat, juce::Rectangle<float> (cx - w / 2 - 170 * unit, base - 34 * unit, 150 * unit, 40 * unit), juce::Justification::centredRight); }
    // The needle and what it says
    g.setColour ((there ? good : theme::pencil).withAlpha (a)); g.fillRect (juce::Rectangle<float> (4 * unit, 80 * unit).withCentre ({ x (reading.cents), y })); juce::Path tip; tip.addTriangle (x (reading.cents) - 9 * unit, y - 52 * unit, x (reading.cents) + 9 * unit, y - 52 * unit, x (reading.cents), y - 36 * unit); g.fillPath (tip);
    const int off = juce::roundToInt (std::abs (reading.cents)); g.setFont (theme::font (28 * unit, 600)); g.drawText (there ? juce::String ("In tune") : juce::String (off) + (off == 1 ? " cent " : " cents ") + (reading.cents < 0 ? "flat, tune up" : "sharp, tune down"), words, juce::Justification::centred);
    g.setColour (theme::inkSoft.withAlpha (a)); g.setFont (theme::mono (juce::jmax (12.0f, 15 * unit))); g.drawText (juce::String (reading.hz, 2) + " Hz", words.translated (0, words.getHeight() + 2), juce::Justification::centred);
}
