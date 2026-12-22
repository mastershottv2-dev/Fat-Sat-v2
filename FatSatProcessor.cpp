#include "FatSatProcessor.h"
#include "FatSatEditor.h"
#include <algorithm>
#include <cmath>

namespace {
constexpr double pi = 3.14159265358979323846;
float dbToLin (float db) noexcept { return std::pow (10.0f, db / 20.0f); }
float smoothstep (float x) noexcept { x = std::clamp (x, 0.0f, 1.0f); return x * x * (3.0f - 2.0f * x); }
}

// --- Biquad (verbatim from the VST3 build) ---------------------------------

float FatSatProcessor::Biquad::process (float x) noexcept
{
    const double y = b0 * x + z1; z1 = b1 * x - a1 * y + z2; z2 = b2 * x - a2 * y;
    return static_cast<float> (y);
}

void FatSatProcessor::Biquad::set (double nb0, double nb1, double nb2, double na0, double na1, double na2) noexcept
{
    if (std::abs (na0) < 1.0e-20) return;
    b0 = nb0 / na0; b1 = nb1 / na0; b2 = nb2 / na0; a1 = na1 / na0; a2 = na2 / na0;
}

void FatSatProcessor::Biquad::highpass (double hz, double sr, double q) noexcept
{
    const double w = 2 * pi * std::min (hz, sr * .45) / sr, c = std::cos (w), s = std::sin (w), a = s / (2 * q);
    set ((1 + c) / 2, -(1 + c), (1 + c) / 2, 1 + a, -2 * c, 1 - a);
}

void FatSatProcessor::Biquad::peak (double hz, double db, double q, double sr) noexcept
{
    const double w = 2 * pi * std::min (hz, sr * .45) / sr, c = std::cos (w), a = std::sin (w) / (2 * q), A = std::pow (10.0, db / 40.0);
    set (1 + a * A, -2 * c, 1 - a * A, 1 + a / A, -2 * c, 1 - a / A);
}

void FatSatProcessor::Biquad::lowShelf (double hz, double db, double sr) noexcept
{
    const double w = 2 * pi * std::min (hz, sr * .45) / sr, c = std::cos (w), s = std::sin (w), A = std::pow (10.0, db / 40.0);
    const double a = s / std::sqrt (2.0), beta = 2 * std::sqrt (A) * a;
    set (A * ((A + 1) - (A - 1) * c + beta), 2 * A * ((A - 1) - (A + 1) * c), A * ((A + 1) - (A - 1) * c - beta),
         (A + 1) + (A - 1) * c + beta, -2 * ((A - 1) + (A + 1) * c), (A + 1) + (A - 1) * c - beta);
}

void FatSatProcessor::Biquad::highShelf (double hz, double db, double sr) noexcept
{
    const double w = 2 * pi * std::min (hz, sr * .45) / sr, c = std::cos (w), s = std::sin (w), A = std::pow (10.0, db / 40.0);
    const double a = s / std::sqrt (2.0), beta = 2 * std::sqrt (A) * a;
    set (A * ((A + 1) + (A - 1) * c + beta), -2 * A * ((A - 1) + (A + 1) * c), A * ((A + 1) + (A - 1) * c - beta),
         (A + 1) - (A - 1) * c + beta, 2 * ((A - 1) - (A + 1) * c), (A + 1) - (A - 1) * c - beta);
}

// --- Saturation transfer + ADAA primitive (verbatim) -----------------------

float FatSatProcessor::transfer (float x, float drive, float asym) noexcept
{
    const float sd = drive * (x >= 0 ? 1 + asym : 1 - asym), k = std::min (.999f, 1.0f / sd), u = sd * x, au = std::abs (u);
    return au <= k ? u : std::copysign (k + (1 - k) * std::tanh ((au - k) / (1 - k)), u);
}

double FatSatProcessor::primitive (double x, double drive, double asym) noexcept
{
    const double sd = drive * (x >= 0 ? 1 + asym : 1 - asym), k = std::min (.999, 1.0 / sd), r = std::abs (x), xk = k / sd;
    if (r <= xk) return .5 * sd * r * r;
    const double z = (sd * r - k) / (1 - k), az = std::abs (z), logCosh = az + std::log1p (std::exp (-2 * az)) - std::log (2.0);
    return .5 * sd * xk * xk + k * (r - xk) + (1 - k) * (1 - k) / sd * logCosh;
}

