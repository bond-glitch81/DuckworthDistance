#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
    constexpr float kPi             = juce::MathConstants<float>::pi;
    constexpr float kMaxItdSeconds  = 0.00066f;
    constexpr float kMaxPreDelaySec = 0.25f;
    constexpr int   kChunk          = 16;

    const float kRoomSize[5] = { 0.15f, 0.35f, 0.60f, 0.80f, 0.95f };
    const float kRoomDamp[5] = { 0.60f, 0.50f, 0.40f, 0.30f, 0.20f };

    struct Preset
    {
        const char* name;
        float distance, preDelay, width, level, ducking;
        int   roomType;
        float filter;
        int   mode;
        float azimuth, elevation, levelDrop, air, room, mix;
    };

    //                     dist  pre   width level duck  room filt  mode az    el    drop  air   room  mix
    const Preset kPresets[] = {
        { "Far Away Dream",   0.69f, 175.f, 0.69f, 0.69f, 0.665f, 2,  0.00f, 0,    0.f,   0.f, 0.6f, 0.6f, 0.50f, 1.f },
        { "Up Close",         0.05f,  10.f, 0.50f, 0.85f, 0.20f,  0,  0.00f, 0,    0.f,   0.f, 0.5f, 0.4f, 0.15f, 1.f },
        { "Back Row",         0.50f,  40.f, 0.60f, 0.80f, 0.50f,  3,  0.10f, 0,    0.f,   0.f, 0.6f, 0.6f, 0.50f, 1.f },
        { "Next Room",        0.55f,  25.f, 0.40f, 0.75f, 0.40f,  1,  0.30f, 0,   60.f,   0.f, 0.7f, 0.9f, 0.30f, 1.f },
        { "Across The Street",0.80f,  60.f, 0.50f, 0.70f, 0.60f,  2,  0.35f, 0,  -45.f,   0.f, 0.8f, 0.9f, 0.35f, 1.f },
        { "Cathedral Echo",   0.70f, 120.f, 0.85f, 0.75f, 0.70f,  4, -0.10f, 0,    0.f,   0.f, 0.5f, 0.5f, 0.80f, 1.f },
        { "Behind You",       0.35f,  15.f, 0.50f, 0.80f, 0.30f,  1,  0.00f, 0,  160.f,   0.f, 0.6f, 0.7f, 0.30f, 1.f },
        { "Overhead",         0.40f,  20.f, 0.60f, 0.80f, 0.30f,  2,  0.00f, 0,    0.f,  70.f, 0.6f, 0.6f, 0.40f, 1.f }
    };
    constexpr int kNumPresets = (int) (sizeof (kPresets) / sizeof (kPresets[0]));
}

