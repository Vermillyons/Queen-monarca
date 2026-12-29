#include "PluginProcessor.h"
#include "PluginEditor.h"

using APVTS = juce::AudioProcessorValueTreeState;

APVTS::ParameterLayout QMProcessor::layout()
{
    using namespace juce;
    APVTS::ParameterLayout l;
    auto num = [] (const String& t) { return t.getFloatValue(); };
    auto dB = [] (float v, int) { const auto s = String (std::abs (v), 1); return (s == "0.0" ? "" : v < 0 ? "-" : "+") + s + " dB"; };
    auto pct = [] (float v, int) { return String (roundToInt (v)) + "%"; };
    auto hz = [] (float v, int) { return v < qm::Engine::filterOffBelow ? String ("Off") : String (roundToInt (v)) + " Hz"; };
    auto hzIn = [] (const String& t) { return t.trim().equalsIgnoreCase ("off") ? 40.0f : t.getFloatValue(); };
    auto add = [&] (const char* id, const char* name, float lo, float hi, float step, float def, auto show, auto read)
    {
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, NormalisableRange<float> (lo, hi, step), def,
               AudioParameterFloatAttributes().withStringFromValueFunction (show).withValueFromStringFunction (read)));
    };
    const StringArray steps { "Slow", "Medium slow", "Medium", "Medium fast", "Fast" };
    add ("input", "Input", -24, 24, 0.1f, 0, dB, num);
    add ("threshold", "Threshold", -48, 0, 0.1f, -18, dB, num);
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "attack", 1 }, "Attack", steps, 2));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "release", 1 }, "Release", steps, 2));
    add ("filter", "Sidechain filter", 40, 250, 1, 40, hz, hzIn);
    add ("drive", "Tube drive", 0, 100, 0.1f, 15, pct, num);
    add ("weight", "Low weight", 0, 100, 0.1f, 30, pct, num);
    add ("makeup", "Makeup", 0, 24, 0.1f, 0, dB, num);
    add ("mix", "Mix", 0, 100, 0.1f, 100, pct, num);
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "bypass", 1 }, "Bypass", false));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "auto", 1 }, "Auto gain", true));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "link", 1 }, "Stereo link", true));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "os", 1 }, "Oversampling", StringArray { "Off", "2x", "4x" }, 1,
                                                   AudioParameterChoiceAttributes().withAutomatable (false)));
    return l;
}

QMProcessor::QMProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true).withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      params (*this, nullptr, "QueenMonarca", layout())
{
    auto p = [this] (const char* id) { return params.getRawParameterValue (id); };
    pIn = p ("input"); pThr = p ("threshold"); pAtt = p ("attack"); pRel = p ("release"); pFil = p ("filter"); pDrv = p ("drive"); pWgt = p ("weight");
    pMak = p ("makeup"); pMix = p ("mix"); pByp = p ("bypass"); pAuto = p ("auto"); pLink = p ("link"); pOs = p ("os");
    params.addParameterListener ("os", this);
    other = snapshot();
}
QMProcessor::~QMProcessor() { params.removeParameterListener ("os", this); cancelPendingUpdate(); }

qm::Settings QMProcessor::settings() const
{
    qm::Settings s;
    s.inputDb = *pIn; s.thresholdDb = *pThr; s.attack = juce::roundToInt (pAtt->load()); s.release = juce::roundToInt (pRel->load()); s.filterHz = *pFil;
    s.drive = *pDrv; s.weight = *pWgt; s.makeupDb = *pMak; s.mix = *pMix; s.bypass = *pByp > 0.5f; s.autoGain = *pAuto > 0.5f; s.link = *pLink > 0.5f;
    s.oversampling = juce::roundToInt (pOs->load());
    return s;
}

bool QMProcessor::isBusesLayoutSupported (const BusesLayout& b) const
{
    const auto o = b.getMainOutputChannelSet();
    return (o == juce::AudioChannelSet::mono() || o == juce::AudioChannelSet::stereo()) && b.getMainInputChannelSet() == o;
}

void QMProcessor::prepareToPlay (double rate, int block)
{
    const auto s = settings();
    engine.prepare (rate, block, getTotalNumOutputChannels(), s);
    prepared = true;
    setLatencySamples (engine.latencyFor (s.oversampling));
}
void QMProcessor::handleAsyncUpdate() { if (prepared) setLatencySamples (engine.latencyFor (juce::roundToInt (pOs->load()))); }

void QMProcessor::processBlock (juce::AudioBuffer<float>& b, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    if (prepared && b.getNumChannels() >= getTotalNumOutputChannels()) engine.process (b, settings(), meters);
}

