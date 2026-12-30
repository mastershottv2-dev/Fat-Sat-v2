// PluginProcessor.cpp - REV100 VST3 (Windows) - bez MIDI
#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <cmath>

REV100AudioProcessor::REV100AudioProcessor()
    : AudioProcessor(BusesProperties()
        .withInput("Input", juce::AudioChannelSet::stereo(), true)
        .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "REV100State", createParameterLayout())
{
    // MIDI calkowicie wylaczone: brak szyny MIDI, acceptsMidi()==false,
    // NEEDS_MIDI_INPUT=FALSE w CMake.
    apvts.addParameterListener("presetNumber", this);
    // start = program 01 "Vocal Rev 1" (wartosci galk z tego presetu)
    constexpr int kStartPreset = 1;
    requestedPreset.store(kStartPreset);
    updatePresetKnobs(kStartPreset);
    currentPreset = kStartPreset;
}

REV100AudioProcessor::~REV100AudioProcessor() {
    apvts.removeParameterListener("presetNumber", this);
}

juce::AudioProcessorValueTreeState::ParameterLayout REV100AudioProcessor::createParameterLayout() {
    using namespace juce;
    std::vector<std::unique_ptr<RangedAudioParameter>> params;
    // wartosci startowe: INPUT LEVEL na maksa, MIX BALANCE 25% (DRY/WET)
    params.push_back(std::make_unique<AudioParameterFloat>(ParameterID("inputLevel",1), "INPUT LEVEL", 0.f, 1.f, 1.0f));
    params.push_back(std::make_unique<AudioParameterFloat>(ParameterID("mixBalance",1), "MIX BALANCE", 0.f, 1.f, 0.25f));
    params.push_back(std::make_unique<AudioParameterFloat>(ParameterID("delayParam",1), "DELAY", 0.f, 1.f, 0.5f));
    params.push_back(std::make_unique<AudioParameterFloat>(ParameterID("decayParam",1), "DECAY", 0.f, 1.f, 0.55f));
    params.push_back(std::make_unique<AudioParameterFloat>(ParameterID("levelParam",1), "LEVEL", 0.f, 1.f, 0.65f));
    // 1..99 = programy fabryczne, 100..198 = presety uzytkownika (U1..U99)
    params.push_back(std::make_unique<AudioParameterInt>(ParameterID("presetNumber",1), "PROGRAM", 1, kMaxPreset, 1));
    params.push_back(std::make_unique<AudioParameterBool>(ParameterID("bypass",1), "BYPASS", false));
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    for (auto& prm : params) layout.add (std::move (prm));
    return layout;
}

// ---------------------------------------------------------------- presety

juce::String REV100AudioProcessor::presetLabel(int number) {
    if (number > 99) return "U" + juce::String(number - 99);
    return juce::String(juce::jlimit(1, 99, number)).paddedLeft('0', 2);
}

juce::String REV100AudioProcessor::getUserPresetName(int number) const {
    const int idx = number - 100;
    if (idx < 0 || idx >= (int) userPresets.size()) return {};
    return userPresets[(size_t) idx].name;
}

juce::String REV100AudioProcessor::getPresetDisplayName(int number) const {
    if (isUserPreset(number))
        return getUserPresetName(number).toUpperCase();

    const auto user = apvts.state.getProperty("userName" + juce::String(number)).toString();
    if (user.isNotEmpty()) return user.toUpperCase();

    if (number < 1 || number > 99) return {};
    return juce::String(kRev100Presets[(size_t) number - 1].name).toUpperCase();
}

Rev100Preset REV100AudioProcessor::getEffectivePreset(int n) const {
    // preset uzytkownika: baza = program 1 (zwykly REVERB), wartosci z zapisanego slotu
    if (isUserPreset(n)) {
        Rev100Preset p = kRev100Presets[0];
        const int idx = n - 100;
        if (idx >= 0 && idx < (int) userPresets.size()) {
            p.number = n;
            p.delayParam = userPresets[(size_t) idx].delayParam;
            p.decayParam = userPresets[(size_t) idx].decayParam;
            p.levelParam = userPresets[(size_t) idx].levelParam;
        }
        return p;
    }

    // presety fabryczne sa TYLKO DO ODCZYTU - zawsze wracaja ze swoich wartosci z Presets.h
    return kRev100Presets[(size_t) juce::jlimit(1,99,n)-1];
}