float FatSatProcessor::inputCeiling (float drive, float asym) noexcept
{
    const double level = dbToLin (-1.5f);
    auto inv = [level] (double sd) {
        const double k = std::min (.999, 1 / sd); if (level <= k) return level / sd;
        const double r = std::clamp ((level - k) / (1 - k), -.999999, .999999), atanh = .5 * std::log ((1 + r) / (1 - r));
        return (k + (1 - k) * atanh) / sd;
    };
    return static_cast<float> (std::min (inv (drive * (1 + asym)), inv (drive * (1 - asym))));
}

// --- Legacy WaveShaper-4x path (the html prototype's fallback mode) --------

namespace {
// 32-tap windowed-sinc filter, cutoff at the base-rate Nyquist, used both to
// image-suppress on 4x interpolation and to anti-alias on decimation.
struct Sinc4x
{
    std::array<std::array<float, 8>, 4> upPhases {}; // polyphase taps, sum 1 each
    std::array<float, 32> down {};                   // decimation taps, sum 1

    Sinc4x()
    {
        std::array<float, 32> h {};
        float sum = 0.0f;
        for (int m = 0; m < 32; ++m)
        {
            const double t = (m - 15.5) / 4.0;
            const double sinc = std::abs (t) < 1.0e-9 ? 1.0 : std::sin (pi * t) / (pi * t);
            const double w = 0.54 - 0.46 * std::cos (2.0 * pi * m / 31.0); // Hamming
            h[(size_t) m] = (float) (sinc * w);
            sum += h[(size_t) m];
        }
        for (int m = 0; m < 32; ++m)
            down[(size_t) m] = h[(size_t) m] / sum;
        for (int p = 0; p < 4; ++p)
        {
            float phaseSum = 0.0f;
            for (int k = 0; k < 8; ++k)
            {
                upPhases[(size_t) p][(size_t) k] = h[(size_t) (p + 4 * k)];
                phaseSum += upPhases[(size_t) p][(size_t) k];
            }
            for (int k = 0; k < 8; ++k)
                upPhases[(size_t) p][(size_t) k] /= phaseSum;
        }
    }
};

const Sinc4x& sinc4x()
{
    static const Sinc4x taps;
    return taps;
}
} // namespace

float FatSatProcessor::shapeLegacy (int ch, float x, float drive, float asym) noexcept
{
    const auto& taps = sinc4x();
    auto& st = os4x[ch];

    st.upHist[(size_t) st.upIdx] = x;
    st.upIdx = (st.upIdx + 1) & 7;

    for (int p = 0; p < 4; ++p)
    {
        float acc = 0.0f;
        for (int k = 0; k < 8; ++k)
            acc += taps.upPhases[(size_t) p][(size_t) k] * st.upHist[(size_t) ((st.upIdx - 1 - k) & 7)];

        st.downHist[(size_t) st.downIdx] = transfer (acc, drive, asym);
        st.downIdx = (st.downIdx + 1) & 31;
    }

    float out = 0.0f;
    for (int m = 0; m < 32; ++m)
        out += taps.down[(size_t) m] * st.downHist[(size_t) ((st.downIdx - 1 - m) & 31)];
    return out;
}

// --- Processor --------------------------------------------------------------

FatSatProcessor::FatSatProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Audio Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Audio Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "FatSat", FatSatParams::createLayout())
{
    pFatness = apvts.getRawParameterValue ("fatness");
    pColor = apvts.getRawParameterValue ("color");
    pUpward = apvts.getRawParameterValue ("upward");
    pBypass = apvts.getRawParameterValue ("bypass");
    pLegacy = apvts.getRawParameterValue ("legacy");
}

void FatSatProcessor::resetDsp() noexcept
{
    envFast = envSlow = programTime = lift = amountSmoothed = peakEnv = bassSq = headroomDb = bypassMix = 0;
    for (int c = 0; c < 2; ++c) {
        adaaReady[c] = false; prevX[c] = residualLP[c] = bassLP[c] = dcX[c] = dcY[c] = 0;
        os4x[c].reset();
        lowCut35[c].clear(); colorEq[c].clear(); sidechainHp[c].clear(); dcBlock[c].clear();
        isoLow[c].clear(); isoPresence[c].clear(); isoHigh[c].clear();
    }
}