//==============================================================================
juce::AudioProcessorValueTreeState::ParameterLayout DistanceAudioProcessor::createLayout()
{
    using namespace juce;
    using P = AudioParameterFloat;
    using A = AudioParameterFloatAttributes;

    AudioProcessorValueTreeState::ParameterLayout layout;

    auto pctText = [] (float v, int) -> String { return String (roundToInt (v * 100.0f)) + " %"; };
    auto pctFrom = [] (const String& t) { return t.getFloatValue() / 100.0f; };
    auto degText = [] (float v, int) -> String { return String (roundToInt (v)) + " deg"; };
    auto degFrom = [] (const String& t) { return t.getFloatValue(); };

    // ---- main interface controls ------------------------------------------------
    layout.add (std::make_unique<P> (ParameterID { "distance", 1 }, "Distance",
        NormalisableRange<float> (0.0f, 1.0f, 0.001f), 0.69f,
        A().withStringFromValueFunction ([] (float v, int) -> String { return String (std::pow (100.0f, v), 1) + " m"; })
           .withValueFromStringFunction ([] (const String& t) { return std::log (jmax (1.0f, t.getFloatValue())) / std::log (100.0f); })));

    layout.add (std::make_unique<P> (ParameterID { "preDelay", 1 }, "Pre Delay",
        NormalisableRange<float> (0.0f, 250.0f, 0.1f), 175.0f,
        A().withStringFromValueFunction ([] (float v, int) -> String { return String (roundToInt (v)) + " ms"; })
           .withValueFromStringFunction ([] (const String& t) { return t.getFloatValue(); })));

    layout.add (std::make_unique<P> (ParameterID { "width", 1 }, "Width",
        NormalisableRange<float> (0.0f, 1.0f, 0.001f), 0.69f,
        A().withStringFromValueFunction (pctText).withValueFromStringFunction (pctFrom)));

    layout.add (std::make_unique<P> (ParameterID { "level", 1 }, "Level",
        NormalisableRange<float> (0.0f, 1.0f, 0.001f), 0.69f,
        A().withStringFromValueFunction ([] (float v, int) -> String
            { return v < 0.002f ? String ("-inf") : String (40.0f * std::log10 (v), 1) + " dB"; })
           .withValueFromStringFunction ([] (const String& t) { return std::pow (10.0f, t.getFloatValue() / 40.0f); })));

    layout.add (std::make_unique<P> (ParameterID { "ducking", 1 }, "Ducking",
        NormalisableRange<float> (0.0f, 1.0f, 0.001f), 0.665f,
        A().withStringFromValueFunction (pctText).withValueFromStringFunction (pctFrom)));

    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "roomType", 1 }, "Room Size",
        StringArray { "Booth", "Small Room", "Large Studio", "Hall", "Cathedral" }, 2));

    layout.add (std::make_unique<P> (ParameterID { "filter", 1 }, "Filter",
        NormalisableRange<float> (-1.0f, 1.0f, 0.001f), 0.0f,
        A().withStringFromValueFunction ([] (float v, int) -> String
            {
                if (std::abs (v) < 0.02f) return String ("Off");
                if (v < 0.0f) return "Low cut " + String (roundToInt (20.0f * std::pow (50.0f, -v))) + " Hz";
                return "High cut " + String (20.0f * std::pow (0.05f, v), 1) + " kHz";
            })
           .withValueFromStringFunction ([] (const String& t) { return t.getFloatValue(); })));

    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "mode", 1 }, "Mode",
        StringArray { "Stereo", "Mono", "Mid/Side" }, 0));

    // ---- extra 3D-placement controls ---------------------------------------------
    layout.add (std::make_unique<P> (ParameterID { "azimuth", 1 }, "Azimuth",
        NormalisableRange<float> (-180.0f, 180.0f, 0.1f), 0.0f,
        A().withStringFromValueFunction (degText).withValueFromStringFunction (degFrom)));

    layout.add (std::make_unique<P> (ParameterID { "elevation", 1 }, "Elevation",
        NormalisableRange<float> (-90.0f, 90.0f, 0.1f), 0.0f,
        A().withStringFromValueFunction (degText).withValueFromStringFunction (degFrom)));

    layout.add (std::make_unique<P> (ParameterID { "levelDrop", 1 }, "Level Drop",
        NormalisableRange<float> (0.0f, 1.0f, 0.001f), 0.6f,
        A().withStringFromValueFunction (pctText).withValueFromStringFunction (pctFrom)));

    layout.add (std::make_unique<P> (ParameterID { "air", 1 }, "Air Absorption",
        NormalisableRange<float> (0.0f, 1.0f, 0.001f), 0.6f,
        A().withStringFromValueFunction (pctText).withValueFromStringFunction (pctFrom)));

    layout.add (std::make_unique<P> (ParameterID { "room", 1 }, "Room Amount",
        NormalisableRange<float> (0.0f, 1.0f, 0.001f), 0.5f,
        A().withStringFromValueFunction (pctText).withValueFromStringFunction (pctFrom)));

    layout.add (std::make_unique<P> (ParameterID { "mix", 1 }, "Mix",
        NormalisableRange<float> (0.0f, 1.0f, 0.001f), 1.0f,
        A().withStringFromValueFunction (pctText).withValueFromStringFunction (pctFrom)));

    return layout;
}

//==============================================================================
DistanceAudioProcessor::DistanceAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createLayout())
{
    pDistance  = apvts.getRawParameterValue ("distance");
    pPreDelay  = apvts.getRawParameterValue ("preDelay");
    pWidth     = apvts.getRawParameterValue ("width");
    pLevel     = apvts.getRawParameterValue ("level");
    pDucking   = apvts.getRawParameterValue ("ducking");
    pRoomType  = apvts.getRawParameterValue ("roomType");
    pFilter    = apvts.getRawParameterValue ("filter");
    pMode      = apvts.getRawParameterValue ("mode");
    pAzimuth   = apvts.getRawParameterValue ("azimuth");
    pElevation = apvts.getRawParameterValue ("elevation");
    pLevelDrop = apvts.getRawParameterValue ("levelDrop");
    pAir       = apvts.getRawParameterValue ("air");
    pRoom      = apvts.getRawParameterValue ("room");
    pMix       = apvts.getRawParameterValue ("mix");
}

