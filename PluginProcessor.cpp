#include "PluginProcessor.h"
#include "PluginEditor.h"
using namespace juce;

static constexpr float kAttack[7]  = { 0.01f, 0.1f, 0.3f, 1.0f, 3.0f, 10.0f, 30.0f };
static constexpr float kRelease[7] = { 0.1f, 0.2f, 0.4f, 0.6f, 0.8f, 1.2f, 0.0f };     // 0 = AUTO
static constexpr float kRatio[3]   = { 2.0f, 4.0f, 10.0f };

AudioProcessorValueTreeState::ParameterLayout GluedProcessor::createLayout()
{
    using F = AudioParameterFloat; using B = AudioParameterBool; using Ch = AudioParameterChoice; using A = AudioParameterFloatAttributes;
    AudioProcessorValueTreeState::ParameterLayout l;
    auto onOff = AudioParameterBoolAttributes().withStringFromValueFunction ([] (bool v, int) { return v ? String ("On") : String ("Off"); });
    auto pct = [] (float v, int) { return String (roundToInt (v)) + " %"; };
    auto num = [] (const String& t) { return t.getFloatValue(); };

    l.add (std::make_unique<B> (ParameterID { "power", 1 }, "Power", true, onOff));
    // THRESHOLD : le potard descend le seuil en tournant à droite (0 -> -40 dB)
    l.add (std::make_unique<F> (ParameterID { "threshold", 1 }, "Threshold",
        NormalisableRange<float> (-40.0f, 0.0f, [] (float, float, float v) { return -40.0f * v; }, [] (float, float, float x) { return jlimit (0.0f, 1.0f, -x / 40.0f); }, nullptr),
        0.0f, A().withStringFromValueFunction ([] (float v, int) { return String (std::abs (v) < 0.05f ? 0.0f : v, 1) + " dB"; }).withValueFromStringFunction (num)));
    // RANGE : 0 à 80 dB, butée = FULL (82 dB)
    l.add (std::make_unique<F> (ParameterID { "range", 1 }, "Range", NormalisableRange<float> (0.0f, 80.0f), 80.0f,
        A().withStringFromValueFunction ([] (float v, int) { return v >= 79.9f ? String ("Full") : "-" + String (v, 1) + " dB"; })
           .withValueFromStringFunction ([] (const String& t) { return t.startsWithIgnoreCase ("f") ? 80.0f : std::abs (t.getFloatValue()); })));
    l.add (std::make_unique<F> (ParameterID { "makeup", 1 }, "Makeup", NormalisableRange<float> (0.0f, 40.0f), 0.0f,
        A().withStringFromValueFunction ([] (float v, int) { return "+" + String (v, 1) + " dB"; }).withValueFromStringFunction (num)));
    l.add (std::make_unique<Ch> (ParameterID { "attack", 1 }, "Attack", StringArray { "0.01 ms", "0.1 ms", "0.3 ms", "1 ms", "3 ms", "10 ms", "30 ms" }, 3));
    l.add (std::make_unique<Ch> (ParameterID { "release", 1 }, "Release", StringArray { "0.1 s", "0.2 s", "0.4 s", "0.6 s", "0.8 s", "1.2 s", "Auto" }, 3));
    l.add (std::make_unique<Ch> (ParameterID { "ratio", 1 }, "Ratio", StringArray { "2:1", "4:1", "10:1" }, 1));
    // MIX : course fine aux extrémités (glued::mixFromKnob), inverse par dichotomie
    l.add (std::make_unique<F> (ParameterID { "mix", 1 }, "Mix",
        NormalisableRange<float> (0.0f, 100.0f, [] (float, float, float v) { return (float) (100.0 * glued::mixFromKnob (v)); },
            [] (float, float, float x) { double a = 0, b = 1; for (int i = 0; i < 40; ++i) { const double m = 0.5 * (a + b); (100.0 * glued::mixFromKnob (m) < x ? a : b) = m; } return (float) (0.5 * (a + b)); }, nullptr),
        100.0f, A().withStringFromValueFunction (pct).withValueFromStringFunction (num)));
    l.add (std::make_unique<F> (ParameterID { "hp", 1 }, "Low Cut",
        NormalisableRange<float> (20.0f, 2000.0f, [] (float, float, float v) { return 20.0f * std::pow (100.0f, v); }, [] (float, float, float x) { return jlimit (0.0f, 1.0f, std::log (x / 20.0f) / std::log (100.0f)); }, nullptr),
        20.0f, A().withStringFromValueFunction ([] (float v, int) { return v <= 20.5f ? String ("Off") : v >= 1000.0f ? String (v / 1000.0f, 2) + " kHz" : String (roundToInt (v)) + " Hz"; })
                  .withValueFromStringFunction ([] (const String& t) { const float v = t.getFloatValue(); return t.startsWithIgnoreCase ("o") ? 20.0f : t.containsIgnoreCase ("k") ? v * 1000.0f : v; })));
    l.add (std::make_unique<F> (ParameterID { "link", 1 }, "Stereo Link", NormalisableRange<float> (0.0f, 100.0f), 100.0f, A().withStringFromValueFunction (pct).withValueFromStringFunction (num)));
    l.add (std::make_unique<B> (ParameterID { "in", 1 }, "Compressor In", true, onOff));
    l.add (std::make_unique<B> (ParameterID { "clip", 1 }, "Peak Clip", false, onOff));
    l.add (std::make_unique<B> (ParameterID { "ext", 1 }, "External Sidechain", false, onOff));
    l.add (std::make_unique<B> (ParameterID { "dcblock", 1 }, "DC Block", false, onOff));
    l.add (std::make_unique<Ch> (ParameterID { "os", 1 }, "Oversampling", StringArray { "Off", "2X", "4X", "8X", "16X" }, 2));
    return l;
}

