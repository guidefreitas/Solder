// Visual language: a repair bench. Drafting paper and ink for the circuit, dark enamel for the controls,
// red pencil for anything measured live, blue pencil for the selection.
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <BinaryData.h>

/** The file a save dialog meant, ending included. "AC30 v1.2" becomes "AC30 v1.2.solder"; a name the dialog hasn't asked about never replaces another file. */
inline juce::File withEnding (const juce::File& f, const juce::String& ending) { return f.hasFileExtension (ending) ? f : f.getSiblingFile (f.getFileName() + "." + ending).getNonexistentSibling(); }

namespace theme
{
    const juce::Colour enamel   { 0xff202427 }, enamelHi { 0xff2b3034 }, enamelLo { 0xff17191b }, line { 0xff3b4146 };
    const juce::Colour chalk    { 0xffece7d8 }, chalkDim { 0xffa3a596 };
    const juce::Colour paper    { 0xfff1ebda }, grid { 0xffd9d1ba }, ink { 0xff1f2c36 }, inkSoft { 0xff6a6f6c };
    const juce::Colour pencil   { 0xffc23b22 }, blue { 0xff2563a8 }, jewel { 0xffe2572f }, ok { 0xff7fb069 }, amber { 0xffe0a030 };

    inline juce::Typeface::Ptr face (int w)
    {
        static const juce::Typeface::Ptr r = juce::Typeface::createSystemTypefaceFor (BinaryData::barlow_semi_condensed_400_ttf, BinaryData::barlow_semi_condensed_400_ttfSize);
        static const juce::Typeface::Ptr m = juce::Typeface::createSystemTypefaceFor (BinaryData::barlow_semi_condensed_500_ttf, BinaryData::barlow_semi_condensed_500_ttfSize);
        static const juce::Typeface::Ptr b = juce::Typeface::createSystemTypefaceFor (BinaryData::barlow_semi_condensed_600_ttf, BinaryData::barlow_semi_condensed_600_ttfSize);
        return w >= 600 ? b : (w >= 500 ? m : r);
    }
    inline juce::Font font (float h, int w = 400) { return juce::Font (juce::FontOptions (face (w)).withHeight (h)); }
    inline juce::Font mono (float h) { static const juce::Typeface::Ptr f = juce::Typeface::createSystemTypefaceFor (BinaryData::ibm_plex_mono_400_ttf, BinaryData::ibm_plex_mono_400_ttfSize); return juce::Font (juce::FontOptions (f).withHeight (h)); }

    inline juce::String volts (float v) { const float a = std::abs (v); return (a >= 99.95f ? juce::String (juce::roundToInt (v)) : juce::String (v, a >= 10 ? 1 : 2)) + " V"; }

    class Look : public juce::LookAndFeel_V4
    {
    public:
        Look()
        {
            using namespace juce;
            setDefaultSansSerifTypeface (face (400));
            auto c = getCurrentColourScheme();
            c.setUIColour (ColourScheme::windowBackground, enamel); c.setUIColour (ColourScheme::widgetBackground, enamelLo); c.setUIColour (ColourScheme::menuBackground, enamelHi);
            c.setUIColour (ColourScheme::outline, line); c.setUIColour (ColourScheme::defaultText, chalk); c.setUIColour (ColourScheme::defaultFill, blue); c.setUIColour (ColourScheme::highlightedFill, blue); c.setUIColour (ColourScheme::highlightedText, Colours::white); c.setUIColour (ColourScheme::menuText, chalk);
            setColourScheme (c);
            setColour (TextEditor::backgroundColourId, enamelLo); setColour (TextEditor::outlineColourId, line); setColour (TextEditor::focusedOutlineColourId, amber); setColour (TextEditor::textColourId, chalk); setColour (TextEditor::highlightColourId, blue);
            setColour (ComboBox::backgroundColourId, enamelLo); setColour (ComboBox::outlineColourId, line); setColour (ComboBox::focusedOutlineColourId, amber); setColour (ComboBox::arrowColourId, chalkDim);
            setColour (TextButton::buttonColourId, enamelHi); setColour (TextButton::buttonOnColourId, chalk); setColour (TextButton::textColourOnId, enamelLo); setColour (TextButton::textColourOffId, chalk);
            setColour (ListBox::backgroundColourId, enamelLo); setColour (TableHeaderComponent::backgroundColourId, enamelHi); setColour (TableHeaderComponent::textColourId, chalkDim); setColour (TableHeaderComponent::outlineColourId, line);
            setColour (ScrollBar::thumbColourId, Colour (0xff596066)); setColour (Label::textColourId, chalk); setColour (TooltipWindow::backgroundColourId, enamelLo); setColour (TooltipWindow::textColourId, chalk); setColour (TooltipWindow::outlineColourId, line);
            setColour (Slider::textBoxOutlineColourId, Colours::transparentBlack); setColour (Slider::textBoxTextColourId, chalkDim); setColour (Slider::trackColourId, amber); setColour (Slider::thumbColourId, chalk); setColour (Slider::backgroundColourId, enamelLo);
            setColour (ToggleButton::tickColourId, amber); setColour (ToggleButton::tickDisabledColourId, chalkDim);
        }
        juce::Font getTextButtonFont (juce::TextButton&, int h) override { return font (juce::jmin (15.0f, (float) h * 0.55f), 500); }
        juce::Font getComboBoxFont (juce::ComboBox&) override { return font (15.0f, 400); }
        juce::Font getPopupMenuFont() override { return font (15.0f, 400); }
        juce::Font getLabelFont (juce::Label& l) override { return l.getFont(); }
        juce::Label* createSliderTextBox (juce::Slider& s) override { auto* l = juce::LookAndFeel_V4::createSliderTextBox (s); l->setFont (mono (13)); l->setColour (juce::Label::textColourId, chalk); l->setColour (juce::Label::outlineColourId, juce::Colours::transparentBlack); return l; }

