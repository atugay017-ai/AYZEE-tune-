#include "PluginEditor.h"

using namespace juce;
namespace C = Colours_;

static String midiName (int midi)
{
    return String (Scales::noteName (midi)) + String (midi / 12 - 1);
}

static float hzToMidi (float hz) { return hz > 0.0f ? 69.0f + 12.0f * std::log2 (hz / 440.0f) : 0.0f; }

//==============================================================================
TuneLookAndFeel::TuneLookAndFeel()
{
    setColour (Slider::textBoxTextColourId, C::text);
    setColour (Slider::textBoxOutlineColourId, Colours::transparentBlack);
    setColour (Slider::textBoxBackgroundColourId, Colours::transparentBlack);
    setColour (ComboBox::backgroundColourId, C::panelHi);
    setColour (ComboBox::textColourId, C::text);
    setColour (ComboBox::arrowColourId, C::dim);
    setColour (ComboBox::outlineColourId, Colours::transparentBlack);
    setColour (PopupMenu::backgroundColourId, C::panel);
    setColour (PopupMenu::textColourId, C::text);
    setColour (PopupMenu::highlightedBackgroundColourId, C::accent);
    setColour (TextButton::textColourOffId, C::text);
    setColour (TextButton::textColourOnId, Colours::white);
    setColour (ToggleButton::textColourId, C::text);
}

void TuneLookAndFeel::drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos,
                                        float start, float end, Slider& s)
{
    auto b = Rectangle<int> (x, y, w, h).toFloat().reduced (6.0f);
    const float r = jmin (b.getWidth(), b.getHeight()) * 0.5f;
    const auto c = b.getCentre();
    const float thick = jmax (4.0f, r * 0.14f);
    const float ang = start + pos * (end - start);

    // knob body
    g.setGradientFill (ColourGradient (C::panelHi.brighter (0.15f), c.x, c.y - r,
                                       C::panel.darker (0.3f), c.x, c.y + r, false));
    g.fillEllipse (Rectangle<float> (r * 1.4f, r * 1.4f).withCentre (c));

    // track
    Path track;
    track.addCentredArc (c.x, c.y, r - thick * 0.5f, r - thick * 0.5f, 0.0f, start, end, true);
    g.setColour (C::panelHi);
    g.strokePath (track, PathStrokeType (thick, PathStrokeType::curved, PathStrokeType::rounded));

    // value arc (bipolar knobs start in the middle)
    const bool bipolar = s.getMinimum() < 0.0 && s.getMaximum() > 0.0;
    const float from = bipolar ? (start + end) * 0.5f : start;
    Path val;
    val.addCentredArc (c.x, c.y, r - thick * 0.5f, r - thick * 0.5f, 0.0f, jmin (from, ang), jmax (from, ang), true);
    g.setGradientFill (ColourGradient (C::accent, c.x - r, c.y, C::accent2, c.x + r, c.y, false));
    g.strokePath (val, PathStrokeType (thick, PathStrokeType::curved, PathStrokeType::rounded));

    // pointer
    Point<float> p1 (c.x + std::sin (ang) * r * 0.25f, c.y - std::cos (ang) * r * 0.25f);
    Point<float> p2 (c.x + std::sin (ang) * r * 0.62f, c.y - std::cos (ang) * r * 0.62f);
    g.setColour (C::text);
    g.drawLine ({ p1, p2 }, jmax (2.0f, r * 0.07f));
}

void TuneLookAndFeel::drawButtonBackground (Graphics& g, Button& b, const Colour&, bool hi, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (1.0f);
    auto col = down ? C::accent : (hi ? C::panelHi.brighter (0.15f) : C::panelHi);
    g.setColour (col);
    g.fillRoundedRectangle (r, 8.0f);
    g.setColour (C::accent.withAlpha (hi ? 0.9f : 0.45f));
    g.drawRoundedRectangle (r, 8.0f, 1.2f);
}

void TuneLookAndFeel::drawComboBox (Graphics& g, int w, int h, bool, int, int, int, int, ComboBox& box)
{
    auto r = Rectangle<int> (0, 0, w, h).toFloat().reduced (0.5f);
    g.setColour (box.findColour (ComboBox::backgroundColourId));
    g.fillRoundedRectangle (r, 8.0f);
    Path arrow;
    const float ax = (float) w - 18.0f, ay = (float) h * 0.5f;
    arrow.addTriangle (ax - 5, ay - 3, ax + 5, ay - 3, ax, ay + 4);
    g.setColour (C::dim);
    g.fillPath (arrow);
}