void REV100AudioProcessor::setBypassed(bool b) {
    if (auto* p = apvts.getParameter("bypass"))
        p->setValueNotifyingHost(b ? 1.f : 0.f);
}

float REV100AudioProcessor::getKnobValue(const char* id) const {
    auto* v = apvts.getRawParameterValue(id);
    return v ? v->load() : 0.f;
}

// ustawia galki DELAY/DECAY/LEVEL wartosciami presetu (bez zmiany samego presetu)
void REV100AudioProcessor::updatePresetKnobs(int n) {
    const auto p = getEffectivePreset(n);
    auto setParam = [this](const char* id, float value) {
        if (auto* pr = apvts.getParameter(id))
            pr->setValueNotifyingHost(apvts.getParameterRange(id).convertTo0to1(value));
    };
    setParam("delayParam", p.delayParam);
    setParam("decayParam", p.decayParam);
    setParam("levelParam", p.levelParam);
}

void REV100AudioProcessor::setCurrentPreset(int n) {
    n = juce::jlimit(1, getTotalPresets(), n);
    currentPreset = n;

    updatingPreset = true;
    updatePresetKnobs(n);
    if (auto* pr = apvts.getParameter("presetNumber"))
        pr->setValueNotifyingHost(apvts.getParameterRange("presetNumber").convertTo0to1((float)n));
    updatingPreset = false;

    requestedPreset.store(n);
}

// wywolywane, gdy host/DAW automatyzuje lub przywraca parametr PROGRAM
void REV100AudioProcessor::parameterChanged(const juce::String& parameterID, float newValue) {
    if (updatingPreset || parameterID != "presetNumber") return;

    const int n = juce::jlimit(1, getTotalPresets(), juce::roundToInt(newValue));
    if (n == currentPreset) return;

    currentPreset = n;
    updatingPreset = true;
    updatePresetKnobs(n);     // galki pokazuja wartosci nowego presetu
    updatingPreset = false;
    requestedPreset.store(n); // audio thread zaladuje preset w nastepnym bloku
}

// STORE / + SAVE PRESET: zapisuje USTAWIENIA GALEK jako preset UZYTKOWNIKA.
// Presety fabryczne (1..99) NIGDY nie sa nadpisywane:
//  - gdy biezacy preset jest uzytkownika (U1..U99) -> aktualizuje TEN slot,
//  - gdy biezacy preset jest fabryczny            -> tworzy nowy slot, ktorego domyslna
//    nazwa to nazwa tego presetu fabrycznego (np. zapis z "Vocal Rev 1" -> "VOCAL REV 1").
// Zwraca numer slotu (0 = limit 99 osiagniety).
int REV100AudioProcessor::saveUserPreset() {
    auto val = [this] (const char* id, float def) {
        auto* v = apvts.getRawParameterValue(id);
        return v ? v->load() : def;
    };
    const float dv = val("delayParam", 0.3f);
    const float cv = val("decayParam", 0.5f);
    const float lv = val("levelParam", 0.6f);

    if (isUserPreset(currentPreset)) {
        const int idx = currentPreset - 100;
        if (idx >= 0 && idx < (int) userPresets.size()) {
            userPresets[(size_t) idx].delayParam = dv;
            userPresets[(size_t) idx].decayParam = cv;
            userPresets[(size_t) idx].levelParam = lv;
            requestedPreset.store(currentPreset);
            return currentPreset;
        }
    }

    if ((int) userPresets.size() >= kMaxUserPresets)
        return 0;                        // limit U1..U99 osiagniety

    UserPreset up;                       // nowy slot z biezacymi ustawieniami galk
    // domyslna nazwa = nazwa presetu fabrycznego, z ktorego zapisujemy (np. VOCAL REV 1),
    // zeby od razu bylo wiadomo, na czym preset powstal
    up.name = juce::String (kRev100Presets[(size_t) juce::jlimit (1, 99, currentPreset) - 1].name)
                  .toUpperCase();
    up.delayParam = dv;
    up.decayParam = cv;
    up.levelParam = lv;
    userPresets.push_back(up);

    const int number = 99 + (int) userPresets.size();
    setCurrentPreset(number);
    return number;
}