//==============================================================================
GluedProcessor::GluedProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", AudioChannelSet::stereo(), true)
                                       .withInput ("Sidechain", AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "GLUED", createLayout())
{
    auto p = [this] (const char* id) { return apvts.getRawParameterValue (id); };
    pPower = p ("power"); pTh = p ("threshold"); pRange = p ("range"); pMk = p ("makeup"); pAtt = p ("attack"); pRel = p ("release"); pRatio = p ("ratio");
    pMix = p ("mix"); pHp = p ("hp"); pLink = p ("link"); pIn = p ("in"); pClip = p ("clip"); pExt = p ("ext"); pDc = p ("dcblock"); pOs = p ("os");
    for (int i = 0; i < 128; ++i) { ccMap[i] = -1; ccMin[i] = 127; ccMax[i] = 0; }
    for (int i = 0; i < kMaxParams; ++i) { pendingValue[i] = 0.0f; pendingSet[i] = false; }
    for (auto& x : osLatency) x = 0;
    jassert (getParameters().size() <= kMaxParams);
    startTimerHz (60);
}
GluedProcessor::~GluedProcessor() { stopTimer(); }

bool GluedProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto in = l.getMainInputChannelSet(), out = l.getMainOutputChannelSet();
    if (in != out || (out != AudioChannelSet::mono() && out != AudioChannelSet::stereo())) return false;
    if (l.inputBuses.size() < 2) return true;
    const auto sc = l.getChannelSet (true, 1);
    return sc.isDisabled() || sc == AudioChannelSet::mono() || sc == AudioChannelSet::stereo();
}

glued::Params GluedProcessor::readParams() const
{
    glued::Params q;
    q.thresholdDb = pTh->load(); q.makeupDb = pMk->load(); q.mix = pMix->load() * 0.01; q.link = pLink->load() * 0.01;
    q.rangeDb = pRange->load() >= 79.9f ? 82.0 : (double) pRange->load();
    q.hpHz = pHp->load() <= 20.5f ? 0.0 : (double) pHp->load();
    q.attackMs = kAttack[jlimit (0, 6, (int) pAtt->load())]; q.releaseS = kRelease[jlimit (0, 6, (int) pRel->load())]; q.ratio = kRatio[jlimit (0, 2, (int) pRatio->load())];
    q.in = pIn->load() > 0.5f; q.clip = pClip->load() > 0.5f; q.ext = pExt->load() > 0.5f; q.dcBlock = pDc->load() > 0.5f;
    return q;
}

