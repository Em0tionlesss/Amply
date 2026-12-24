#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_dsp/juce_dsp.h>
#include "Models.h"

using APVTS = juce::AudioProcessorValueTreeState;
using Filter = juce::dsp::IIR::Filter<float>;
using AC = juce::dsp::IIR::ArrayCoefficients<float>;

static const char* knobIds[]   = { "gain", "bass", "mid", "treble", "presence", "master" };
static const char* knobNames[] = { "Gain", "Bass", "Mid", "Treble", "Presence", "Master" };

static APVTS::ParameterLayout makeLayout()
{
    APVTS::ParameterLayout layout;
    juce::StringArray h, c;
    for (auto& x : heads) h.add (x.name);
    for (auto& x : cabs)  c.add (x.name);
    layout.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "head", 1 }, "Head", h, 1));
    layout.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "cab", 1 }, "Cabinet", c, 3));
    for (int i = 0; i < 6; ++i)
        layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { knobIds[i], 1 },
                    knobNames[i], juce::NormalisableRange<float> (0.0f, 10.0f, 0.1f), 5.0f));
    return layout;
}

class Editor;

class Rig : public juce::AudioProcessor
{
public:
    Rig() : AudioProcessor (BusesProperties()
                .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
            apvts (*this, nullptr, "state", makeLayout()) {}

    APVTS apvts;

    void prepareToPlay (double sampleRate, int blockSize) override
    {
        rate = sampleRate;
        maxBlock = juce::jmax (1, blockSize);
        os.initProcessing ((size_t) maxBlock);
        os.reset();
        setLatencySamples ((int) os.getLatencyInSamples());
        update();
        for (auto* f : { &tight, &pre, &low, &mid, &high, &pres }) f->reset();
        for (auto& f : inter) f.reset();
        for (auto& f : cab) f.reset();
        level.reset (sampleRate, 0.03);
    }
    void releaseResources() override {}

    bool isBusesLayoutSupported (const BusesLayout& l) const override
    {
        auto ok = [] (const juce::AudioChannelSet& s)
        { return s == juce::AudioChannelSet::mono() || s == juce::AudioChannelSet::stereo(); };
        return ok (l.getMainInputChannelSet()) && ok (l.getMainOutputChannelSet());
    }

    void processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&) override
    {
        juce::ScopedNoDenormals noDenormals;
        update();
        const auto& h = heads[headIndex];
        const float gain = value ("gain") / 10.0f;
        const float drive = 1.0f + gain * gain * (h.drive - 1.0f);
        const int total = buffer.getNumSamples();

        for (int start = 0; start < total; start += maxBlock)
        {
            const int n = juce::jmin (maxBlock, total - start);
            juce::dsp::AudioBlock<float> block (buffer.getArrayOfWritePointers(), 1,
                                                (size_t) start, (size_t) n);
            auto up = os.processSamplesUp (block);
            auto* d = up.getChannelPointer (0);

            for (size_t i = 0; i < up.getNumSamples(); ++i)
            {
                float x = pre.processSample (tight.processSample (d[i]));
                for (int s = 0; s < h.stages; ++s)
                {
                    // asymmetric soft clipping, like a triode stage
                    x = std::tanh (drive * x + 0.2f) - std::tanh (0.2f);
                    x = inter[(size_t) (2 * s + 1)].processSample (inter[(size_t) (2 * s)].processSample (x));
                }
                x = high.processSample (mid.processSample (low.processSample (x)));
                d[i] = pres.processSample (std::tanh (1.3f * x));
            }
            os.processSamplesDown (block);
        }

        auto* out = buffer.getWritePointer (0);
        for (int i = 0; i < total; ++i)
        {
            float x = out[i];
            for (auto& f : cab) x = f.processSample (x);
            out[i] = juce::jlimit (-1.0f, 1.0f, x * level.getNextValue());
        }
        for (int ch = 1; ch < buffer.getNumChannels(); ++ch)
            buffer.copyFrom (ch, 0, buffer, 0, 0, total);
    }

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "AmpRig"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.05; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& data) override
    {
        if (auto xml = apvts.copyState().createXml()) copyXmlToBinary (*xml, data);
    }
    void setStateInformation (const void* data, int size) override
    {
        if (auto xml = getXmlFromBinary (data, size))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
    }