bool REV100AudioProcessor::renameUserPreset(int number, const juce::String& name) {
    const auto n = name.trim().toUpperCase();
    if (n.isEmpty() || ! isUserPreset(number)) return false;   // fabrycznych nie da sie zmienic

    const int idx = number - 100;
    if (idx < 0 || idx >= (int) userPresets.size()) return false;
    userPresets[(size_t) idx].name = n;
    return true;
}

// RESET: przywraca USTAWIENIA ZAPISANE w presecie.
//  - preset fabryczny (1..99)  -> wartosci fabryczne z Presets.h (nie da sie ich nadpisac),
//  - preset uzytkownika (U..)  -> wartosci ostatnio zapisane w tym slocie.
void REV100AudioProcessor::resetPreset(int n) {
    n = juce::jlimit(1, getTotalPresets(), n);

    if (n == currentPreset) {
        updatingPreset = true;
        updatePresetKnobs(n);
        updatingPreset = false;
        requestedPreset.store(n);
        appliedPreset = -1;            // audio thread przeladuje preset od zera
    }
}

// Buduje parametry DSP. Wywolywane TYLKO na watku audio:
//  - dane stale presetu czytane z tablicy const,
//  - wartosci galk z atomowych parametrow APVTS,
//  - bez alokacji (brak juce::String, brak kontenerow).
void REV100AudioProcessor::loadPresetIntoDSP(int n) {
    n = juce::jlimit(1, juce::jmax(99, getTotalPresets()), n);

    // preset uzytkownika -> baza jest program 1 (zwykly REVERB), bez bramki/delay/modulacji
    static const Rev100Preset userBase = kRev100Presets[0];
    const bool user = (n > 99);
    const auto& p = user ? userBase : kRev100Presets[(size_t) n - 1];

    Rev100Params rp;
    auto val = [this](const char* id, float def) {
        auto* v = apvts.getRawParameterValue(id);
        return v ? v->load() : def;
    };
    rp.inputLevel = val("inputLevel", 1.0f);
    rp.mixBalance = val("mixBalance", 0.35f);
    rp.delayParam = val("delayParam", p.delayParam);
    rp.decayParam = val("decayParam", p.decayParam);
    rp.levelParam = val("levelParam", p.levelParam);
    rp.preDelayMs = p.preDelayMs;
    rp.reverbTime = p.reverbTime;
    rp.damping = p.damping;
    rp.gate = p.gate;
    rp.feedback = p.feedback;
    rp.delayMs = p.delayMs;
    rp.modDepth = p.modDepth;
    rp.modSpeed = p.modSpeed;
    rp.modType = p.modType;
    rp.delayMode = p.delayMode;
    rp.width = p.width;

    // kategorie wynikaja wprost z numeru programu (bez parsowania stringow)
    rp.isGate     = ! user && (n >= 41 && n <= 50);
    rp.isDelay    = ! user && (n >= 51 && n <= 60);
    rp.isDelayRev = ! user && (n >= 61 && n <= 70);
    rp.isModRev   = ! user && (n >= 71);

    dsp.setParams(rp);
}

// ---------------------------------------------------------------- audio
void REV100AudioProcessor::prepareToPlay(double sampleRate, int samplesPerBlock) {
    deviceSampleRate = (float)sampleRate;
    dsp.prepare(sampleRate, 2);
    appliedPreset = requestedPreset.load();
    loadPresetIntoDSP(appliedPreset);

    // bufor na sygnal suchy do crossfade'u bypassu — alokacja tylko tutaj (watek prepare)
    dryBuffer.setSize(2, juce::jmax(1, samplesPerBlock), false, true, false);
    bypassMix = isBypassed() ? 1.0f : 0.0f;
    peakL.store(0.f);
    peakR.store(0.f);
}