void GluedProcessor::prepareToPlay (double sampleRate, int)
{
    sr = sampleRate;
    const auto q = readParams();
    static const int mult[kNumOs] = { 1, 2, 4, 8, 16 };
    int maxLat = 0;
    for (int i = 0; i < kNumOs; ++i) { eng[i].eng.p = q; eng[i].prepare (sr, mult[i]); osLatency[i] = eng[i].latency; maxLat = jmax (maxLat, eng[i].latency); }
    dryDelay.setSize (2, maxLat + 1); dryDelay.clear(); dryPos = 0;
    osIdx = jlimit (0, kNumOs - 1, (int) pOs->load());
    osFade = 1.0; osSettle = 0; sPower = pPower->load() > 0.5f ? 1.0 : 0.0;
    setLatencySamples (osLatency[osIdx]);
}

//==============================================================================
void GluedProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer& midi)
{
    ScopedNoDenormals noDenormals;
    for (const auto meta : midi)                                              // MIDI Learn + CC appris (file vers le thread de messages)
    {
        const auto m = meta.getMessage();
        if (! m.isController()) continue;
        const int cc = m.getControllerNumber(), v = m.getControllerValue(), lp = learnParam.load();
        if (lp >= 0)
        {
            for (auto& x : ccMap) if (x.load() == lp) x = -1;
            ccMap[cc] = lp; learnParam = -1; lastLearnedCc = cc; ccMin[cc] = v; ccMax[cc] = v;
        }
        const int pi = ccMap[cc].load();
        if (pi < 0 || pi >= kMaxParams) continue;
        if (v < ccMin[cc].load()) ccMin[cc] = v;
        if (v > ccMax[cc].load()) ccMax[cc] = v;
        const int lo = ccMin[cc].load(), hi = ccMax[cc].load();
        float x = (float) v / 127.0f;
        if (hi - lo >= 64) x = jlimit (0.0f, 1.0f, ((float) (v - lo) - 1.0f) / jmax (1.0f, (float) (hi - lo) - 2.0f));
        pendingValue[pi] = x; pendingSet[pi] = true;
    }
    const int n = buffer.getNumSamples();
    for (int c = getTotalNumInputChannels(); c < getTotalNumOutputChannels(); ++c) buffer.clear (c, 0, n);
    if (n == 0 || getMainBusNumOutputChannels() == 0 || dryDelay.getNumSamples() == 0) return;
    processChunk (buffer, 0, n);
}