void TuneLookAndFeel::drawToggleButton (Graphics& g, ToggleButton& b, bool hi, bool)
{
    auto r = b.getLocalBounds().toFloat();
    auto sw = r.removeFromLeft (46.0f).reduced (4.0f, (r.getHeight() - 22.0f) * 0.5f);
    const bool on = b.getToggleState();
    g.setColour (on ? C::accent : C::panelHi.brighter (hi ? 0.1f : 0.0f));
    g.fillRoundedRectangle (sw, sw.getHeight() * 0.5f);
    const float d = sw.getHeight() - 4.0f;
    g.setColour (Colours::white);
    g.fillEllipse (on ? sw.getRight() - d - 2.0f : sw.getX() + 2.0f, sw.getY() + 2.0f, d, d);
    g.setColour (C::text);
    g.setFont (FontOptions (14.0f));
    g.drawText (b.getButtonText(), r.withTrimmedLeft (6.0f), Justification::centredLeft);
}

//==============================================================================
void PitchView::pushFrame()
{
    const float inHz  = proc.engine.uiInHz.load();
    const float outHz = proc.engine.uiOutHz.load();
    inHist[(size_t) write]  = hzToMidi (inHz);
    outHist[(size_t) write] = hzToMidi (outHz);
    write = (write + 1) % kLen;

    if (inHz > 0.0f)
    {
        centre += (hzToMidi (inHz) - centre) * 0.08f;
        lastTarget = proc.engine.uiTarget.load();
        lastCents = proc.engine.uiCents.load();
        shownInHz = inHz;
    }
    else
    {
        lastTarget = -1;
    }
    repaint();
}

