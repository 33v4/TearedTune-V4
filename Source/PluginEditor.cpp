#include "PluginEditor.h"

using juce::Colour; using juce::ColourGradient; using juce::Graphics;

static const char* kNames[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
static juce::String noteName (int midi) { return juce::String (kNames[((midi % 12) + 12) % 12]) + juce::String (midi / 12 - 1); }
static bool isBlack (int pc) { return pc == 1 || pc == 3 || pc == 6 || pc == 8 || pc == 10; }

//==============================================================================
TTLookAndFeel::TTLookAndFeel()
{
    setColour (juce::PopupMenu::backgroundColourId, Colour (0xff141929));
    setColour (juce::PopupMenu::textColourId, tc::text);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, tc::cyan.withAlpha (0.22f));
    setColour (juce::PopupMenu::highlightedTextColourId, juce::Colours::white);
    setColour (juce::ComboBox::textColourId, tc::text);
    setColour (juce::ComboBox::arrowColourId, tc::dim);
}

void TTLookAndFeel::drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos,
                                      float startAngle, float endAngle, juce::Slider& s)
{
    auto b = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (3.0f);
    const float r = juce::jmin (b.getWidth(), b.getHeight()) * 0.5f;
    const auto c = b.getCentre();
    const float tw = juce::jmax (3.0f, r * 0.085f);
    const float ar = r - tw * 0.5f - 1.0f;
    const float ang = startAngle + pos * (endAngle - startAngle);

    juce::Path track;  track.addCentredArc (c.x, c.y, ar, ar, 0.0f, startAngle, endAngle, true);
    g.setColour (Colour (0xff202741));
    g.strokePath (track, juce::PathStrokeType (tw, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    if (std::abs (pos - (s.getMinimum() < 0.0 && s.getMaximum() > 0.0 ? (float) s.valueToProportionOfLength (0.0) : 0.0f)) > 0.002f)
    {
        const bool bipolar = s.getMinimum() < 0.0 && s.getMaximum() > 0.0;
        const float zeroAng = bipolar ? startAngle + (float) s.valueToProportionOfLength (0.0) * (endAngle - startAngle) : startAngle;
        juce::Path val; val.addCentredArc (c.x, c.y, ar, ar, 0.0f, juce::jmin (zeroAng, ang), juce::jmax (zeroAng, ang), true);
        for (int i = 3; i >= 1; --i)
        {
            g.setColour (tc::cyan.withAlpha (0.045f * (float) (4 - i)));
            g.strokePath (val, juce::PathStrokeType (tw + (float) i * 4.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
        g.setGradientFill (ColourGradient (tc::violet, c.x - r, c.y + r, tc::cyan, c.x + r, c.y - r, false));
        g.strokePath (val, juce::PathStrokeType (tw, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    const float cr = ar - tw - r * 0.09f;
    g.setColour (juce::Colours::black.withAlpha (0.45f));
    g.fillEllipse (c.x - cr, c.y - cr + 3.0f, cr * 2.0f, cr * 2.0f);
    g.setGradientFill (ColourGradient (Colour (0xff2a3150), c.x, c.y - cr, Colour (0xff121626), c.x, c.y + cr, false));
    g.fillEllipse (c.x - cr, c.y - cr, cr * 2.0f, cr * 2.0f);
    g.setColour (Colour (0xff343c5e));
    g.drawEllipse (c.x - cr, c.y - cr, cr * 2.0f, cr * 2.0f, 1.0f);

    const float i0 = cr * 0.62f, i1 = cr * 0.92f;
    g.setColour (tc::cyan);
    g.drawLine (c.x + std::sin (ang) * i0, c.y - std::cos (ang) * i0, c.x + std::sin (ang) * i1, c.y - std::cos (ang) * i1,
                juce::jmax (2.0f, cr * 0.07f));

    g.setColour (tc::text);
    g.setFont (tc::font (juce::jlimit (10.0f, 30.0f, cr * 0.42f), true));
    auto tb = juce::Rectangle<float> (c.x - cr * 0.78f, c.y - cr * 0.3f, cr * 1.56f, cr * 0.6f).toNearestInt();
    g.drawFittedText (s.getTextFromValue (s.getValue()), tb, juce::Justification::centred, 1, 0.6f);
}

void TTLookAndFeel::drawComboBox (Graphics& g, int w, int h, bool down, int, int, int, int, juce::ComboBox& box)
{
    auto b = juce::Rectangle<float> (0, 0, (float) w, (float) h).reduced (0.5f);
    g.setGradientFill (ColourGradient (Colour (0xff1b2136), 0, 0, Colour (0xff121724), 0, (float) h, false));
    g.fillRoundedRectangle (b, 8.0f);
    g.setColour ((down || box.hasKeyboardFocus (true)) ? tc::cyan.withAlpha (0.8f) : tc::stroke);
    g.drawRoundedRectangle (b, 8.0f, 1.0f);
    juce::Path chev; const float cx = (float) w - 16.0f, cy = (float) h * 0.5f;
    chev.startNewSubPath (cx - 4.0f, cy - 2.0f); chev.lineTo (cx, cy + 2.0f); chev.lineTo (cx + 4.0f, cy - 2.0f);
    g.setColour (tc::dim);
    g.strokePath (chev, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

void TTLookAndFeel::positionComboBoxText (juce::ComboBox& box, juce::Label& label)
{
    label.setBounds (10, 1, box.getWidth() - 30, box.getHeight() - 2);
    label.setFont (getComboBoxFont (box));
}

void TTLookAndFeel::drawToggleButton (Graphics& g, juce::ToggleButton& b, bool hi, bool)
{
    auto r = b.getLocalBounds().toFloat().reduced (0.5f);
    const bool on = b.getToggleState();
    if (on)
    {
        g.setColour (tc::pink.withAlpha (0.18f)); g.fillRoundedRectangle (r.expanded (2.0f), 10.0f);
        g.setGradientFill (ColourGradient (tc::pink.withAlpha (0.35f), 0, 0, tc::violet.withAlpha (0.35f), 0, r.getBottom(), false));
    }
    else g.setColour (hi ? Colour (0xff1b2136) : Colour (0xff141929));
    g.fillRoundedRectangle (r, 8.0f);
    g.setColour (on ? tc::pink : tc::stroke);
    g.drawRoundedRectangle (r, 8.0f, 1.0f);
    g.setColour (on ? juce::Colours::white : tc::dim);
    g.setFont (tc::font (12.0f, true));
    g.drawText (b.getButtonText(), r, juce::Justification::centred);
}

//==============================================================================
Knob::Knob (juce::AudioProcessorValueTreeState& apvts, const juce::String& id, const juce::String& t,
            std::function<juce::String (double)> fmt)
    : title (t)
{
    addAndMakeVisible (slider);
    slider.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
    slider.setScrollWheelEnabled (true);
    attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (apvts, id, slider);
    if (auto* p = apvts.getParameter (id))
        slider.setDoubleClickReturnValue (true, p->convertFrom0to1 (p->getDefaultValue()));
    slider.textFromValueFunction = fmt;
}

void Knob::resized() { slider.setBounds (getLocalBounds().withTrimmedBottom (20)); }

void Knob::paint (Graphics& g)
{
    g.setColour (tc::dim);
    g.setFont (tc::font (11.0f, true));
    g.drawText (title.toUpperCase(), getLocalBounds().removeFromBottom (18).toFloat(), juce::Justification::centred);
}

//==============================================================================
PitchScope::PitchScope (TearedTuneProcessor& p) : proc (p) { hin.fill (-1.0f); hout.fill (-1.0f); }

void PitchScope::tick()
{
    const float in = proc.meterInMidi.load(), out = proc.meterOutMidi.load();
    hin[(size_t) head] = in; hout[(size_t) head] = out;
    head = (head + 1) % N;
    target = proc.meterTarget.load();
    mask = (uint16_t) proc.effectiveMask.load();
    if (in > 0.0f)
    {
        if (!haveCentre) { centre = in; haveCentre = true; }
        else centre += (in - centre) * 0.03f;
    }
    repaint();
}

void PitchScope::paint (Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    g.setGradientFill (ColourGradient (tc::panelA, 0, 0, tc::panelB, 0, b.getBottom(), false));
    g.fillRoundedRectangle (b, 14.0f);

    juce::Path clip; clip.addRoundedRectangle (b, 14.0f);
    g.saveState();
    g.reduceClipRegion (clip, juce::AffineTransform());

    const float span = 14.0f, left = b.getX() + 40.0f, right = b.getRight() - 14.0f;
    const float top = b.getY() + 14.0f, bot = b.getBottom() - 14.0f;
    const float lo = centre - span * 0.5f;
    auto yOf = [&] (float m) { return bot - (m - lo) / span * (bot - top); };

    if (target >= 0)
    {
        const float y0 = yOf ((float) target + 0.5f), y1 = yOf ((float) target - 0.5f);
        g.setColour (tc::cyan.withAlpha (0.07f));
        g.fillRect (juce::Rectangle<float> (left, y0, right - left, y1 - y0));
    }
    for (int n = (int) std::floor (lo) - 1; n <= (int) std::ceil (lo + span) + 1; ++n)
    {
        const int pc = ((n % 12) + 12) % 12;
        if (!(mask & (1u << pc))) continue;
        const float y = yOf ((float) n);
        if (y < top - 2.0f || y > bot + 2.0f) continue;
        g.setColour (pc == 0 ? tc::text.withAlpha (0.20f) : tc::text.withAlpha (0.08f));
        g.drawHorizontalLine ((int) y, left, right);
        g.setColour (n == target ? tc::cyan : tc::dim);
        g.setFont (tc::font (10.0f, n == target));
        g.drawText (noteName (n), juce::Rectangle<float> (b.getX() + 8.0f, y - 7.0f, 30.0f, 14.0f), juce::Justification::centredLeft);
    }

    auto build = [&] (const std::array<float, N>& a)
    {
        juce::Path p; bool pen = false;
        for (int i = 0; i < N; ++i)
        {
            const float v = a[(size_t) ((head + i) % N)];
            if (v < 0.0f) { pen = false; continue; }
            const float x = left + (right - left) * (float) i / (float) (N - 1), y = yOf (v);
            if (!pen) { p.startNewSubPath (x, y); pen = true; } else p.lineTo (x, y);
        }
        return p;
    };
    const auto pin = build (hin), pout = build (hout);
    const auto round = juce::PathStrokeType (1.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);

    g.setColour (tc::violet.withAlpha (0.55f));
    g.strokePath (pin, juce::PathStrokeType (1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    for (float wdt : { 9.0f, 5.0f })
    {
        g.setColour (tc::cyan.withAlpha (wdt > 6.0f ? 0.06f : 0.10f));
        g.strokePath (pout, juce::PathStrokeType (wdt, round.getJointStyle(), round.getEndStyle()));
    }
    g.setGradientFill (ColourGradient (tc::violet, left, 0, tc::cyan, right, 0, false));
    g.strokePath (pout, juce::PathStrokeType (2.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    const float lastOut = hout[(size_t) ((head + N - 1) % N)];
    if (lastOut >= 0.0f)
    {
        g.setColour (tc::cyan.withAlpha (0.25f)); g.fillEllipse (right - 8.0f, yOf (lastOut) - 8.0f, 16.0f, 16.0f);
        g.setColour (juce::Colours::white);       g.fillEllipse (right - 3.5f, yOf (lastOut) - 3.5f, 7.0f, 7.0f);
    }

    g.setGradientFill (ColourGradient (tc::panelA.withAlpha (0.95f), left, 0, tc::panelA.withAlpha (0.0f), left + 90.0f, 0, false));
    g.fillRect (juce::Rectangle<float> (left, b.getY(), 90.0f, b.getHeight()));
    g.restoreState();

    g.setFont (tc::font (10.0f, true));
    float lx = b.getRight() - 16.0f;
    for (auto item : { std::make_pair ("CORRECTED", tc::cyan), std::make_pair ("INPUT", tc::violet) })
    {
        const float tw = juce::GlyphArrangement::getStringWidth (tc::font (10.0f, true), item.first) + 2.0f;
        g.setColour (tc::dim); g.drawText (item.first, juce::Rectangle<float> (lx - tw, 8.0f, tw, 14.0f), juce::Justification::centredRight);
        g.setColour (item.second); g.fillEllipse (lx - tw - 11.0f, 12.0f, 6.0f, 6.0f);
        lx -= tw + 28.0f;
    }
    g.setColour (tc::stroke); g.drawRoundedRectangle (b.reduced (0.5f), 14.0f, 1.0f);
}

//==============================================================================
void NoteKeyboard::setState (uint16_t m, int a, int r)
{
    if (m != mask || a != active || r != root) { mask = m; active = a; root = r; repaint(); }
}

juce::Rectangle<float> NoteKeyboard::keyRect (int pc) const
{
    static const int whiteIdx[12] = { 0, -1, 1, -1, 2, 3, -1, 4, -1, 5, -1, 6 };
    auto b = getLocalBounds().toFloat();
    const float ww = b.getWidth() / 7.0f;
    if (!isBlack (pc)) return { b.getX() + (float) whiteIdx[pc] * ww, b.getY(), ww, b.getHeight() };
    const int left = whiteIdx[pc - 1];
    const float bw = ww * 0.62f;
    return { b.getX() + (float) (left + 1) * ww - bw * 0.5f, b.getY(), bw, b.getHeight() * 0.60f };
}

int NoteKeyboard::pcAt (juce::Point<float> p) const
{
    for (int pc = 0; pc < 12; ++pc) if (isBlack (pc) && keyRect (pc).contains (p)) return pc;
    for (int pc = 0; pc < 12; ++pc) if (!isBlack (pc) && keyRect (pc).contains (p)) return pc;
    return -1;
}

void NoteKeyboard::mouseDown (const juce::MouseEvent& e) { const int pc = pcAt (e.position); if (pc >= 0 && onToggle) onToggle (pc); }
void NoteKeyboard::mouseMove (const juce::MouseEvent& e)
{
    const int pc = pcAt (e.position);
    setMouseCursor (pc >= 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
    if (pc != hover) { hover = pc; repaint(); }
}

void NoteKeyboard::paint (Graphics& g)
{
    for (int pass = 0; pass < 2; ++pass)
        for (int pc = 0; pc < 12; ++pc)
        {
            const bool blk = isBlack (pc);
            if ((pass == 0) == blk) continue;
            auto r = keyRect (pc).reduced (blk ? 0.0f : 2.0f, 0.0f);
            r = r.withTrimmedTop (blk ? 0.0f : 0.0f).withTrimmedBottom (blk ? 0.0f : 2.0f);
            const bool on = (mask & (1u << pc)) != 0;
            const bool act = (pc == active);

            if (act) { g.setColour (tc::pink.withAlpha (0.22f)); g.fillRoundedRectangle (r.expanded (3.0f), 9.0f); }

            Colour a, c;
            if (!blk) { a = on ? Colour (0xffe4f8ff) : Colour (0xff1c2237); c = on ? Colour (0xff8fdcf2) : Colour (0xff141929); }
            else      { a = on ? Colour (0xff8a5cff) : Colour (0xff0b0e18); c = on ? Colour (0xff4a2bb8) : Colour (0xff080a12); }
            if (hover == pc) { a = a.brighter (0.15f); c = c.brighter (0.15f); }
            g.setGradientFill (ColourGradient (a, 0, r.getY(), c, 0, r.getBottom(), false));
            g.fillRoundedRectangle (r, 6.0f);
            g.setColour (act ? tc::pink : (blk ? Colour (0xff2a3150) : tc::stroke));
            g.drawRoundedRectangle (r, 6.0f, act ? 2.0f : 1.0f);

            if (!blk)
            {
                g.setColour (on ? Colour (0xff1a2340) : tc::dim);
                g.setFont (tc::font (11.0f, true));
                g.drawText (kNames[pc], r.withTrimmedBottom (8.0f), juce::Justification::centredBottom);
                if (pc == root) { g.setColour (tc::pink); g.fillEllipse (r.getCentreX() - 3.0f, r.getBottom() - 27.0f, 6.0f, 6.0f); }
            }
            else if (pc == root) { g.setColour (tc::pink); g.fillEllipse (r.getCentreX() - 3.0f, r.getBottom() - 12.0f, 6.0f, 6.0f); }
        }
}

//==============================================================================
void Readout::paint (Graphics& g)
{
    const float in = proc.meterInMidi.load(), out = proc.meterOutMidi.load(), sh = proc.meterShiftCents.load();
    const int tgt = proc.meterTarget.load();
    auto b = getLocalBounds().toFloat().reduced (16.0f, 10.0f);
    const float cw = b.getWidth() / 3.0f;

    auto cell = [&] (int i, const juce::String& cap, const juce::String& big, const juce::String& small, Colour col)
    {
        auto r = juce::Rectangle<float> (b.getX() + cw * (float) i, b.getY(), cw, b.getHeight());
        g.setColour (tc::dim);  g.setFont (tc::font (10.0f, true));
        g.drawText (cap, r.removeFromTop (14.0f), juce::Justification::centredLeft);
        g.setColour (col);      g.setFont (tc::font (28.0f, true));
        g.drawText (big, r.removeFromTop (36.0f), juce::Justification::centredLeft);
        g.setColour (tc::dim);  g.setFont (tc::font (11.0f));
        g.drawText (small, r.removeFromTop (16.0f), juce::Justification::centredLeft);
    };

    const bool voiced = in > 0.0f;
    auto centsOf = [] (float m) { return (int) std::lround ((m - std::round (m)) * 100.0f); };
    cell (0, "INPUT", voiced ? noteName ((int) std::lround (in)) : "--",
          voiced ? juce::String::formatted ("%+d cents", centsOf (in)) : "no pitch", tc::violet);
    cell (1, "TARGET", tgt >= 0 ? noteName (tgt) : "--", voiced ? "in scale" : " ", tc::cyan);
    cell (2, "SHIFT", voiced ? juce::String::formatted ("%+d", (int) std::lround (sh)) : "--", "cents", tc::text);
    juce::ignoreUnused (out);
}

//==============================================================================
TearedTuneEditor::TearedTuneEditor (TearedTuneProcessor& p)
    : AudioProcessorEditor (&p), proc (p), scope (p), readout (p),
      speed     (p.apvts, "speed",     "Retune Speed", [] (double v) { return v < 10.0 ? juce::String (v, 1) + " ms" : juce::String ((int) std::lround (v)) + " ms"; }),
      humanize  (p.apvts, "humanize",  "Humanize",     [] (double v) { return juce::String ((int) std::lround (v)) + "%"; }),
      amount    (p.apvts, "amount",    "Amount",       [] (double v) { return juce::String ((int) std::lround (v)) + "%"; }),
      transpose (p.apvts, "transpose", "Transpose",    [] (double v) { return (v > 0 ? "+" : "") + juce::String ((int) std::lround (v)) + " st"; }),
      detune    (p.apvts, "detune",    "Detune",       [] (double v) { return (v > 0.05 ? "+" : "") + juce::String ((int) std::lround (v)) + " ct"; }),
      mix       (p.apvts, "mix",       "Mix",          [] (double v) { return juce::String ((int) std::lround (v)) + "%"; }),
      output    (p.apvts, "output",    "Output",       [] (double v) { return (v > 0.05 ? "+" : "") + juce::String (v, 1) + " dB"; })
{
    setLookAndFeel (&lnf);
    setSize (900, 600);

    auto fillBox = [&] (juce::ComboBox& box, const juce::String& id)
    {
        if (auto* cp = dynamic_cast<juce::AudioParameterChoice*> (proc.apvts.getParameter (id)))
            box.addItemList (cp->choices, 1);
        addAndMakeVisible (box);
    };
    fillBox (keyBox, "key"); fillBox (scaleBox, "scale"); fillBox (rangeBox, "range");
    keyAtt   = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, "key", keyBox);
    scaleAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, "scale", scaleBox);
    rangeAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, "range", rangeBox);
    addAndMakeVisible (midiButton);
    midiAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, "midi", midiButton);

    addAndMakeVisible (scope); addAndMakeVisible (keyboard); addAndMakeVisible (readout);
    for (auto* k : { &speed, &humanize, &amount, &transpose, &detune, &mix, &output }) addAndMakeVisible (k);
    keyboard.onToggle = [this] (int pc) { toggleNote (pc); };

    tick();
    startTimerHz (30);
}

TearedTuneEditor::~TearedTuneEditor() { stopTimer(); setLookAndFeel (nullptr); }

void TearedTuneEditor::setBool (juce::RangedAudioParameter* p, bool v)
{
    if (p == nullptr) return;
    p->beginChangeGesture(); p->setValueNotifyingHost (v ? 1.0f : 0.0f); p->endChangeGesture();
}

void TearedTuneEditor::toggleNote (int pc)
{
    auto* scaleP = dynamic_cast<juce::AudioParameterChoice*> (proc.apvts.getParameter ("scale"));
    if (scaleP == nullptr) return;
    if (scaleP->getIndex() != tt::kCustomScale)
    {
        const uint16_t m = proc.getScaleMask();     // copy the current scale into the custom notes, then switch to Custom
        for (int i = 0; i < 12; ++i) setBool (proc.apvts.getParameter ("n" + juce::String (i)), (m & (1u << i)) != 0);
        scaleP->beginChangeGesture(); *scaleP = tt::kCustomScale; scaleP->endChangeGesture();
    }
    auto* np = proc.apvts.getParameter ("n" + juce::String (pc));
    if (np != nullptr) setBool (np, np->getValue() < 0.5f);
}

void TearedTuneEditor::tick()
{
    scope.tick();
    readout.repaint();
    const int tgt = proc.meterTarget.load();
    const int scaleIdx = (int) proc.apvts.getRawParameterValue ("scale")->load();
    const int root = scaleIdx == tt::kCustomScale ? -1 : (int) proc.apvts.getRawParameterValue ("key")->load();
    keyboard.setState ((uint16_t) proc.effectiveMask.load(), tgt >= 0 ? tgt % 12 : -1, root);
}

void TearedTuneEditor::resized()
{
    scopePanel = { 24, 84, 600, 256 };   speedPanel = { 640, 84, 236, 256 };
    kbPanel    = { 24, 354, 600, 116 };  knobPanel  = { 640, 354, 236, 116 };
    rowPanel   = { 320, 484, 556, 96 };

    keyBox.setBounds (372, 30, 76, 28);  scaleBox.setBounds (458, 30, 168, 28);
    rangeBox.setBounds (636, 30, 176, 28); midiButton.setBounds (822, 30, 54, 28);

    scope.setBounds (scopePanel);
    speed.setBounds (speedPanel.reduced (14, 12));
    keyboard.setBounds (kbPanel.getX() + 14, kbPanel.getY() + 28, kbPanel.getWidth() - 28, kbPanel.getHeight() - 38);
    humanize.setBounds (knobPanel.removeFromLeft (118).reduced (8, 10));
    amount.setBounds (knobPanel.reduced (8, 10));
    readout.setBounds (24, 484, 280, 96);
    auto row = rowPanel.reduced (6, 6); const int cw = row.getWidth() / 4;
    transpose.setBounds (row.removeFromLeft (cw).reduced (8, 2));
    detune.setBounds    (row.removeFromLeft (cw).reduced (8, 2));
    mix.setBounds       (row.removeFromLeft (cw).reduced (8, 2));
    output.setBounds    (row.reduced (8, 2));
    knobPanel = { 640, 354, 236, 116 };
}

void TearedTuneEditor::paint (Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    g.setGradientFill (ColourGradient (tc::bg1, 0, 0, tc::bg0, 0, b.getBottom(), false));
    g.fillAll();
    g.setGradientFill (ColourGradient (tc::violet.withAlpha (0.10f), 80.0f, 0.0f, Colour (0x00000000), 480.0f, 260.0f, true));
    g.fillRect (b);
    g.setGradientFill (ColourGradient (tc::cyan.withAlpha (0.07f), b.getRight(), b.getBottom(), Colour (0x00000000), b.getRight() - 420.0f, b.getBottom() - 260.0f, true));
    g.fillRect (b);

    // panels
    for (auto r : { speedPanel, kbPanel, knobPanel, rowPanel, juce::Rectangle<int> (24, 484, 280, 96) })
    {
        auto f = r.toFloat();
        g.setGradientFill (ColourGradient (tc::panelA, 0, f.getY(), tc::panelB, 0, f.getBottom(), false));
        g.fillRoundedRectangle (f, 14.0f);
        g.setColour (tc::stroke); g.drawRoundedRectangle (f.reduced (0.5f), 14.0f, 1.0f);
    }

    // logo
    juce::Path drop;
    const float dx = 44.0f, dy = 42.0f;
    drop.addEllipse (dx - 11.0f, dy - 7.0f, 22.0f, 22.0f);
    drop.addTriangle (dx, dy - 24.0f, dx - 9.6f, dy + 1.0f, dx + 9.6f, dy + 1.0f);
    g.setColour (tc::cyan.withAlpha (0.18f)); g.fillPath (drop, juce::AffineTransform::scale (1.35f, 1.35f, dx, dy + 3.0f));
    g.setGradientFill (ColourGradient (tc::cyan, dx, dy - 24.0f, tc::violet, dx, dy + 15.0f, false));
    g.fillPath (drop);
    g.setColour (juce::Colours::white.withAlpha (0.55f)); g.fillEllipse (dx - 6.0f, dy + 1.0f, 4.0f, 6.0f);

    g.setColour (tc::text); g.setFont (tc::font (28.0f, true));
    const float w1 = juce::GlyphArrangement::getStringWidth (tc::font (28.0f, true), "TEARED") + 2.0f;
    const float w2 = juce::GlyphArrangement::getStringWidth (tc::font (28.0f, true), "TUNE") + 2.0f;
    g.drawText ("TEARED", juce::Rectangle<float> (68.0f, 14.0f, w1, 32.0f), juce::Justification::centredLeft);
    g.setGradientFill (ColourGradient (tc::cyan, 68.0f + w1, 0, tc::violet, 68.0f + w1 + w2, 0, false));
    g.drawText ("TUNE", juce::Rectangle<float> (68.0f + w1, 14.0f, w2, 32.0f), juce::Justification::centredLeft);

    auto pill = juce::Rectangle<float> (68.0f + w1 + w2 + 10.0f, 22.0f, 38.0f, 18.0f);
    g.setColour (tc::pink.withAlpha (0.18f)); g.fillRoundedRectangle (pill, 9.0f);
    g.setColour (tc::pink); g.drawRoundedRectangle (pill, 9.0f, 1.0f);
    g.setFont (tc::font (11.0f, true)); g.drawText ("V4", pill, juce::Justification::centred);

    g.setColour (tc::dim); g.setFont (tc::font (10.0f, true));
    g.drawText ("AUTO PITCH CORRECTION", juce::Rectangle<float> (68.0f, 46.0f, 220.0f, 14.0f), juce::Justification::centredLeft);

    // combo captions
    g.drawText ("KEY",   juce::Rectangle<float> (376.0f, 14.0f, 60.0f, 14.0f), juce::Justification::centredLeft);
    g.drawText ("SCALE", juce::Rectangle<float> (462.0f, 14.0f, 80.0f, 14.0f), juce::Justification::centredLeft);
    g.drawText ("VOICE RANGE", juce::Rectangle<float> (640.0f, 14.0f, 120.0f, 14.0f), juce::Justification::centredLeft);
    g.drawText ("SCALE NOTES  -  CLICK A KEY TO TOGGLE IT", juce::Rectangle<float> (kbPanel.getX() + 18.0f, (float) kbPanel.getY() + 8.0f, 320.0f, 14.0f), juce::Justification::centredLeft);
}