void REV100AudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages) {
    juce::ignoreUnused(midiMessages); // brak MIDI
    juce::ScopedNoDenormals noDenormals;

    const int n = buffer.getNumSamples();
    if (buffer.getNumChannels() == 0 || n == 0) return;

    const bool bypassed = apvts.getRawParameterValue("bypass")->load() > 0.5f;

    juce::AudioBuffer<float> monoToStereo;
    juce::AudioBuffer<float>* work = &buffer;
    if (buffer.getNumChannels() == 1) {
        monoToStereo.setSize(2, n);
        monoToStereo.copyFrom(0, 0, buffer, 0, 0, n);
        monoToStereo.copyFrom(1, 0, buffer, 0, 0, n);
        work = &monoToStereo;
    }

    // preset zadany przez GUI/hosta + biezace wartosci galk (bez alokacji, bez String)
    const int want = requestedPreset.load();
    if (want != appliedPreset) appliedPreset = want;
    loadPresetIntoDSP(appliedPreset);

    // kopia wejscia do crossfade'u bypassu (tylko gdy bufor sie zgadza)
    const bool canFade = dryBuffer.getNumSamples() >= n;
    if (canFade) {
        for (int ch = 0; ch < 2; ++ch)
            dryBuffer.copyFrom(ch, 0, *work, ch, 0, n);
    }

    // silnik liczy ZAWSZE (ogon pogłosu zyje po wlaczeniu BYPASS)
    dsp.process(*work);

    // --- bezklikowy bypass: ramp 0/1 w ~25 ms ---
    const float target = bypassed ? 1.0f : 0.0f;
    const float step = 1.0f / juce::jmax(1.0f, 0.025f * deviceSampleRate);
    if (canFade) {
        auto* wl = work->getWritePointer(0);
        auto* wr = work->getWritePointer(1);
        auto* dl = dryBuffer.getReadPointer(0);
        auto* dr = dryBuffer.getReadPointer(1);
        for (int i = 0; i < n; ++i) {
            if (bypassMix < target)      bypassMix = juce::jmin(target, bypassMix + step);
            else if (bypassMix > target) bypassMix = juce::jmax(target, bypassMix - step);
            const float p = bypassMix;
            wl[i] = dl[i] + (wl[i] - dl[i]) * (1.0f - p);
            wr[i] = dr[i] + (wr[i] - dr[i]) * (1.0f - p);
        }
    } else {
        bypassMix = target;
    }

    // --- miernik PEAK: atak natychmiastowy, opadanie ~350 ms (czytane przez GUI) ---
    const float magL = work->getMagnitude(0, 0, n);
    const float magR = work->getMagnitude(1, 0, n);
    const float fall = std::exp(-(float) n / juce::jmax(1.0f, 0.350f * deviceSampleRate));
    peakL.store(juce::jmax(magL, peakL.load() * fall));
    peakR.store(juce::jmax(magR, peakR.load() * fall));

    if (work != &buffer) buffer.copyFrom(0, 0, monoToStereo, 0, 0, n);
}

// ---------------------------------------------------------------- stan
void REV100AudioProcessor::getStateInformation(juce::MemoryBlock& destData) {
    juce::MemoryOutputStream stream(destData, false);
    auto tree = apvts.copyState();
    if (!tree.isValid()) return;

    // presety uzytkownika (kolejnosc = kolejnosc na liscie)
    for (const auto& up : userPresets) {
        juce::ValueTree child("UserPreset");
        child.setProperty("name", up.name, nullptr);
        child.setProperty("d", up.delayParam, nullptr);
        child.setProperty("c", up.decayParam, nullptr);
        child.setProperty("l", up.levelParam, nullptr);
        tree.addChild(child, -1, nullptr);
    }
    tree.writeToStream(stream);
}

void REV100AudioProcessor::setStateInformation(const void* data, int sizeInBytes) {
    auto state = juce::ValueTree::readFromData(data, (size_t)sizeInBytes);
    if (!state.isValid()) return;

    apvts.replaceState(state);

    userPresets.clear();
    for (int i = 0; i < state.getNumChildren(); ++i) {
        auto child = state.getChild(i);
        if (!child.hasType("UserPreset")) continue;
        UserPreset up;
        up.name = child.getProperty("name", "USER PRESET").toString();
        up.delayParam = (float) child.getProperty("d", 0.3);
        up.decayParam = (float) child.getProperty("c", 0.5);
        up.levelParam = (float) child.getProperty("l", 0.6);
        userPresets.push_back(up);
    }

    currentPreset = juce::jlimit(1, getTotalPresets(), (int)apvts.getRawParameterValue("presetNumber")->load());
    requestedPreset.store(currentPreset);
    appliedPreset = -1; // wymus ponowne zaladowanie w processBlock
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() {
    return new REV100AudioProcessor();
}
