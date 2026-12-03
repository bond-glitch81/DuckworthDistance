#include "PluginEditor.h"
#include <BinaryData.h>

//==============================================================================
// Layout constants, in artwork pixels (the artwork is 1536 x 1024; the extra
// controls strip is drawn underneath it, 250 px tall).
namespace
{
    constexpr float kArtW   = 1536.0f;
    constexpr float kArtH   = 1024.0f;
    constexpr float kStripH = 250.0f;
    constexpr float kTotalH = kArtH + kStripH;

    using Rect = juce::Rectangle<float>;

    const Rect kPresetCover (585.0f, 8.0f, 330.0f, 38.0f);
    const Rect kPrevPreset  (520.0f, 4.0f, 60.0f, 46.0f);
    const Rect kNextPreset  (920.0f, 4.0f, 60.0f, 46.0f);

    const Rect kRoomLabel   (135.0f, 892.0f, 215.0f, 36.0f);
    const Rect kRoomPrev    (45.0f, 815.0f, 60.0f, 64.0f);
    const Rect kRoomNext    (380.0f, 815.0f, 60.0f, 64.0f);

    const Rect kModeRects[3] = { Rect (1338.0f, 791.0f, 147.0f, 42.0f),
                                 Rect (1338.0f, 839.0f, 147.0f, 42.0f),
                                 Rect (1338.0f, 886.0f, 147.0f, 42.0f) };
    const char* kModeNames[3] = { "Stereo", "Mono", "Mid/Side" };

    const Rect kMeterL (499.0f, 757.0f, 30.0f, 158.0f);
    const Rect kMeterR (1007.0f, 757.0f, 29.0f, 158.0f);

    const Rect kRadar (560.0f, 762.0f, 416.0f, 153.0f);
    constexpr float kRadarCx = 768.0f, kRadarCy = 915.0f, kRadarR0 = 52.0f, kRadarSpan = 95.0f;

    const Rect kStrip (0.0f, kArtH, kArtW, kStripH);

    juce::Font artFont (float size)
    {
        return juce::Font (juce::FontOptions (size, juce::Font::bold | juce::Font::italic));
    }

    juce::Image loadImage (const void* data, int size)
    {
        return juce::ImageFileFormat::loadFrom (data, (size_t) size);
    }

    struct KnobDef { const char* id; const void* cap; int capSize; float x, y, capR, capHalf; };
}

//==============================================================================
ArtKnob::ArtKnob (const juce::Image& capImage, float capRadiusArt, float capHalfArt, float ringRadiusArt)
    : cap (capImage), capR (capRadiusArt), capHalf (capHalfArt), ring (ringRadiusArt)
{
    setSliderStyle (juce::Slider::RotaryVerticalDrag);
    setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
    setMouseDragSensitivity (300);
    setScrollWheelEnabled (true);
}