void PitchView::paint (Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    g.setColour (C::panel);
    g.fillRoundedRectangle (b, 12.0f);

    auto plot = b.reduced (12.0f).withTrimmedTop (44.0f).withTrimmedLeft (34.0f);
    const float range = 6.0f;
    const float lo = centre - range, hi = centre + range;
    auto yOf = [&] (float midi) { return jmap (midi, lo, hi, plot.getBottom(), plot.getY()); };

    // note grid
    const uint16_t mask = proc.currentMask();
    g.setFont (FontOptions (11.0f));
    for (int m = (int) std::floor (lo); m <= (int) std::ceil (hi); ++m)
    {
        const float y = yOf ((float) m);
        if (y < plot.getY() - 1 || y > plot.getBottom() + 1) continue;
        const bool allowed = (mask >> (m % 12)) & 1;
        g.setColour (allowed ? C::accent.withAlpha (0.22f) : C::panelHi.withAlpha (0.6f));
        g.drawHorizontalLine ((int) y, plot.getX(), plot.getRight());
        g.setColour (allowed ? C::text.withAlpha (0.85f) : C::dim.withAlpha (0.5f));
        g.drawText (midiName (m), Rectangle<float> (b.getX() + 6.0f, y - 7.0f, 38.0f, 14.0f), Justification::centredLeft);
    }

    auto drawHist = [&] (const std::array<float, kLen>& h, Colour col, float thick)
    {
        Path p;
        bool open = false;
        for (int i = 0; i < kLen; ++i)
        {
            const float v = h[(size_t) ((write + i) % kLen)];
            const float x = plot.getX() + plot.getWidth() * (float) i / (float) (kLen - 1);
            if (v <= 0.0f || v < lo - 2 || v > hi + 2) { open = false; continue; }
            const float y = yOf (v);
            if (! open) { p.startNewSubPath (x, y); open = true; }
            else p.lineTo (x, y);
        }
        g.setColour (col);
        g.strokePath (p, PathStrokeType (thick, PathStrokeType::curved, PathStrokeType::rounded));
    };

    g.saveState();
    g.reduceClipRegion (plot.toNearestInt());
    drawHist (inHist, C::input.withAlpha (0.8f), 1.6f);
    drawHist (outHist, C::accent2, 2.8f);
    g.restoreState();

    // header: current note + cents meter
    auto head = b.reduced (14.0f, 8.0f).removeFromTop (38.0f);
    g.setColour (C::text);
    g.setFont (FontOptions (30.0f, Font::bold));
    g.drawText (lastTarget >= 0 ? midiName (lastTarget) : String ("--"), head.removeFromLeft (90.0f), Justification::centredLeft);

    g.setFont (FontOptions (12.0f));
    g.setColour (C::dim);
    g.drawText (shownInHz > 0 && lastTarget >= 0 ? String (shownInHz, 1) + " Hz" : String(),
                head.removeFromLeft (80.0f), Justification::centredLeft);

    // legend
    auto legend = head.removeFromRight (190.0f);
    g.setColour (C::input);  g.fillEllipse (legend.getX(), legend.getCentreY() - 4, 8, 8);
    g.setColour (C::dim);    g.drawText ("Eingang", legend.withTrimmedLeft (12).removeFromLeft (70), Justification::centredLeft);
    g.setColour (C::accent2); g.fillEllipse (legend.getX() + 84, legend.getCentreY() - 4, 8, 8);
    g.setColour (C::dim);    g.drawText ("Korrigiert", legend.withTrimmedLeft (96), Justification::centredLeft);

    // cents meter
    auto meter = head.reduced (16.0f, 12.0f);
    g.setColour (C::panelHi);
    g.fillRoundedRectangle (meter, meter.getHeight() * 0.5f);
    g.setColour (C::dim.withAlpha (0.6f));
    g.drawVerticalLine ((int) meter.getCentreX(), meter.getY() - 3, meter.getBottom() + 3);
    if (lastTarget >= 0)
    {
        const float c = jlimit (-50.0f, 50.0f, lastCents);
        const float x = jmap (c, -50.0f, 50.0f, meter.getX(), meter.getRight());
        const float ac = std::abs (c);
        const Colour col = ac < 10 ? Colour (0xff34d399) : (ac < 25 ? C::input : Colour (0xfff43f5e));
        g.setColour (col.withAlpha (0.35f));
        g.fillRoundedRectangle (Rectangle<float> (jmin (x, meter.getCentreX()), meter.getY(),
                                                  std::abs (x - meter.getCentreX()), meter.getHeight()), 3.0f);
        g.setColour (col);
        g.fillEllipse (x - 6, meter.getCentreY() - 6, 12, 12);
        g.setFont (FontOptions (11.0f));
        g.drawText ((c > 0 ? "+" : "") + String ((int) std::round (c)) + " ct",
                    meter.translated (0, 14).withHeight (14), Justification::centred);
    }
}

//==============================================================================
static const int whitePcs[7] = { 0, 2, 4, 5, 7, 9, 11 };
static const int blackPcs[5] = { 1, 3, 6, 8, 10 };
static const float blackPos[5] = { 1, 2, 4, 5, 6 }; // boundary index between white keys

Rectangle<float> NoteStrip::keyBounds (int pc) const
{
    auto b = getLocalBounds().toFloat();
    const float ww = b.getWidth() / 7.0f;
    for (int i = 0; i < 7; ++i)
        if (whitePcs[i] == pc)
            return { b.getX() + i * ww, b.getY(), ww, b.getHeight() };
    for (int i = 0; i < 5; ++i)
        if (blackPcs[i] == pc)
            return { b.getX() + blackPos[i] * ww - ww * 0.32f, b.getY(), ww * 0.64f, b.getHeight() * 0.6f };
    return {};
}

void NoteStrip::resized() {}