void GluedProcessor::processChunk (AudioBuffer<float>& buffer, int start, int num)
{
    auto main = getBusBuffer (buffer, true, 0);
    const int ch = jmin (2, main.getNumChannels());
    if (ch == 0) return;
    float* d[2] = { main.getWritePointer (0, start), main.getWritePointer (ch > 1 ? 1 : 0, start) };

    auto q = readParams();
    const float* sc[2] = { nullptr, nullptr };
    if (q.ext && getBusCount (true) > 1)
    {
        auto side = getBusBuffer (buffer, true, 1);
        if (side.getNumChannels() > 0) { sc[0] = side.getReadPointer (0, start); sc[1] = side.getReadPointer (side.getNumChannels() > 1 ? 1 : 0, start); }
    }
    q.ext = sc[0] != nullptr;                                                 // pas d'entrée externe branchée : détection interne

    const int wanted = jlimit (0, kNumOs - 1, (int) pOs->load());
    eng[osIdx].set (q);
    const double fadeStep = 1.0 / (0.010 * sr), powA = 1.0 - std::exp (-1.0 / (0.008 * sr)), powT = pPower->load() > 0.5f ? 1.0 : 0.0;
    const int D = dryDelay.getNumSamples();
    double pk = 0.0;
    eng[osIdx].eng.clipAmount = 0.0;
    for (int i = 0; i < num; ++i)
    {
        // changement de qualité : fondu de sortie, nouveau moteur (la réduction en cours est reprise), fondu d'entrée
        if (wanted != osIdx)
        {
            osFade -= fadeStep;
            if (osFade <= 0.0)
            {
                osFade = 0.0;
                auto& from = eng[osIdx]; auto& to = eng[wanted];
                to.set (q); to.clear();
                to.eng.cell[0] = from.eng.cell[0]; to.eng.cell[1] = from.eng.cell[1]; to.eng.mPow = from.eng.mPow;
                osIdx = wanted; osSettle = to.latency + (int) (0.002 * sr);
            }
        }
        else if (osSettle > 0) --osSettle;
        else if (osFade < 1.0) osFade = jmin (1.0, osFade + fadeStep);

        double l = d[0][i], r = d[1][i];
        if (! std::isfinite (l)) l = 0.0;
        if (! std::isfinite (r)) r = 0.0;
        dryDelay.setSample (0, dryPos, l); dryDelay.setSample (1, dryPos, r);
        const int rp = (dryPos - eng[osIdx].latency + D) % D;
        const double dl = dryDelay.getSample (0, rp), dr = dryDelay.getSample (1, rp);
        dryPos = (dryPos + 1) % D;

        double el = 0.0, er = 0.0;
        if (q.ext) { el = sc[0][i]; er = sc[1][i]; if (! std::isfinite (el)) el = 0.0; if (! std::isfinite (er)) er = 0.0; }
        eng[osIdx].sample (l, r, el, er);
        sPower += (powT - sPower) * powA;
        if (std::abs (powT - sPower) < 1.0e-6) sPower = powT;                 // POWER coupé : signal d'origine, au bit près
        l = (dl + (l - dl) * sPower) * osFade; r = (dr + (r - dr) * sPower) * osFade;
        d[0][i] = (float) l; if (ch > 1) d[1][i] = (float) r;
        pk = jmax (pk, std::abs (l), std::abs (r));
    }
    auto storeMax = [] (std::atomic<float>& a, float v) { float o = a.load(); while (v > o && ! a.compare_exchange_weak (o, v)) {} };
    storeMax (outPeak, (float) pk);
    storeMax (clipPeak, powT > 0.5 ? (float) eng[osIdx].eng.clipAmount : 0.0f);
    grNow = powT > 0.5 ? (float) eng[osIdx].eng.grRms() : 0.0f;
    ++blockCount;
}

//==============================================================================
void GluedProcessor::timerCallback()
{
    auto& params = getParameters();
    for (int i = 0; i < params.size() && i < kMaxParams; ++i)
        if (pendingSet[i].exchange (false))
        { auto* p = params[i]; p->beginChangeGesture(); p->setValueNotifyingHost (pendingValue[i].load()); p->endChangeGesture(); }
    const int lat = osLatency[jlimit (0, kNumOs - 1, (int) pOs->load())].load();
    if (lat != getLatencySamples()) setLatencySamples (lat);
}

int GluedProcessor::paramIndexOf (const String& id) const
{
    auto& params = getParameters();
    for (int i = 0; i < params.size(); ++i)
        if (auto* wp = dynamic_cast<AudioProcessorParameterWithID*> (params[i])) if (wp->paramID == id) return i;
    return -1;
}
int GluedProcessor::ccForParam (int pi) const { for (int c = 0; c < 128; ++c) if (ccMap[c].load() == pi) return c; return -1; }
void GluedProcessor::clearMidiFor (int pi) { for (auto& x : ccMap) if (x.load() == pi) x = -1; if (learnParam.load() == pi) learnParam = -1; }

static void setNorm (AudioProcessorParameter& p, float v)
{
    if (std::abs (p.getValue() - v) <= 1.0e-7f) return;
    p.beginChangeGesture(); p.setValueNotifyingHost (v); p.endChangeGesture();
}
void GluedProcessor::setParam (const String& id, float v) { if (auto* p = apvts.getParameter (id)) setNorm (*p, p->convertTo0to1 (v)); }