void ArtKnob::paint (juce::Graphics& g)
{
    const float s = (float) getWidth() / (2.0f * extentArt());
    const auto  c = getLocalBounds().toFloat().getCentre();

    const float prop = (float) valueToProportionOfLength (getValue());
    const float ang  = juce::degreesToRadians (-135.0f + 270.0f * prop);     // from 12 o'clock, clockwise
    const juce::Point<float> dir (std::sin (ang), -std::cos (ang));

    g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);

    if (ring > 0.0f)
    {
        const float rr = ring * s;
        juce::ColourGradient grad (juce::Colour (0xff4a4560), c.x - rr * 0.5f, c.y - rr * 0.6f,
                                   juce::Colour (0xff0b0910), c.x + rr * 0.6f, c.y + rr * 0.7f, false);
        g.setGradientFill (grad);
        g.fillEllipse (c.x - rr, c.y - rr, rr * 2.0f, rr * 2.0f);
        g.setColour (juce::Colours::black.withAlpha (0.7f));
        g.drawEllipse (c.x - rr, c.y - rr, rr * 2.0f, rr * 2.0f, 2.0f * s);

        const float ar = rr * 0.87f;
        juce::Path track;
        track.addCentredArc (c.x, c.y, ar, ar, 0.0f, juce::degreesToRadians (-135.0f), juce::degreesToRadians (135.0f), true);
        g.setColour (juce::Colour (0xff5a5478));
        g.strokePath (track, juce::PathStrokeType (5.0f * s, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        juce::Path val;
        val.addCentredArc (c.x, c.y, ar, ar, 0.0f, juce::degreesToRadians (-135.0f), ang, true);
        g.setColour (juce::Colour (0xffffb020));
        g.strokePath (val, juce::PathStrokeType (5.0f * s, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    const float ch = capHalf * s;
    g.drawImage (cap, juce::Rectangle<float> (c.x - ch, c.y - ch, ch * 2.0f, ch * 2.0f), juce::RectanglePlacement::stretchToFit);

    // pointer
    const float r = capR * s;
    const float w = r * 0.115f;
    juce::Path p;
    p.startNewSubPath (c + dir * (r * 0.30f));
    p.lineTo (c + dir * (r * 0.93f));

    g.setColour (juce::Colour (0xff3a2a00).withAlpha (0.9f));
    g.strokePath (p, juce::PathStrokeType (w * 1.45f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (juce::Colour (0xffffd51a));
    g.strokePath (p, juce::PathStrokeType (w, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (juce::Colour (0xfffff2a0).withAlpha (0.8f));
    g.strokePath (p, juce::PathStrokeType (w * 0.35f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

//==============================================================================
DistanceAudioProcessorEditor::DistanceAudioProcessorEditor (DistanceAudioProcessor& p)
    : juce::AudioProcessorEditor (&p), audioProcessor (p)
{
    art = loadImage (BinaryData::gui_png, BinaryData::gui_pngSize);

    const KnobDef mainKnobs[] = {
        { "preDelay", BinaryData::cap_pre_png,    BinaryData::cap_pre_pngSize,     146.0f, 562.0f,  73.0f,  77.0f },
        { "width",    BinaryData::cap_width_png,  BinaryData::cap_width_pngSize,   409.0f, 562.0f,  69.0f,  73.0f },
        { "distance", BinaryData::cap_dist_png,   BinaryData::cap_dist_pngSize,    773.0f, 530.0f, 131.0f, 135.0f },
        { "level",    BinaryData::cap_level_png,  BinaryData::cap_level_pngSize,  1137.0f, 567.0f,  72.0f,  76.0f },
        { "ducking",  BinaryData::cap_duck_png,   BinaryData::cap_duck_pngSize,   1395.0f, 567.0f,  71.0f,  75.0f },
        { "filter",   BinaryData::cap_filter_png, BinaryData::cap_filter_pngSize, 1176.0f, 838.0f,  52.0f,  56.0f }
    };

    for (const auto& d : mainKnobs)
    {
        KnobEntry e;
        e.knob = std::make_unique<ArtKnob> (loadImage (d.cap, d.capSize), d.capR, d.capHalf, 0.0f);
        e.centreArt = { d.x, d.y };
        e.knob->setPopupDisplayEnabled (true, false, this);
        e.attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (p.apvts, d.id, *e.knob);
        addAndMakeVisible (*e.knob);
        knobs.push_back (std::move (e));
    }

    // extra controls strip (re-uses the Width knob cap, scaled down)
    const juce::Image smallCap = loadImage (BinaryData::cap_width_png, BinaryData::cap_width_pngSize);
    const char* stripIds[]    = { "azimuth", "elevation", "levelDrop", "air", "room", "mix" };
    const char* stripLabels[] = { "Azimuth", "Elevation", "Level Drop", "Air", "Room", "Mix" };

    for (int i = 0; i < 6; ++i)
    {
        KnobEntry e;
        e.knob = std::make_unique<ArtKnob> (smallCap, 46.0f, 46.0f * 73.0f / 69.0f, 72.0f);
        e.centreArt = { 128.0f + 256.0f * (float) i, kArtH + 130.0f };
        e.label = stripLabels[i];
        e.inStrip = true;
        e.knob->setPopupDisplayEnabled (true, false, this);
        e.attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (p.apvts, stripIds[i], *e.knob);
        addAndMakeVisible (*e.knob);
        knobs.push_back (std::move (e));
    }

    setResizable (true, true);
    getConstrainer()->setFixedAspectRatio ((double) kArtW / (double) kTotalH);
    setResizeLimits (768, 637, 1920, 1593);
    setSize (1000, 829);

    startTimerHz (30);
}

//==============================================================================
void DistanceAudioProcessorEditor::resized()
{
    const float s = scale();
    for (auto& k : knobs)
    {
        const float e = k.knob->extentArt();
        const juce::Rectangle<float> r (k.centreArt.x - e, k.centreArt.y - e, e * 2.0f, e * 2.0f);
        k.knob->setBounds ((r * s).toNearestInt());
    }
}

void DistanceAudioProcessorEditor::repaintArt (juce::Rectangle<float> r)
{
    repaint ((r * scale()).getSmallestIntegerContainer().expanded (3));
}

float DistanceAudioProcessorEditor::getParam (const char* id) const
{
    return audioProcessor.apvts.getRawParameterValue (id)->load();
}

void DistanceAudioProcessorEditor::setParam (const char* id, float v)
{
    if (auto* prm = audioProcessor.apvts.getParameter (id))
        prm->setValueNotifyingHost (prm->convertTo0to1 (v));
}

//==============================================================================
void DistanceAudioProcessorEditor::timerCallback()
{
    auto toFrac = [] (float peak)
    {
        const float db = juce::Decibels::gainToDecibels (peak, -60.0f);
        return juce::jlimit (0.0f, 1.0f, (db + 60.0f) / 60.0f);
    };
    meterIn  = juce::jmax (toFrac (audioProcessor.inPeak.exchange  (0.0f)), meterIn  - 0.05f);
    meterOut = juce::jmax (toFrac (audioProcessor.outPeak.exchange (0.0f)), meterOut - 0.05f);

    repaintArt (kMeterL);
    repaintArt (kMeterR);
    repaintArt (kRadar);

    // everything else only when a parameter or the preset changed
    float sig = (float) audioProcessor.getCurrentProgram() * 1.7f;
    const char* ids[] = { "distance", "preDelay", "width", "level", "ducking", "roomType", "filter", "mode",
                          "azimuth", "elevation", "levelDrop", "air", "room", "mix" };
    float w = 1.0f;
    for (auto* id : ids) { sig += getParam (id) * w; w += 0.37f; }

    if (sig != lastSignature)
    {
        lastSignature = sig;
        repaintArt (kPresetCover);
        repaintArt (kRoomLabel);
        repaintArt (Rect (1330.0f, 785.0f, 165.0f, 150.0f));
        repaintArt (kStrip);
    }
}

//==============================================================================
void DistanceAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0xff0b0a10));

    g.addTransform (juce::AffineTransform::scale (scale()));
    g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
    g.drawImageAt (art, 0, 0);

    drawPresetBar (g);
    drawRoom (g);
    drawMode (g);
    drawMeters (g);
    drawRadar (g);
    drawStrip (g);
}

void DistanceAudioProcessorEditor::drawPresetBar (juce::Graphics& g)
{
    g.setColour (juce::Colour (0xff101014));
    g.fillRect (kPresetCover);

    const auto name = audioProcessor.getProgramName (audioProcessor.getCurrentProgram());
    g.setFont (juce::Font (juce::FontOptions (26.0f, juce::Font::bold)));
    g.setColour (juce::Colour (0xffe9e6f0));
    g.drawText ("Preset:  " + name, kPresetCover.toNearestInt(), juce::Justification::centred, false);
}

void DistanceAudioProcessorEditor::drawRoom (juce::Graphics& g)
{
    g.setColour (juce::Colour (0xff191418));
    g.fillRect (kRoomLabel);

    const int idx = juce::jlimit (0, 4, (int) getParam ("roomType"));
    static const char* names[5] = { "Booth", "Small Room", "Large Studio", "Hall", "Cathedral" };
    g.setFont (artFont (28.0f));
    g.setColour (juce::Colour (0xffffd23a));
    g.drawText (names[idx], kRoomLabel.toNearestInt(), juce::Justification::centred, false);
}

void DistanceAudioProcessorEditor::drawMode (juce::Graphics& g)
{
    const int mode = juce::jlimit (0, 2, (int) getParam ("mode"));

    for (int i = 0; i < 3; ++i)
    {
        const auto r = kModeRects[i];
        const bool on = (i == mode);

        juce::ColourGradient grad (on ? juce::Colour (0xffffe14a) : juce::Colour (0xff463b4b), r.getX(), r.getY(),
                                   on ? juce::Colour (0xfff2b400) : juce::Colour (0xff2a252d), r.getX(), r.getBottom(), false);
        g.setGradientFill (grad);
        g.fillRoundedRectangle (r, 13.0f);
        g.setColour (on ? juce::Colour (0xff6b4a00) : juce::Colour (0xff15121a));
        g.drawRoundedRectangle (r.reduced (1.0f), 13.0f, 2.5f);

        g.setFont (artFont (26.0f));
        g.setColour (on ? juce::Colour (0xff2a1a00) : juce::Colour (0xfff2ecf6));
        g.drawText (kModeNames[i], r.toNearestInt(), juce::Justification::centred, false);
    }
}

static void drawMeter (juce::Graphics& g, juce::Rectangle<float> r, float level01)
{
    g.setColour (juce::Colour (0xff0f1303));
    g.fillRect (r.expanded (1.0f));

    constexpr int   n   = 14;
    constexpr float gap = 3.0f;
    const float h = (r.getHeight() - gap * (float) (n + 1)) / (float) n;

    for (int i = 0; i < n; ++i)
    {
        const float t = (float) i / (float) (n - 1);
        juce::Colour c = t < 0.6f  ? juce::Colour (0xff2fe53b).interpolatedWith (juce::Colour (0xffd7e82a), t / 0.6f)
                       : t < 0.85f ? juce::Colour (0xffd7e82a).interpolatedWith (juce::Colour (0xffffc928), (t - 0.6f) / 0.25f)
                                   : juce::Colour (0xffffc928).interpolatedWith (juce::Colour (0xffff6a2a), (t - 0.85f) / 0.15f);

        const bool lit = level01 > (float) i / (float) n;
        g.setColour (lit ? c : c.withAlpha (0.13f));
        const float y = r.getBottom() - gap - (float) (i + 1) * h - (float) i * gap;
        g.fillRoundedRectangle (r.getX() + 2.0f, y, r.getWidth() - 4.0f, h, 2.0f);
    }
}

void DistanceAudioProcessorEditor::drawMeters (juce::Graphics& g)
{
    drawMeter (g, kMeterL, meterIn);
    drawMeter (g, kMeterR, meterOut);
}

void DistanceAudioProcessorEditor::drawRadar (juce::Graphics& g)
{
    g.saveState();
    g.reduceClipRegion (kRadar.toNearestInt());

    const float dN  = getParam ("distance");
    float azDeg     = getParam ("azimuth");
    const bool behind = std::abs (azDeg) > 90.0f;
    if (behind)
        azDeg = (azDeg > 0.0f ? 1.0f : -1.0f) * (180.0f - std::abs (azDeg));

    const float a  = juce::degreesToRadians (azDeg);
    const float r  = kRadarR0 + kRadarSpan * dN;
    const float x  = kRadarCx + r * std::sin (a);
    const float y  = kRadarCy - r * std::cos (a);
    const float sz = 15.0f - 7.0f * dN;

    // beam from the listener
    g.setColour (juce::Colour (0xffffb020).withAlpha (0.25f));
    g.drawLine (kRadarCx, kRadarCy - 38.0f, x, y, 2.0f);

    juce::ColourGradient glow (juce::Colour (0xffffe08a).withAlpha (behind ? 0.35f : 0.9f), x, y,
                               juce::Colour (0xffffb020).withAlpha (0.0f), x + sz * 2.4f, y, true);
    g.setGradientFill (glow);
    g.fillEllipse (x - sz * 2.4f, y - sz * 2.4f, sz * 4.8f, sz * 4.8f);

    if (behind)
    {
        g.setColour (juce::Colour (0xffffd23a));
        g.drawEllipse (x - sz * 0.6f, y - sz * 0.6f, sz * 1.2f, sz * 1.2f, 2.5f);
    }
    else
    {
        g.setColour (juce::Colour (0xffffd23a));
        g.fillEllipse (x - sz * 0.6f, y - sz * 0.6f, sz * 1.2f, sz * 1.2f);
        g.setColour (juce::Colours::white.withAlpha (0.9f));
        g.fillEllipse (x - sz * 0.25f, y - sz * 0.25f, sz * 0.5f, sz * 0.5f);
    }

    g.restoreState();
}

void DistanceAudioProcessorEditor::drawStrip (juce::Graphics& g)
{
    // panel
    juce::ColourGradient bg (juce::Colour (0xff2e1d58), 0.0f, kArtH, juce::Colour (0xff140c27), 0.0f, kTotalH, false);
    g.setGradientFill (bg);
    g.fillRect (kStrip);

    juce::ColourGradient rim (juce::Colour (0xffff4fa3), 0.0f, 0.0f, juce::Colour (0xff35c6ff), kArtW, 0.0f, false);
    rim.addColour (0.5, juce::Colour (0xffffb020));
    g.setGradientFill (rim);
    g.fillRect (0.0f, kArtH, kArtW, 8.0f);

    g.setColour (juce::Colour (0xff0b0716));
    g.fillRect (0.0f, kTotalH - 6.0f, kArtW, 6.0f);

    for (auto& k : knobs)
    {
        if (! k.inStrip)
            continue;

        const float x = k.centreArt.x;

        // yellow label tab, like the ones in the artwork
        const Rect tab (x - 98.0f, kArtH + 22.0f, 196.0f, 46.0f);
        juce::ColourGradient tg (juce::Colour (0xffffe14a), tab.getX(), tab.getY(),
                                 juce::Colour (0xfff2b000), tab.getX(), tab.getBottom(), false);
        g.setGradientFill (tg);
        g.fillRoundedRectangle (tab, 16.0f);
        g.setColour (juce::Colour (0xff2a1a00));
        g.drawRoundedRectangle (tab.reduced (1.5f), 16.0f, 3.0f);
        g.setFont (artFont (30.0f));
        g.drawText (k.label, tab.toNearestInt(), juce::Justification::centred, false);

        // live value
        g.setFont (artFont (26.0f));
        g.setColour (juce::Colour (0xffffd23a));
        g.drawText (k.knob->getTextFromValue (k.knob->getValue()),
                    juce::Rectangle<int> ((int) x - 110, (int) (kTotalH - 38.0f), 220, 30),
                    juce::Justification::centred, false);
    }
}

//==============================================================================
void DistanceAudioProcessorEditor::updateFromRadar (juce::Point<float> p)
{
    const float dx = p.x - kRadarCx;
    const float dy = kRadarCy - p.y;
    const float r  = std::hypot (dx, dy);

    float az = juce::radiansToDegrees (std::atan2 (dx, dy));
    if (dy < 0.0f)
        az = dx >= 0.0f ? 90.0f : -90.0f;

    setParam ("azimuth",  juce::jlimit (-90.0f, 90.0f, az));
    setParam ("distance", juce::jlimit (0.0f, 1.0f, (r - kRadarR0) / kRadarSpan));
}

void DistanceAudioProcessorEditor::mouseDown (const juce::MouseEvent& e)
{
    const auto p  = e.position / scale();
    auto& proc    = audioProcessor;
    const int n   = proc.getNumPrograms();

    if (kPrevPreset.contains (p)) { proc.setCurrentProgram ((proc.getCurrentProgram() + n - 1) % n); return; }
    if (kNextPreset.contains (p)) { proc.setCurrentProgram ((proc.getCurrentProgram() + 1) % n);     return; }

    const int room = juce::jlimit (0, 4, (int) getParam ("roomType"));
    if (kRoomPrev.contains (p)) { setParam ("roomType", (float) ((room + 4) % 5)); return; }
    if (kRoomNext.contains (p)) { setParam ("roomType", (float) ((room + 1) % 5)); return; }

    for (int i = 0; i < 3; ++i)
        if (kModeRects[i].contains (p)) { setParam ("mode", (float) i); return; }

    if (kRadar.contains (p))
    {
        radarDrag = true;
        if (auto* a = proc.apvts.getParameter ("azimuth"))  a->beginChangeGesture();
        if (auto* d = proc.apvts.getParameter ("distance")) d->beginChangeGesture();
        updateFromRadar (p);
    }
}

void DistanceAudioProcessorEditor::mouseDrag (const juce::MouseEvent& e)
{
    if (radarDrag)
        updateFromRadar (e.position / scale());
}

void DistanceAudioProcessorEditor::mouseUp (const juce::MouseEvent&)
{
    if (radarDrag)
    {
        radarDrag = false;
        if (auto* a = audioProcessor.apvts.getParameter ("azimuth"))  a->endChangeGesture();
        if (auto* d = audioProcessor.apvts.getParameter ("distance")) d->endChangeGesture();
    }
}