bool DistanceAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& out = layouts.getMainOutputChannelSet();
    const auto& in  = layouts.getMainInputChannelSet();
    return out == juce::AudioChannelSet::stereo()
        && (in == juce::AudioChannelSet::stereo() || in == juce::AudioChannelSet::mono());
}

//==============================================================================
int DistanceAudioProcessor::getNumPrograms() { return kNumPresets; }

const juce::String DistanceAudioProcessor::getProgramName (int index)
{
    return juce::isPositiveAndBelow (index, kNumPresets) ? juce::String (kPresets[index].name) : juce::String();
}

void DistanceAudioProcessor::setCurrentProgram (int index)
{
    index = juce::jlimit (0, kNumPresets - 1, index);
    currentPreset = index;
    const auto& p = kPresets[index];

    auto set = [this] (const char* id, float v)
    {
        if (auto* prm = apvts.getParameter (id))
            prm->setValueNotifyingHost (prm->convertTo0to1 (v));
    };

    set ("distance",  p.distance);
    set ("preDelay",  p.preDelay);
    set ("width",     p.width);
    set ("level",     p.level);
    set ("ducking",   p.ducking);
    set ("roomType",  (float) p.roomType);
    set ("filter",    p.filter);
    set ("mode",      (float) p.mode);
    set ("azimuth",   p.azimuth);
    set ("elevation", p.elevation);
    set ("levelDrop", p.levelDrop);
    set ("air",       p.air);
    set ("room",      p.room);
    set ("mix",       p.mix);

    apvts.state.setProperty ("preset", index, nullptr);
}

//==============================================================================
void DistanceAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    sr = sampleRate;

    juce::dsp::ProcessSpec spec;
    spec.sampleRate       = sampleRate;
    spec.maximumBlockSize = (juce::uint32) juce::jmax (1, samplesPerBlock);
    spec.numChannels      = 2;

    for (auto* f : { &airLP, &shadowL, &shadowR, &outLP })
    {
        f->prepare (spec);
        f->setType (juce::dsp::StateVariableTPTFilterType::lowpass);
        f->reset();
    }
    for (auto* f : { &elevHP, &outHP })
    {
        f->prepare (spec);
        f->setType (juce::dsp::StateVariableTPTFilterType::highpass);
        f->reset();
    }

    itdL.setMaximumDelayInSamples ((int) std::ceil (kMaxItdSeconds * sampleRate) + 4);
    itdR.setMaximumDelayInSamples ((int) std::ceil (kMaxItdSeconds * sampleRate) + 4);
    preDelay.setMaximumDelayInSamples ((int) std::ceil (kMaxPreDelaySec * sampleRate) + 8);
    for (auto* d : { &itdL, &itdR, &preDelay })
    {
        d->prepare (spec);
        d->reset();
    }

    reverb.setSampleRate (sampleRate);
    reverb.reset();
    duckEnv = 0.0f;

    for (auto* s : { &distSm, &preSm, &widthSm, &levelSm, &duckSm, &filtSm, &azSm, &elSm, &dropSm, &airSm, &roomSm, &mixSm })
        s->reset (sampleRate, 0.06);
    preSm.reset (sampleRate, 0.12);

    distSm.setCurrentAndTargetValue  (pDistance->load());
    preSm.setCurrentAndTargetValue   (pPreDelay->load());
    widthSm.setCurrentAndTargetValue (pWidth->load());
    levelSm.setCurrentAndTargetValue (pLevel->load() * pLevel->load());
    duckSm.setCurrentAndTargetValue  (pDucking->load());
    filtSm.setCurrentAndTargetValue  (pFilter->load());
    azSm.setCurrentAndTargetValue    (pAzimuth->load());
    elSm.setCurrentAndTargetValue    (pElevation->load());
    dropSm.setCurrentAndTargetValue  (pLevelDrop->load());
    airSm.setCurrentAndTargetValue   (pAir->load());
    roomSm.setCurrentAndTargetValue  (pRoom->load());
    mixSm.setCurrentAndTargetValue   (pMix->load());
}