//==============================================================================
const std::vector<GluedProcessor::FactoryPreset>& GluedProcessor::factoryPresets()
{
    // attack : 0..6 = 0.01 0.1 0.3 1 3 10 30 ms ; release : 0..6 = 0.1 0.2 0.4 0.6 0.8 1.2 s Auto ; ratio : 0..2 = 2 4 10
    static const std::vector<FactoryPreset> p = {
        { "Default",             {} },
        { "Mix Bus Hold",        { { "threshold", -16 }, { "ratio", 0 }, { "attack", 6 }, { "release", 6 }, { "makeup", 2 }, { "hp", 90 } } },
        { "Metal Wall Bus",      { { "threshold", -18 }, { "ratio", 1 }, { "attack", 6 }, { "release", 0 }, { "makeup", 3 }, { "hp", 120 } } },
        { "Low Tuned Mix",       { { "threshold", -17 }, { "ratio", 0 }, { "attack", 5 }, { "release", 1 }, { "makeup", 2 }, { "hp", 200 } } },
        { "Drum Bus Snap",       { { "threshold", -20 }, { "ratio", 1 }, { "attack", 5 }, { "release", 0 }, { "makeup", 4 } } },
        { "Drum Bus Tight",      { { "threshold", -22 }, { "ratio", 2 }, { "attack", 4 }, { "release", 1 }, { "range", 10 }, { "makeup", 5 } } },
        { "Room Crush Blend",    { { "threshold", -34 }, { "ratio", 2 }, { "attack", 1 }, { "release", 0 }, { "makeup", 14 }, { "mix", 35 } } },
        { "Kick Control",        { { "threshold", -18 }, { "ratio", 1 }, { "attack", 5 }, { "release", 1 }, { "makeup", 3 } } },
        { "Bass Steady",         { { "threshold", -24 }, { "ratio", 1 }, { "attack", 5 }, { "release", 2 }, { "makeup", 6 } } },
        { "Guitar Bus Blend",    { { "threshold", -20 }, { "ratio", 0 }, { "attack", 5 }, { "release", 6 }, { "makeup", 2 }, { "hp", 150 }, { "link", 50 } } },
        { "Vocal Level",         { { "threshold", -24 }, { "ratio", 0 }, { "attack", 3 }, { "release", 0 }, { "makeup", 5 }, { "hp", 100 } } },
        { "Pump On The Kick",    { { "threshold", -30 }, { "ratio", 2 }, { "attack", 1 }, { "release", 1 }, { "ext", 1 } } },
        { "Peak Catcher",        { { "threshold", -10 }, { "ratio", 2 }, { "attack", 0 }, { "release", 0 }, { "range", 6 }, { "clip", 1 } } },
    };
    return p;
}
int GluedProcessor::getNumPrograms() { return (int) factoryPresets().size(); }
const String GluedProcessor::getProgramName (int i) { return isPositiveAndBelow (i, (int) factoryPresets().size()) ? String (factoryPresets()[(size_t) i].name) : String(); }
void GluedProcessor::setCurrentProgram (int i) { if (isPositiveAndBelow (i, getNumPrograms()) && i != currentPreset.load()) loadFactoryPreset (i); }