        void drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour& bg, bool over, bool down) override
        {
            auto r = b.getLocalBounds().toFloat().reduced (0.5f);
            auto c = bg; if (over && ! b.getToggleState()) c = c.brighter (0.12f); if (down) c = c.darker (0.15f);
            g.setColour (b.isEnabled() ? c : c.withMultipliedAlpha (0.4f)); g.fillRoundedRectangle (r, 3);
            g.setColour (b.hasKeyboardFocus (true) ? amber : line); g.drawRoundedRectangle (r, 3, 1);
        }
        void drawTableHeaderColumn (juce::Graphics& g, juce::TableHeaderComponent& h, const juce::String& name, int, int w, int ht, bool, bool, int) override
        { g.setColour (h.findColour (juce::TableHeaderComponent::textColourId)); g.setFont (font (14, 500)); g.drawText (name, 6, 0, w - 8, ht, juce::Justification::centredLeft, true); }
        void drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool over, bool) override
        {
            auto r = b.getLocalBounds().toFloat(); auto sw = r.removeFromLeft (34).withSizeKeepingCentre (30, 16);
            g.setColour (b.getToggleState() ? amber : enamelLo); g.fillRoundedRectangle (sw, 8); g.setColour (over || b.hasKeyboardFocus (true) ? chalk : line); g.drawRoundedRectangle (sw, 8, 1);
            g.setColour (b.getToggleState() ? enamelLo : chalkDim); g.fillEllipse (sw.getX() + (b.getToggleState() ? 16.0f : 2.0f), sw.getY() + 2, 12, 12);
            g.setColour (b.isEnabled() ? chalk : chalkDim); g.setFont (font (15)); g.drawText (b.getButtonText(), r.withTrimmedLeft (6), juce::Justification::centredLeft);
        }
        // Knob: black skirted dial with a printed 1-10 scale on the panel around it
        void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider& s) override
        {
            const bool big = (bool) s.getProperties().getWithDefault ("panel", false);
            auto b = juce::Rectangle<int> (x, y, w, h).toFloat(); const float d = juce::jmin (b.getWidth(), b.getHeight()); const auto c = b.getCentre();
            const float R = d * (big ? 0.31f : 0.36f), ang = a0 + pos * (a1 - a0);
            auto at = [&] (float an, float rad) { return juce::Point<float> (c.x + std::sin (an) * rad, c.y - std::cos (an) * rad); };
            const auto scale = big ? chalk : chalkDim;
            const int steps = (int) s.getProperties().getWithDefault ("steps", 0);  // a rotary switch: numbered 1 to steps
            for (int i = big ? 1 : 0; i <= (steps > 0 ? steps : 10); ++i)
            {
                const float an = a0 + (a1 - a0) * (steps > 1 ? (float) (i - 1) / (float) (steps - 1) : (float) i / 10.0f);
                g.setColour (scale.withAlpha (s.isEnabled() ? 0.9f : 0.3f));
                if (big) { g.setFont (font (d * 0.105f, 500)); const auto p = at (an, R * 1.42f); g.drawText (juce::String (i), juce::Rectangle<float> (24, 14).withCentre (p), juce::Justification::centred); }
                else if (i % 5 == 0) g.drawLine ({ at (an, R * 1.16f), at (an, R * 1.34f) }, 1.2f);
            }
            g.setColour (juce::Colours::black.withAlpha (0.45f)); g.fillEllipse (juce::Rectangle<float> (R * 2.1f, R * 2.1f).withCentre (c.translated (0, R * 0.08f)));
            g.setGradientFill ({ juce::Colour (0xff43484c), c.x - R * 0.5f, c.y - R, juce::Colour (0xff111315), c.x + R * 0.4f, c.y + R, false }); g.fillEllipse (juce::Rectangle<float> (R * 2, R * 2).withCentre (c));
            g.setGradientFill ({ juce::Colour (0xff34383c), c.x, c.y - R * 0.7f, juce::Colour (0xff1a1c1e), c.x, c.y + R * 0.7f, false }); g.fillEllipse (juce::Rectangle<float> (R * 1.4f, R * 1.4f).withCentre (c));
            g.setColour (chalk); g.drawLine ({ at (ang, R * 0.35f), at (ang, R * 0.97f) }, juce::jmax (1.8f, R * 0.075f));
            if (s.hasKeyboardFocus (true)) { g.setColour (amber); g.drawEllipse (juce::Rectangle<float> (R * 2.1f, R * 2.1f).withCentre (c), 1.5f); }
        }
    };
}