//==============================================================================
void DistanceAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int numSamples = buffer.getNumSamples();
    const int numIn      = getTotalNumInputChannels();
    const bool stereoIn  = numIn > 1;

    if (buffer.getNumChannels() < 2)
        return;

    for (int ch = numIn; ch < buffer.getNumChannels(); ++ch)
        buffer.clear (ch, 0, numSamples);

    distSm.setTargetValue  (pDistance->load());
    preSm.setTargetValue   (pPreDelay->load());
    widthSm.setTargetValue (pWidth->load());
    levelSm.setTargetValue (pLevel->load() * pLevel->load());
    duckSm.setTargetValue  (pDucking->load());
    filtSm.setTargetValue  (pFilter->load());
    azSm.setTargetValue    (pAzimuth->load());
    elSm.setTargetValue    (pElevation->load());
    dropSm.setTargetValue  (pLevelDrop->load());
    airSm.setTargetValue   (pAir->load());
    roomSm.setTargetValue  (pRoom->load());
    mixSm.setTargetValue   (pMix->load());

    const int mode     = juce::jlimit (0, 2, (int) pMode->load());
    const int roomType = juce::jlimit (0, 4, (int) pRoomType->load());

    const float srF = (float) sr;
    auto clampHz = [srF] (float hz) { return juce::jlimit (20.0f, 0.45f * srF, hz); };

    const float envAtk = 1.0f - std::exp (-1.0f / (0.005f * srF));
    const float envRel = 1.0f - std::exp (-1.0f / (0.200f * srF));

    float* L = buffer.getWritePointer (0);
    float* R = buffer.getWritePointer (1);

    float dryL[kChunk], dryR[kChunk], wetL[kChunk], wetR[kChunk], revL[kChunk], revR[kChunk], duckG[kChunk];
    float inPk = 0.0f, outPk = 0.0f;

    for (int start = 0; start < numSamples; start += kChunk)
    {
        const int n = juce::jmin (kChunk, numSamples - start);

        // ---- control-rate update -------------------------------------------------
        const float dNorm    = distSm.skip (n);
        const float preMs    = preSm.skip (n);
        const float sideGain = 2.0f * widthSm.skip (n);
        const float lvl      = levelSm.skip (n);
        const float duck     = duckSm.skip (n);
        const float filt     = filtSm.skip (n);
        const float az       = azSm.skip (n) * kPi / 180.0f;
        const float el       = elSm.skip (n);
        const float drop     = dropSm.skip (n);
        const float air      = airSm.skip (n);
        const float room     = roomSm.skip (n);
        const float mix      = mixSm.skip (n);

        const float d       = std::pow (100.0f, dNorm);         // 1 m .. 100 m
        const float lateral = std::sin (az);                    // -1 left .. +1 right
        const float back    = juce::jmax (0.0f, -std::cos (az)); // 0 front .. 1 behind

        // distance: level drop + air absorption
        const float gDist  = std::pow (1.0f / juce::jmax (d, 1.0f), drop);
        const float airCut = 20000.0f * std::pow (0.075f, air * dNorm);
        const float bckCut = 20000.0f * std::pow (0.20f, back);
        airLP.setCutoffFrequency (clampHz (juce::jmin (airCut, bckCut)));

        // elevation: tilt the top end
        const float elevGain = juce::Decibels::decibelsToGain (el / 90.0f * 5.0f);
        elevHP.setCutoffFrequency (clampHz (6000.0f));

        // azimuth: balance + interaural delay + head shadow
        const float theta = (lateral * 0.85f * 0.5f + 0.5f) * kPi * 0.5f;
        const float gL    = juce::jmin (1.0f, 1.41421356f * std::cos (theta));
        const float gR    = juce::jmin (1.0f, 1.41421356f * std::sin (theta));
        const float itd   = std::abs (lateral) * kMaxItdSeconds * srF;
        const float itdDelayL = lateral > 0.0f ? itd : 0.0f;
        const float itdDelayR = lateral < 0.0f ? itd : 0.0f;
        const float shadowCut = clampHz (20000.0f * std::pow (0.15f, std::abs (lateral)));
        shadowL.setCutoffFrequency (lateral > 0.0f ? shadowCut : clampHz (20000.0f));
        shadowR.setCutoffFrequency (lateral < 0.0f ? shadowCut : clampHz (20000.0f));

        // mid/side mode: the side signal collapses with distance
        const float sideNarrow = 1.0f - 0.85f * dNorm;

        // room: further away = more reverb
        const float send       = room * (0.1f + 0.9f * dNorm) * 1.5f;
        const float preSamples = juce::jlimit (0.0f, kMaxPreDelaySec * srF, preMs * 0.001f * srF);
        juce::Reverb::Parameters rp;
        rp.roomSize   = kRoomSize[roomType];
        rp.damping    = juce::jlimit (0.0f, 1.0f, kRoomDamp[roomType] + 0.4f * dNorm);
        rp.wetLevel   = 0.33f;
        rp.dryLevel   = 0.0f;
        rp.width      = 1.0f;
        rp.freezeMode = 0.0f;
        reverb.setParameters (rp);

        // post filter: left of centre = low cut, right of centre = high cut
        const bool filterOn = std::abs (filt) > 0.01f;
        outHP.setCutoffFrequency (clampHz (filt < 0.0f ? 20.0f * std::pow (50.0f, -filt) : 20.0f));
        outLP.setCutoffFrequency (clampHz (filt > 0.0f ? 20000.0f * std::pow (0.05f, filt) : 20000.0f));

        // ---- per-sample ----------------------------------------------------------
        for (int i = 0; i < n; ++i)
        {
            const float inL = L[start + i];
            const float inR = stereoIn ? R[start + i] : inL;
            dryL[i] = inL;
            dryR[i] = inR;
            inPk = juce::jmax (inPk, std::abs (inL), std::abs (inR));

            const float mono = 0.5f * (inL + inR);

            // ducking envelope follower (drives reverb attenuation)
            const float ab = std::abs (mono);
            duckEnv += (ab > duckEnv ? envAtk : envRel) * (ab - duckEnv);
            duckG[i] = 1.0f / (1.0f + duck * 10.0f * duckEnv);

            float xa, xb;
            if (mode == 0)      { xa = inL;  xb = inR; }
            else if (mode == 1) { xa = mono; xb = mono; }
            else                { xa = mono; xb = 0.5f * (inL - inR) * sideNarrow; }

            float ya = airLP.processSample (0, xa);
            float yb = airLP.processSample (1, xb);
            ya += (elevGain - 1.0f) * elevHP.processSample (0, ya);
            yb += (elevGain - 1.0f) * elevHP.processSample (1, yb);
            ya *= gDist;
            yb *= gDist;

            float eL, eR;
            if (mode == 0)      { eL = ya * gL;        eR = yb * gR; }
            else if (mode == 1) { eL = ya * gL;        eR = ya * gR; }
            else                { eL = ya * gL + yb;   eR = ya * gR - yb; }

            preDelay.pushSample (0, mono * send);
            const float rv = preDelay.popSample (0, preSamples);
            revL[i] = rv;
            revR[i] = rv;

            itdL.pushSample (0, eL);
            itdR.pushSample (0, eR);
            wetL[i] = shadowL.processSample (0, itdL.popSample (0, itdDelayL));
            wetR[i] = shadowR.processSample (0, itdR.popSample (0, itdDelayR));
        }

        reverb.processStereo (revL, revR, n);

        for (int i = 0; i < n; ++i)
        {
            float wl = wetL[i] + revL[i] * duckG[i];
            float wr = wetR[i] + revR[i] * duckG[i];

            // width (mid/side on the wet bus)
            const float m = 0.5f * (wl + wr);
            const float s = 0.5f * (wl - wr) * sideGain;
            wl = m + s;
            wr = m - s;

            if (filterOn)
            {
                wl = outLP.processSample (0, outHP.processSample (0, wl));
                wr = outLP.processSample (1, outHP.processSample (1, wr));
            }

            const float oL = (dryL[i] * (1.0f - mix) + wl * mix) * lvl;
            const float oR = (dryR[i] * (1.0f - mix) + wr * mix) * lvl;
            L[start + i] = oL;
            R[start + i] = oR;
            outPk = juce::jmax (outPk, std::abs (oL), std::abs (oR));
        }
    }

    inPeak.store  (juce::jmax (inPeak.load(),  inPk));
    outPeak.store (juce::jmax (outPeak.load(), outPk));
}

//==============================================================================
juce::AudioProcessorEditor* DistanceAudioProcessor::createEditor()
{
    return new DistanceAudioProcessorEditor (*this);
}

void DistanceAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    apvts.state.setProperty ("preset", currentPreset.load(), nullptr);
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void DistanceAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
        {
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
            currentPreset = juce::jlimit (0, kNumPresets - 1, (int) apvts.state.getProperty ("preset", 0));
        }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new DistanceAudioProcessor();
}