QMProcessor::Snapshot QMProcessor::snapshot() const
{
    Snapshot s; s.preset = presetName;
    for (auto* p : getParameters())
        if (auto* r = dynamic_cast<juce::RangedAudioParameter*> (p)) s.v[r->getParameterID()] = r->getValue();
    return s;
}
void QMProcessor::recall (const Snapshot& s)
{
    for (auto& [id, v] : s.v)
        if (auto* p = params.getParameter (id); p != nullptr && p->getValue() != v)
        { p->beginChangeGesture(); p->setValueNotifyingHost (v); p->endChangeGesture(); }
    presetName = s.preset;
}
void QMProcessor::remember (const juce::String& what)
{
    const auto now = juce::Time::getMillisecondCounter();
    const bool sameMove = what == lastEdit && now - lastEditTime < 600;
    lastEdit = what; lastEditTime = now;
    if (sameMove) return;
    past.push_back (snapshot()); future.clear();
    if (past.size() > 60) past.erase (past.begin());
}
void QMProcessor::undo() { if (past.empty()) return; future.push_back (snapshot()); const auto s = past.back(); past.pop_back(); recall (s); lastEdit.clear(); }
void QMProcessor::redo() { if (future.empty()) return; past.push_back (snapshot()); const auto s = future.back(); future.pop_back(); recall (s); lastEdit.clear(); }

void QMProcessor::loadPreset (int i)
{
    if (! juce::isPositiveAndBelow (i, (int) qm::presets.size())) return;
    lastEdit.clear(); remember ("preset");  lastEdit.clear();
    const auto& p = qm::presets[(size_t) i];
    auto s = snapshot(); s.preset = p.name;
    for (size_t k = 0; k < p.v.size(); ++k)
    {
        const bool stepped = k == 2 || k == 3; // presets count the steps 1 to 5
        s.v[qm::presetIds[k]] = params.getParameter (qm::presetIds[k])->convertTo0to1 (stepped ? p.v[k] - 1.0f : p.v[k]);
    }
    s.v["auto"] = 1.0f;
    recall (s);
}
int QMProcessor::presetIndex() const
{
    for (size_t i = 0; i < qm::presets.size(); ++i) if (presetName == qm::presets[i].name) return (int) i;
    return -1;
}
void QMProcessor::compare (int s)
{
    if (s == ab) return;
    auto now = snapshot(); recall (other); other = std::move (now); ab = s; past.clear(); future.clear();
}

juce::ValueTree QMProcessor::toTree (const Snapshot& s, const juce::Identifier& id) const
{
    juce::ValueTree t (id); t.setProperty ("preset", s.preset, nullptr);
    for (auto& [k, v] : s.v) t.setProperty (k, v, nullptr);
    return t;
}
QMProcessor::Snapshot QMProcessor::fromTree (const juce::ValueTree& t) const
{
    auto s = snapshot(); s.preset = t.getProperty ("preset", "Default").toString();
    for (auto& [k, v] : s.v)
        if (t.hasProperty (k)) { const auto x = (float) (double) t.getProperty (k); if (std::isfinite (x)) v = juce::jlimit (0.0f, 1.0f, x); }
    return s;
}
void QMProcessor::getStateInformation (juce::MemoryBlock& out)
{
    juce::ValueTree t ("QueenMonarcaState");
    t.setProperty ("version", 1, nullptr); t.setProperty ("slot", ab, nullptr); t.setProperty ("width", windowWidth, nullptr);
    t.appendChild (toTree (snapshot(), "current"), nullptr); t.appendChild (toTree (other, "other"), nullptr);
    if (auto xml = t.createXml()) copyXmlToBinary (*xml, out);
}
void QMProcessor::setStateInformation (const void* data, int size)
{
    const auto xml = getXmlFromBinary (data, size);
    if (xml == nullptr) return;
    const auto t = juce::ValueTree::fromXml (*xml);
    if (! t.hasType ("QueenMonarcaState")) return;
    ab = (int) t.getProperty ("slot", 0) == 1 ? 1 : 0;
    windowWidth = juce::jlimit (768, 1920, (int) t.getProperty ("width", 1024));
    if (auto o = t.getChildWithName ("other"); o.isValid()) other = fromTree (o);
    if (auto c = t.getChildWithName ("current"); c.isValid())
    {
        const auto s = fromTree (c);
        for (auto& [id, v] : s.v) if (auto* p = params.getParameter (id)) p->setValueNotifyingHost (v);
        presetName = s.preset;
    }
}

juce::AudioProcessorEditor* QMProcessor::createEditor() { return new QMEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new QMProcessor(); }