private:
    float value (const char* id) const { return apvts.getRawParameterValue (id)->load(); }

    void update()
    {
        headIndex = (int) value ("head");
        const auto& h = heads[headIndex];
        const auto& c = cabs[(int) value ("cab")];
        const double hi = rate * 4.0;
        auto db = [] (float v) { return juce::Decibels::decibelsToGain (v); };
        auto knob = [this, &db] (const char* id, float range) { return db ((value (id) - 5.0f) / 5.0f * range); };

        *tight.coefficients = AC::makeHighPass (hi, h.tight);
        *pre.coefficients   = AC::makePeakFilter (hi, h.preHz, 0.7f, db (h.preDb));
        for (size_t s = 0; s < 4; ++s)
        {
            *inter[2 * s].coefficients     = AC::makeFirstOrderHighPass (hi, 60.0f);
            *inter[2 * s + 1].coefficients = AC::makeFirstOrderLowPass (hi, h.fizz);
        }
        *low.coefficients  = AC::makeLowShelf (hi, h.bassHz, 0.7f, knob ("bass", 12));
        *mid.coefficients  = AC::makePeakFilter (hi, h.midHz, 0.7f, db (h.midBaseDb) * knob ("mid", 12));
        *high.coefficients = AC::makeHighShelf (hi, h.trebleHz, 0.7f, knob ("treble", 12));
        *pres.coefficients = AC::makeHighShelf (hi, h.presHz, 0.7f, knob ("presence", 9));

        *cab[0].coefficients = AC::makeHighPass (rate, c.hp);
        *cab[1].coefficients = AC::makePeakFilter (rate, c.resHz, 1.5f, db (c.resDb));
        *cab[2].coefficients = AC::makePeakFilter (rate, c.midHz, 0.8f, db (c.midDb));
        *cab[3].coefficients = AC::makePeakFilter (rate, c.presHz, 1.2f, db (c.presDb));
        *cab[4].coefficients = AC::makeLowPass (rate, c.lp, 0.54f);
        *cab[5].coefficients = AC::makeLowPass (rate, c.lp, 1.3f);

        const float m = value ("master") / 10.0f;
        level.setTargetValue (m * m * 0.8f);
    }

    juce::dsp::Oversampling<float> os { 1, 2,
        juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true };
    Filter tight, pre, low, mid, high, pres;
    std::array<Filter, 8> inter;
    std::array<Filter, 6> cab;
    juce::SmoothedValue<float> level;
    double rate = 44100.0;
    int maxBlock = 512, headIndex = 1;
};

class Editor : public juce::AudioProcessorEditor
{
public:
    explicit Editor (Rig& r) : AudioProcessorEditor (r), rig (r)
    {
        setup (headBox, "head", headAtt);
        setup (cabBox, "cab", cabAtt);
        for (int i = 0; i < 6; ++i)
        {
            auto& k = knobs[(size_t) i];
            k.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
            k.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 60, 20);
            k.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
            addAndMakeVisible (k);
            atts[(size_t) i] = std::make_unique<APVTS::SliderAttachment> (rig.apvts, knobIds[i], k);
        }
        headBox.onChange = [this] { recolour(); };
        recolour();
        setSize (660, 340);
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (juce::Colour (0xff1b1e26));
        g.setColour (juce::Colour (0xff262a35));
        g.fillRoundedRectangle (16, 132, 628, 188, 14);
        g.setColour (accent);
        g.fillRoundedRectangle (16, 118, 628, 4, 2);
        g.setColour (juce::Colours::white);
        g.setFont (juce::Font (juce::FontOptions (26.0f, juce::Font::bold)));
        g.drawText ("AmpRig", 20, 12, 200, 34, juce::Justification::centredLeft);
        g.setFont (juce::Font (juce::FontOptions (14.0f)));
        g.drawText ("Head", 20, 54, 300, 20, juce::Justification::centredLeft);
        g.drawText ("Cabinet", 340, 54, 300, 20, juce::Justification::centredLeft);
        for (int i = 0; i < 6; ++i)
            g.drawText (knobNames[i], 22 + i * 103, 160, 100, 20, juce::Justification::centred);
    }

    void resized() override
    {
        headBox.setBounds (20, 76, 300, 30);
        cabBox.setBounds (340, 76, 300, 30);
        for (int i = 0; i < 6; ++i)
            knobs[(size_t) i].setBounds (22 + i * 103, 184, 100, 115);
    }

private:
    void setup (juce::ComboBox& box, const char* id, std::unique_ptr<APVTS::ComboBoxAttachment>& att)
    {
        auto* p = dynamic_cast<juce::AudioParameterChoice*> (rig.apvts.getParameter (id));
        box.addItemList (p->choices, 1);
        addAndMakeVisible (box);
        att = std::make_unique<APVTS::ComboBoxAttachment> (rig.apvts, id, box);
    }

    void recolour()
    {
        accent = juce::Colour (heads[juce::jmax (0, headBox.getSelectedItemIndex())].colour);
        for (auto& k : knobs)
        {
            k.setColour (juce::Slider::rotarySliderFillColourId, accent);
            k.setColour (juce::Slider::thumbColourId, juce::Colours::white);
        }
        repaint();
    }

    Rig& rig;
    juce::Colour accent;
    juce::ComboBox headBox, cabBox;
    std::array<juce::Slider, 6> knobs;
    std::unique_ptr<APVTS::ComboBoxAttachment> headAtt, cabAtt;
    std::array<std::unique_ptr<APVTS::SliderAttachment>, 6> atts;
};

juce::AudioProcessorEditor* Rig::createEditor() { return new Editor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new Rig(); }