void NoteStrip::paint (Graphics& g)
{
    const uint16_t mask = proc.currentMask();
    const int target = proc.engine.uiTarget.load();
    const int targetPc = target >= 0 ? target % 12 : -1;
    const int midiMask = proc.midiMaskForUi.load();

    auto drawKey = [&] (int pc, bool black)
    {
        auto r = keyBounds (pc).reduced (black ? 0.0f : 2.0f, 0.0f);
        const bool on = (mask >> pc) & 1;
        Colour fill = black ? (on ? Colour (0xff3b2f74) : Colour (0xff12141b))
                            : (on ? Colour (0xffd9d2ff) : Colour (0xff2a2e3c));
        if (pc == targetPc) fill = C::accent2;
        g.setColour (fill);
        g.fillRoundedRectangle (r, 6.0f);
        g.setColour (C::bg);
        g.drawRoundedRectangle (r, 6.0f, 1.5f);

        if ((midiMask >> pc) & 1)
        {
            g.setColour (Colour (0xfff43f5e));
            g.fillEllipse (r.getCentreX() - 4, r.getY() + 6, 8, 8);
        }
        g.setColour (black ? (on ? C::text : C::dim) : (on || pc == targetPc ? C::bg : C::dim));
        g.setFont (FontOptions (black ? 11.0f : 13.0f, Font::bold));
        g.drawText (Scales::noteName (pc), r.removeFromBottom (22.0f), Justification::centred);
    };

    for (int pc : whitePcs) drawKey (pc, false);
    for (int pc : blackPcs) drawKey (pc, true);
}

void NoteStrip::mouseDown (const MouseEvent& e)
{
    const auto p = e.position;
    for (int pc : blackPcs)
        if (keyBounds (pc).contains (p)) { proc.toggleNote (pc); repaint(); return; }
    for (int pc : whitePcs)
        if (keyBounds (pc).contains (p)) { proc.toggleNote (pc); repaint(); return; }
}

//==============================================================================
Knob::Knob (AudioProcessorValueTreeState& s, const String& id, const String& t,
            const String& suffix, int decimals, bool big)
    : title (t), isBig (big)
{
    slider.setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (Slider::TextBoxBelow, false, 90, 20);
    slider.setRotaryParameters (MathConstants<float>::pi * 1.25f, MathConstants<float>::pi * 2.75f, true);
    slider.setVelocityBasedMode (false);
    addAndMakeVisible (slider);
    att = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (s, id, slider);
    slider.textFromValueFunction = [decimals] (double v)
    {
        if (std::abs (v) < 0.05) v = 0.0;
        return decimals > 0 ? String (v, decimals) : String (roundToInt (v));
    };
    slider.setTextValueSuffix (suffix);
    slider.setColour (Slider::textBoxOutlineColourId, Colours::transparentBlack);
    slider.setColour (Slider::textBoxTextColourId, C::text);
    slider.updateText();
    slider.setDoubleClickReturnValue (true, s.getParameter (id)->convertFrom0to1 (s.getParameter (id)->getDefaultValue()));
}

void Knob::resized()
{
    slider.setBounds (getLocalBounds().withTrimmedTop (isBig ? 28 : 22));
}

void Knob::paint (Graphics& g)
{
    g.setColour (isBig ? C::text : C::dim);
    g.setFont (FontOptions (isBig ? 16.0f : 13.0f, Font::bold));
    g.drawText (title, getLocalBounds().removeFromTop (isBig ? 26 : 20), Justification::centred);
}

//==============================================================================
AyzeeTuneEditor::AyzeeTuneEditor (AyzeeTuneProcessor& p)
    : AudioProcessorEditor (&p), proc (p), pitchView (p), notes (p),
      retune    (p.apvts, "retune",    "RETUNE SPEED", " ms", 0, true),
      amount    (p.apvts, "amount",    String::fromUTF8 ("STÄRKE"), " %", 0),
      humanize  (p.apvts, "humanize",  "HUMANIZE", " %", 0),
      formant   (p.apvts, "formant",   "FORMANT", " st", 1),
      transpose (p.apvts, "transpose", "TRANSPOSE", " st", 0),
      mix       (p.apvts, "mix",       "MIX", " %", 0)
{
    setLookAndFeel (&lnf);

    for (int i = 0; i < 12; ++i) keyBox.addItem (Scales::noteName (i), i + 1);
    for (int i = 0; i < Scales::count; ++i) scaleBox.addItem (Scales::list[i].name, i + 1);
    keyAtt   = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (p.apvts, "key", keyBox);
    scaleAtt = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (p.apvts, "scale", scaleBox);
    midiAtt  = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (p.apvts, "midi", midiToggle);

    presetNatural.setButtonText (String::fromUTF8 ("NATÜRLICH"));
    presetHard.onClick    = [this] { proc.applyPreset (0); };
    presetPop.onClick     = [this] { proc.applyPreset (1); };
    presetNatural.onClick = [this] { proc.applyPreset (2); };

    retune.slider.setTooltip ("0 ms = harter Roboter/T-Pain Effekt, hoeher = natuerlicher");
    midiToggle.setTooltip ("Gehaltene MIDI-Noten bestimmen die Zieltoene");

    for (Component* c : std::initializer_list<Component*> {
             &pitchView, &notes, &keyBox, &scaleBox, &retune, &amount, &humanize, &formant,
             &transpose, &mix, &midiToggle, &presetHard, &presetPop, &presetNatural })
        addAndMakeVisible (c);

    setResizable (true, true);
    setResizeLimits (760, 500, 1600, 1050);
    getConstrainer()->setFixedAspectRatio (900.0 / 590.0);
    setSize (900, 590);
    startTimerHz (30);
}