bool FatSatProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& in = layouts.getMainInputChannelSet();
    const auto& out = layouts.getMainOutputChannelSet();
    if (in != out) return false;
    return in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo();
}

void FatSatProcessor::prepareToPlay (double sr, int)
{
    sampleRate = sr > 1000 ? sr : 44100.0;
    resetDsp();
}

juce::AudioProcessorEditor* FatSatProcessor::createEditor()
{
    return new FatSatEditor (*this);
}

void FatSatProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    // Parameter updates once per block (same semantics as the VST3 build,
    // which applied the last automation point of each block).
    fatness = pFatness->load();
    color = pColor->load();
    upward = pUpward->load();
    bypass = pBypass->load();
    legacy = pLegacy->load();
    legacyMode = legacy >= 0.5f;

    const int numSamples = buffer.getNumSamples();
    const int nCh = std::min ({ buffer.getNumChannels(), 2 });
    if (nCh < 1 || numSamples <= 0) return;

    const float f = std::clamp (fatness, 0.0f, 1.0f) * 100.0f, d = 1.0f + std::pow (f / 100.0f, 1.5f) * 4.5f, asym = .18f * std::sqrt (f / 100.0f);
    const float pre = std::pow (10.0f, (-6.0f * std::pow (f / 100.0f, 2.0f)) / 20.0f), amt = std::clamp (upward, 0.0f, 1.0f);
    const float iso = smoothstep ((f - 75.0f) / 25.0f);
    for (int c = 0; c < nCh; ++c) {
        lowCut35[c].highpass (35, sampleRate); colorEq[c].peak (6000, 10.0 * color, 1.1, sampleRate);
        sidechainHp[c].highpass (1080, sampleRate); dcBlock[c].highpass (8, sampleRate);
        isoLow[c].lowShelf (120, 1.2 * iso, sampleRate); isoPresence[c].peak (3200, -1.5 * iso, .8, sampleRate); isoHigh[c].highShelf (9000, 1.0 * iso, sampleRate);
    }
    const float sr = static_cast<float> (sampleRate), headCeilDb = 20 * std::log10 (inputCeiling (d, asym) + 1e-9f);
    const float peakAtk = 1 - std::exp (-1 / (.002f * sr)), peakRel = 1 - std::exp (-1 / (.100f * sr));
    const float bassAlpha = 1 - std::exp (-2 * pi * 180.0 / sr), bassAtk = 1 - std::exp (-1 / (.015f * sr)), bassRel = 1 - std::exp (-1 / (.100f * sr));
    const float grAtk = 1 - std::exp (-1 / (.006f * sr)), grRel = 1 - std::exp (-1 / (.120f * sr));
    const float residualAlpha = 1 - std::exp (-2 * pi * 14000.0 / sr), dcAlpha = std::exp (-2 * pi * 8.0 / sr);
    const float upAtk = std::exp (-1 / (.012f * sr)), upFastRel = std::exp (-1 / (.060f * sr)), upAmountSmooth = 1 - std::exp (-1 / (.60f * sr)), liftSmooth = 1 - std::exp (-1 / (.060f * sr));
    const float programDecay = std::exp (-1 / (2.5f * sr));
    const float targetBypass = bypass > 0.5f ? 1.0f : 0.0f, bypassStep = 1.0f / std::max (1.0f, .025f * sr);
    juce::ignoreUnused (dcAlpha);
    float* in[2] { nullptr, nullptr };
    float* out[2] { nullptr, nullptr };
    for (int c = 0; c < nCh; ++c) { in[c] = buffer.getWritePointer (c); out[c] = buffer.getWritePointer (c); }
    for (int n = 0; n < numSamples; ++n)
    {
        float raw[2] { 0, 0 }, colored[2] { 0, 0 }, upOut[2] { 0, 0 }, clipped[2] { 0, 0 };
        for (int c = 0; c < nCh; ++c) { raw[c] = in[c][n]; colored[c] = colorEq[c].process (lowCut35[c].process (raw[c])); }
        amountSmoothed += (amt - amountSmoothed) * upAmountSmooth;
        const float liveAmt = amountSmoothed; float det = 0;
        for (int c = 0; c < nCh; ++c) det = std::max (det, std::abs (sidechainHp[c].process (colored[c])));
        const float rawDb = 20 * std::log10 (det + 1e-7f);
        if (liveAmt > 0 && rawDb > -72 && rawDb < -18) programTime = std::min (2.5f, programTime + 1 / sr); else programTime *= programDecay;
        const float slowRelease = .5f + 4.5f * std::min (1.0f, programTime / 2.5f), slowRel = std::exp (-1 / (slowRelease * sr));
        const float fastC = (det > envFast) ? upAtk : upFastRel, slowC = (det > envSlow) ? upAtk : slowRel;
        envFast = fastC * envFast + (1 - fastC) * det; envSlow = slowC * envSlow + (1 - slowC) * det;
        const float levelDb = 20 * std::log10 (.5f * (envFast + envSlow) + 1e-7f);
        const float liftDb = (liveAmt > 0 && levelDb > -72 && levelDb < -18) ? std::min (30.0f * liveAmt, (-18.0f - levelDb) * .88f) : 0.0f;
        lift += (liftDb - lift) * liftSmooth; const float parallelGain = std::pow (10.0f, lift / 20.0f), width = 1 + .30f * liveAmt;
        if (nCh == 2) {
            const float mid = .5f * (colored[0] + colored[1]) * parallelGain, side = .5f * (colored[0] - colored[1]) * parallelGain * width;
            upOut[0] = colored[0] * (1 - liveAmt) + (mid + side) * liveAmt; upOut[1] = colored[1] * (1 - liveAmt) + (mid - side) * liveAmt;
        } else upOut[0] = colored[0] * (1 - liveAmt) + colored[0] * parallelGain * liveAmt;
        float framePeak = 0, bassPower = 0;
        for (int c = 0; c < nCh; ++c) {
            const float x = upOut[c] * pre; framePeak = std::max (framePeak, std::abs (x));
            bassLP[c] += bassAlpha * (x - bassLP[c]); bassPower = std::max (bassPower, bassLP[c] * bassLP[c]);
        }
        const float pA = framePeak > peakEnv ? peakAtk : peakRel; peakEnv += pA * (framePeak - peakEnv);
        const float bA = bassPower > bassSq ? bassAtk : bassRel; bassSq += bA * (bassPower - bassSq);
        const float detector = std::max (peakEnv, std::sqrt (2 * bassSq)), detectorDb = 20 * std::log10 (detector + 1e-9f);
        const float targetGR = std::clamp (headCeilDb - detectorDb, -30.0f, 0.0f), grA = targetGR < headroomDb ? grAtk : grRel;
        headroomDb += grA * (targetGR - headroomDb); const float headGain = std::pow (10.0f, headroomDb / 20.0f);
        for (int c = 0; c < nCh; ++c) {
            const float x = upOut[c] * pre * (legacyMode ? 1.0f : headGain); float y;
            if (legacyMode) {
                // html fallback mode: WaveShaper-4x pointwise curve, no ADAA,
                // no residual blend and no headroom dynamics.
                y = shapeLegacy (c, x, d, asym);
            }
            else if (!adaaReady[c]) { y = transfer (x, d, asym); adaaReady[c] = true; }
            else {
                const double dx = x - prevX[c];
                y = std::abs (dx) < 1e-5 ? transfer (.5f * (x + prevX[c]), d, asym)
                                         : static_cast<float> ((primitive (x, d, asym) - primitive (prevX[c], d, asym)) / dx);
            }
            residualLP[c] += residualAlpha * (y - x - residualLP[c]);
            float wet = legacyMode ? y : x + residualLP[c];
            wet = dcBlock[c].process (wet); wet = isoHigh[c].process (isoPresence[c].process (isoLow[c].process (wet)));
            clipped[c] = wet; prevX[c] = x;
        }
        bypassMix += std::clamp (targetBypass - bypassMix, -bypassStep, bypassStep);
        for (int c = 0; c < nCh; ++c) out[c][n] = clipped[c] * (1 - bypassMix) + raw[c] * bypassMix;
    }
}

void FatSatProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void FatSatProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new FatSatProcessor();
}