void GluedProcessor::loadFactoryPreset (int index)                            // chaque réglage va directement à sa valeur finale
{
    const auto& fp = factoryPresets()[(size_t) jlimit (0, (int) factoryPresets().size() - 1, index)];
    for (auto* p : getParameters())
        if (auto* rp = dynamic_cast<RangedAudioParameter*> (p))
        {
            if (rp->paramID == "power" || rp->paramID == "os") continue;
            float v = rp->getDefaultValue();
            for (const auto& pv : fp.values) if (rp->paramID == pv.first) v = rp->convertTo0to1 (pv.second);
            setNorm (*rp, v);
        }
    currentPreset = index; presetName = fp.name; presetDirty = false; ++presetSerial;
}
ValueTree GluedProcessor::savePresetTree() const
{
    ValueTree t ("GLUEDPRESET");
    for (auto* p : getParameters())
        if (auto* wp = dynamic_cast<AudioProcessorParameterWithID*> (p)) if (wp->paramID != "power") t.setProperty (wp->paramID, p->getValue(), nullptr);
    return t;
}
void GluedProcessor::loadPresetTree (const ValueTree& t, const String& name)
{
    if (! t.hasType ("GLUEDPRESET")) return;
    for (auto* p : getParameters())
        if (auto* wp = dynamic_cast<AudioProcessorParameterWithID*> (p)) if (t.hasProperty (wp->paramID)) setNorm (*p, jlimit (0.0f, 1.0f, (float) t[wp->paramID]));
    presetName = name; currentPreset = -1; presetDirty = false; ++presetSerial;
}
void GluedProcessor::switchAB()
{
    Slot now { savePresetTree(), presetName, currentPreset.load(), presetDirty.load() };
    const Slot other = otherSlot.tree.isValid() ? otherSlot : now;
    otherSlot = now; abSlot ^= 1;
    loadPresetTree (other.tree, other.name);
    currentPreset = other.preset; presetDirty = other.dirty;
}
void GluedProcessor::copyToOther() { otherSlot = { savePresetTree(), presetName, currentPreset.load(), presetDirty.load() }; }

//==============================================================================
void GluedProcessor::getStateInformation (MemoryBlock& dest)
{
    auto state = apvts.copyState();
    state.setProperty ("glow", glowIdx.load(), nullptr);
    state.setProperty ("preset", currentPreset.load(), nullptr);
    state.setProperty ("presetName", presetName, nullptr);
    state.setProperty ("presetDirty", presetDirty.load(), nullptr);
    String map;
    for (int c = 0; c < 128; ++c)
        if (ccMap[c].load() >= 0)
            if (auto* wp = dynamic_cast<AudioProcessorParameterWithID*> (getParameters()[ccMap[c].load()])) map << c << "=" << wp->paramID << ";";
    state.setProperty ("midiMap", map, nullptr);
    state.setProperty ("abSlot", abSlot, nullptr);
    if (otherSlot.tree.isValid())
    {
        ValueTree o ("OTHERSLOT");
        o.setProperty ("name", otherSlot.name, nullptr); o.setProperty ("preset", otherSlot.preset, nullptr); o.setProperty ("dirty", otherSlot.dirty, nullptr);
        o.appendChild (otherSlot.tree.createCopy(), nullptr); state.appendChild (o, nullptr);
    }
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, dest);
}
void GluedProcessor::setStateInformation (const void* data, int size)
{
    auto xml = getXmlFromBinary (data, size);
    if (xml == nullptr) return;
    auto t = ValueTree::fromXml (*xml);
    if (! t.hasType (apvts.state.getType())) return;
    otherSlot = {};
    if (auto o = t.getChildWithName ("OTHERSLOT"); o.isValid())
    {
        otherSlot = { o.getChildWithName ("GLUEDPRESET").createCopy(), o["name"].toString(), (int) o["preset"], (bool) o["dirty"] };
        t.removeChild (o, nullptr);
    }
    abSlot = jlimit (0, 1, (int) t.getProperty ("abSlot", 0));
    apvts.replaceState (t);
    uiSizeIdx = -1;                                                           // la fenêtre rouvre à la taille par défaut
    glowIdx = jlimit (0, 3, (int) t.getProperty ("glow", 3));
    currentPreset = (int) t.getProperty ("preset", 0);
    presetName = t.getProperty ("presetName", "Default").toString();
    presetDirty = (bool) t.getProperty ("presetDirty", false);
    for (auto& x : ccMap) x = -1;
    for (auto& e : StringArray::fromTokens (t.getProperty ("midiMap").toString(), ";", ""))
    {
        const int c = e.upToFirstOccurrenceOf ("=", false, false).getIntValue(), pi = paramIndexOf (e.fromFirstOccurrenceOf ("=", false, false));
        if (isPositiveAndBelow (c, 128) && pi >= 0) ccMap[c] = pi;
    }
    ++presetSerial;
}

AudioProcessorEditor* GluedProcessor::createEditor() { return new GluedEditor (*this); }
AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new GluedProcessor(); }