AyzeeTuneEditor::~AyzeeTuneEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void AyzeeTuneEditor::timerCallback()
{
    pitchView.pushFrame();
    notes.repaint();
}

void AyzeeTuneEditor::paint (Graphics& g)
{
    g.fillAll (C::bg);
    g.addTransform (AffineTransform::scale ((float) getWidth() / 900.0f));

    Rectangle<float> header (20, 0, 480, 60);
    g.setFont (FontOptions (26.0f, Font::bold));
    g.setGradientFill (ColourGradient (C::accent, 20.0f, 0.0f, C::accent2, 220.0f, 0.0f, false));
    g.drawText ("AYZEE TUNE", header, Justification::centredLeft);
    g.setColour (C::dim);
    g.setFont (FontOptions (12.0f));
    g.drawText ("Echtzeit Pitch-Korrektur", header.withTrimmedLeft (180), Justification::centredLeft);

    g.setColour (C::panel);
    g.fillRoundedRectangle (16, 64, 220, 510, 12.0f);   // left panel
    g.fillRoundedRectangle (252, 420, 632, 154, 12.0f); // knob panel

    g.setColour (C::dim);
    g.setFont (FontOptions (12.0f, Font::bold));
    g.drawText ("TONART", Rectangle<float> (32, 80, 188, 16), Justification::centredLeft);
    g.drawText ("SKALA",  Rectangle<float> (32, 144, 188, 16), Justification::centredLeft);

    g.setFont (FontOptions (12.0f));
    g.drawText (String::fromUTF8 ("0 ms = Roboter / T-Pain"), Rectangle<float> (32, 520, 188, 16), Justification::centred);
    g.drawText (String::fromUTF8 ("höher = natürlicher"), Rectangle<float> (32, 536, 188, 16), Justification::centred);

    g.setFont (FontOptions (11.0f));
    g.drawText ("Latenz: " + String (1000.0 * proc.getLatencySamples() / jmax (1.0, proc.getSampleRate()), 1) + " ms (automatisch ausgeglichen)",
                Rectangle<float> (252, 574, 632, 16), Justification::centredRight);
}

void AyzeeTuneEditor::resized()
{
    // design at 900x590, scale everything uniformly
    const float s = (float) getWidth() / 900.0f;
    auto R = [s] (int x, int y, int w, int h) { return Rectangle<int> (x, y, w, h).toFloat().transformedBy (AffineTransform::scale (s)).toNearestInt(); };

    presetHard.setBounds    (R (520, 14, 120, 32));
    presetPop.setBounds     (R (648, 14, 100, 32));
    presetNatural.setBounds (R (756, 14, 128, 32));

    keyBox.setBounds     (R (32, 100, 188, 34));
    scaleBox.setBounds   (R (32, 164, 188, 34));
    midiToggle.setBounds (R (28, 212, 196, 34));
    retune.setBounds     (R (32, 272, 188, 240));

    pitchView.setBounds  (R (252, 64, 632, 252));
    notes.setBounds      (R (252, 326, 632, 84));

    const int kx = 252, ky = 430, kw = 632 / 5;
    amount.setBounds    (R (kx + kw * 0, ky, kw, 138));
    humanize.setBounds  (R (kx + kw * 1, ky, kw, 138));
    formant.setBounds   (R (kx + kw * 2, ky, kw, 138));
    transpose.setBounds (R (kx + kw * 3, ky, kw, 138));
    mix.setBounds       (R (kx + kw * 4, ky, kw, 138));
}
