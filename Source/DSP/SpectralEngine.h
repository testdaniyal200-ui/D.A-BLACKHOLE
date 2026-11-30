// BLACKHOLE — Spectral Gravity Effect
// Dependency-free C++17 DSP engine (testable without JUCE)
#pragma once
#include <atomic>
#include <cmath>
#include <cstring>
#include <vector>
#include <algorithm>

namespace BH {

constexpr float kPi = 3.14159265358979323846f;
constexpr int    kFFTSize = 2048;
constexpr int    kHop = 512;
constexpr int    kNumBins = kFFTSize / 2 + 1;

inline float dbToGain(float db) { return std::pow(10.0f, db / 20.0f); }
inline float finiteSample(float x) { return std::isfinite(x) ? x : 0.0f; }
inline float clampf(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }

// ---- Minimal radix-2 FFT (in-place, real input -> complex out) ----
struct FFT {
    int n = 0;
    std::vector<float> cosT, sinT;
    std::vector<int> bitrev;

    void resize(int size) {
        n = size;
        cosT.resize(n / 2); sinT.resize(n / 2);
        bitrev.resize(n);
        for (int i = 0; i < n / 2; ++i) {
            cosT[i] = std::cos(-2.0f * kPi * i / n);
            sinT[i] = std::sin(-2.0f * kPi * i / n);
        }
        int bits = 0; while ((1 << bits) < n) ++bits;
        for (int i = 0; i < n; ++i) {
            int r = 0;
            for (int b = 0; b < bits; ++b) if (i & (1 << b)) r |= 1 << (bits - 1 - b);
            bitrev[i] = r;
        }
    }

    // in-place: re/im length n
    void forward(float* re, float* im) const {
        for (int i = 0; i < n; ++i) {
            int j = bitrev[i];
            if (j > i) { std::swap(re[i], re[j]); std::swap(im[i], im[j]); }
        }
        for (int len = 2; len <= n; len <<= 1) {
            int half = len >> 1, step = n / len;
            for (int i = 0; i < n; i += len) {
                for (int k = 0; k < half; ++k) {
                    int tw = k * step;
                    float tr = re[i + k + half] * cosT[tw] - im[i + k + half] * sinT[tw];
                    float ti = re[i + k + half] * sinT[tw] + im[i + k + half] * cosT[tw];
                    re[i + k + half] = re[i + k] - tr;
                    im[i + k + half] = im[i + k] - ti;
                    re[i + k] += tr;
                    im[i + k] += ti;
                }
            }
        }
    }

    void inverse(float* re, float* im) const {
        for (int i = 0; i < n; ++i) { im[i] = -im[i]; }
        forward(re, im);
        float s = 1.0f / n;
        for (int i = 0; i < n; ++i) { re[i] *= s; im[i] = -im[i] * s; }
    }
};

struct Params {
    float gravity   = 0.40f;  // 0..1
    float pitchDive = 0.0f;   // semitones -12..+12
    float freeze    = 0.0f;   // 0..1
    float absorb    = 0.50f;  // 0..1
    float width     = 1.0f;   // 0..2
    float mix       = 0.50f;  // 0..1
    float outputDb  = 0.0f;   // -24..+12
    bool  bypass    = false;
};

// ---- Spectral gravity + freeze engine (stereo) ----
class SpectralEngine {
public:
    void prepare(double sampleRate, int maxBlock) {
        sr = static_cast<float>(sampleRate);
        blockSize = maxBlock;
        fft.resize(kFFTSize);

        analysisBuf.assign(kFFTSize, 0.0f);
        window.resize(kFFTSize);
        for (int i = 0; i < kFFTSize; ++i)
            window[i] = 0.5f - 0.5f * std::cos(2.0f * kPi * i / (kFFTSize - 1));

        re.assign(kFFTSize, 0.0f); im.assign(kFFTSize, 0.0f);
        freezeRe.assign(kNumBins, 0.0f); freezeIm.assign(kNumBins, 0.0f);
        freezeMag.assign(kNumBins, 0.0f);

        hopCount = 0;
        holdCounter = 0; freezeEnergy = 0.0f;

        // pitch dive: varispeed delay (per channel)
        const size_t pitchLen = static_cast<size_t>(sr * 0.12f) + 8;
        pitchDelay1.assign(pitchLen, 0.0f);
        pitchDelay2.assign(pitchLen, 0.0f);
        p1 = p2 = wp1 = wp2 = 0.0f;
        pitchLag1 = pitchLag2 = 1.0f;

        // absorb: feedback comb + one-pole HF damping (per channel)
        const size_t combLen = static_cast<size_t>(sr * 0.045f) + 8;
        combL.assign(combLen, 0.0f);
        combR.assign(combLen, 0.0f);
        combIdxL = combIdxR = 0;
        lpStateL = lpStateR = 0.0f;

        // gravity diffusion delay line (per channel)
        const size_t gravLen = static_cast<size_t>(sr * 0.08f) + 8;
        gravDelayL.assign(gravLen, 0.0f);
        gravDelayR.assign(gravLen, 0.0f);
        gravIdxL = gravIdxR = 0;
        gravLpL = gravLpR = gravPhaseL = gravPhaseR = 0.0f;

        // freeze overlap-add tail (persistent sustain across blocks)
        const size_t tailLen = static_cast<size_t>(kFFTSize) + kHop + 8192;
        tailL.assign(tailLen, 0.0f);
        tailR.assign(tailLen, 0.0f);
        tailLen_ = static_cast<int>(tailLen);
        tailW = tailRead = 0;
        tailStarted = false;

        // smooth state
        smMix = 0.5f; smGrav = 0.4f; smFreeze = 0.0f; smAbsorb = 0.5f;
        smPitch = 0.0f; smWidth = 1.0f; smOut = 1.0f;

        bypassSm = 0.0f;
        smoothLow = smoothMid = smoothHigh = smoothRms = 0.0f;
        lpAnLow = lpAnMid = 0.0f;

        // band energies for visualizer (atomic publication)
        bandLow.store(0.0f); bandMid.store(0.0f); bandHigh.store(0.0f);
        rmsIn.store(0.0f);
    }

    void setParams(const Params& p) { target = p; }

    // Analyze input bands (pre-effect) for the visualizer — allocation-free
    void publishAnalysis(const float* inL, const float* inR, int n) {
        float lo = 0, mid = 0, hi = 0, sum = 0;
        // simple 3-band via one-poles
        float lp1 = lpAnLow, lp2 = lpAnMid;
        const float a1 = std::exp(-2.0f * kPi * 180.0f / sr);
        const float a2 = std::exp(-2.0f * kPi * 2200.0f / sr);
        for (int i = 0; i < n; ++i) {
            float x = 0.5f * finiteSample(inL[i]) + 0.5f * finiteSample(inR[i]);
            lp1 = x + a1 * (lp1 - x);
            float hpMid = lp2 - lp1;
            lp2 = x + a2 * (lp2 - x);
            float hp = x - lp2;
            lo += lp1 * lp1; mid += hpMid * hpMid; hi += hp * hp;
            sum += x * x;
        }
        float inv = n > 0 ? 1.0f / n : 0.0f;
        smoothLow += (std::sqrt(lo * inv) - smoothLow) * 0.3f;
        smoothMid += (std::sqrt(mid * inv) - smoothMid) * 0.3f;
        smoothHigh += (std::sqrt(hi * inv) - smoothHigh) * 0.3f;
        smoothRms += (std::sqrt(sum * inv) - smoothRms) * 0.3f;
        bandLow.store(smoothLow); bandMid.store(smoothMid);
        bandHigh.store(smoothHigh); rmsIn.store(smoothRms);
        lpAnLow = lp1; lpAnMid = lp2;
    }

    float getBandLow()  const { return bandLow.load(std::memory_order_relaxed); }
    float getBandMid()  const { return bandMid.load(std::memory_order_relaxed); }
    float getBandHigh() const { return bandHigh.load(std::memory_order_relaxed); }
    float getRmsIn()    const { return rmsIn.load(std::memory_order_relaxed); }

    void process(float* outL, float* outR, const float* inL, const float* inR, int n) {
        // smooth parameters (click-free)
        auto approach = [](float& s, float t, float a) { s += (t - s) * a; };
        approach(smMix, target.mix, 0.05f);
        approach(smGrav, target.gravity, 0.05f);
        approach(smFreeze, target.freeze, 0.05f);
        approach(smAbsorb, target.absorb, 0.05f);
        approach(smPitch, target.pitchDive, 0.08f);
        approach(smWidth, target.width, 0.05f);
        approach(smOut, dbToGain(target.outputDb), 0.05f);

        bypassSm += ((target.bypass ? 1.0f : 0.0f) - bypassSm) * 0.02f;
        if (target.bypass && bypassSm > 0.999f) bypassSm = 1.0f;
        if (!target.bypass && bypassSm < 0.001f) bypassSm = 0.0f;

        const float mixWet = smMix;
        const float mixDry = 1.0f - mixWet;

        for (int i = 0; i < n; ++i) {
            float dryL = finiteSample(inL[i]), dryR = finiteSample(inR[i]);

            // --- stage 1: pitch dive (varispeed delay) ---
            float wl = pitchDiveSample(dryL, p1, pitchDelay1, wp1, pitchLag1);
            float wr = pitchDiveSample(dryR, p2, pitchDelay2, wp2, pitchLag2);

            // --- stage 2: gravity pull (downward spectral drift approximation:
            //     modulated short delay + darker feedback) ---
            wl = gravitySample(wl, 0);
            wr = gravitySample(wr, 1);

            // --- stage 3: absorb (feedback comb + HF damping) ---
            wl = absorbSample(wl, 0);
            wr = absorbSample(wr, 1);

            // wet M/S width
            float mid = 0.5f * (wl + wr);
            float side = 0.5f * (wl - wr) * smWidth;
            wl = mid + side;
            wr = mid - side;

            float outl = dryL * mixDry + wl * mixWet;
            float outr = dryR * mixDry + wr * mixWet;

            // finite guard
            if (!std::isfinite(outl)) outl = 0.0f;
            if (!std::isfinite(outr)) outr = 0.0f;

            outL[i] = dryL * bypassSm + outl * smOut * (1.0f - bypassSm);
            outR[i] = dryR * bypassSm + outr * smOut * (1.0f - bypassSm);
        }

        // --- stage 4: spectral freeze (overlap-add sustain) ---
        spectralFreezeBlock(outL, outR, n, mixWet);

        // Final guard also covers gain and additive FFT tail overflow.
        for (int i = 0; i < n; ++i) {
            outL[i] = finiteSample(outL[i]);
            outR[i] = finiteSample(outR[i]);
        }

        // decay freeze buffer when idle
        if (smFreeze < 0.003f && freezeEnergy > 1e-7f)
            freezeEnergy *= 0.9995f;
    }

private:
    // ---- pitch dive (varispeed delay, per-channel read lag) ----
    float pitchDiveSample(float x, float& phase, std::vector<float>& buf, float& wpos, float& lag) {
        const float ratio = std::pow(2.0f, smPitch / 12.0f);
        const float len = static_cast<float>(buf.size());
        // write current sample
        buf[static_cast<size_t>(wpos)] = x;
        wpos += 1.0f; if (wpos >= len) wpos -= len;
        // advance read lag at the playback rate; keep it inside the written region
        lag += (1.0f - ratio);
        lag = clampf(lag, 1.0f, len - 2.0f);
        float rpos = wpos - lag;
        while (rpos < 0.0f) rpos += len;
        float i0 = rpos;
        float i1 = i0 + 1.0f; if (i1 >= len) i1 -= len;
        size_t a = static_cast<size_t>(i0), b = static_cast<size_t>(i1);
        float frac = i0 - std::floor(i0);
        return buf[a] * (1.0f - frac) + buf[b] * frac;
    }

    // ---- gravity: modulated diffusion delay pulling energy downward (per channel) ----
    float gravitySample(float x, int ch) {
        const float g = smGrav;
        if (g < 0.001f) return x;
        std::vector<float>& delay = ch == 0 ? gravDelayL : gravDelayR;
        size_t& idx = ch == 0 ? gravIdxL : gravIdxR;
        float& lp = ch == 0 ? gravLpL : gravLpR;
        float& phase = ch == 0 ? gravPhaseL : gravPhaseR;

        const float len = static_cast<float>(delay.size());
        float mod = 0.5f + 0.5f * std::sin(phase + ch * 1.7f);
        float delayLen = (80.0f + g * 900.0f) * (0.7f + 0.3f * mod);
        if (delayLen > len - 4.0f) delayLen = len - 4.0f;
        phase += 0.0008f * (1.0f + g * 2.0f);
        if (phase > 2.0f * kPi) phase -= 2.0f * kPi;

        size_t w = idx;
        delay[w] = x;
        float r = static_cast<float>(w) - delayLen;
        while (r < 0.0f) r += len;
        size_t ri = static_cast<size_t>(r) % delay.size();
        size_t ri1 = (ri + 1) % delay.size();
        float frac = r - std::floor(r);
        float delayed = delay[ri] * (1.0f - frac) + delay[ri1] * frac;

        idx = (idx + 1) % delay.size();
        lp = delayed * 0.15f + lp * 0.85f;
        float fb = delayed * (1.0f - 0.55f * g) + lp * (0.45f * g);
        return x * (1.0f - 0.45f * g) + fb * (0.45f * g);
    }

    // ---- absorb: feedback comb + one-pole HF damping (per channel) ----
    float absorbSample(float x, int ch) {
        const float a = smAbsorb;
        std::vector<float>& combBuf = ch == 0 ? combL : combR;
        size_t& idx = ch == 0 ? combIdxL : combIdxR;
        float& lp = ch == 0 ? lpStateL : lpStateR;

        size_t i = idx;
        float d = combBuf[i];
        // one-pole lowpass: more absorb => lower cutoff (darker HF damping)
        const float lpA = 0.15f + 0.8f * (1.0f - a);
        lp = lp + lpA * (x - lp);
        float y = x * (1.0f - 0.6f * a) + d * (0.55f * a);
        combBuf[i] = y;
        idx = (idx + 1) % combBuf.size();
        if (!std::isfinite(y)) { y = 0.0f; combBuf[i] = 0.0f; }
        return y;
    }

    // ---- spectral freeze (windowed FFT overlap-add sustain) ----
    void spectralFreezeBlock(float* outL, float* outR, int n, float mixWet) {
        const float frz = smFreeze * mixWet * (1.0f - bypassSm);
        if (frz < 0.003f && !tailActive) {
            // nothing frozen and no tail: nothing to add
            hopCount = 0;
            return;
        }
        for (int i = 0; i < n; ++i) {
            // push mono analysis signal into the hop ring
            analysisBuf[hopCount] = 0.5f * (outL[i] + outR[i]);
            ++hopCount;
            if (hopCount >= kHop) {
                runFreezeHop(frz);
                hopCount = 0;
            }
            // read the overlap-add tail for this sample (circular)
            if (tailStarted && tailRead != tailW) {
                const float s = tailL[tailRead % tailLen_] * frz;
                outL[i] += s;
                outR[i] += s;
                tailRead = (tailRead + 1) % tailLen_;
            }
        }
        // release: let the tail drain and decay
        if (frz < 0.003f && tailActive) {
            if (tailRead == tailW) {
                tailActive = false;
                tailStarted = false;
                tailW = tailRead = 0;
                std::fill(tailL.begin(), tailL.end(), 0.0f);
                std::fill(tailR.begin(), tailR.end(), 0.0f);
            }
        }
    }

    void runFreezeHop(float frz) {
        // windowed FFT of the current hop ring
        for (int i = 0; i < kFFTSize; ++i) {
            re[i] = analysisBuf[i] * window[i];
            im[i] = 0.0f;
        }
        fft.forward(re.data(), im.data());

        float frameEnergy = 0.0f;
        for (int b = 0; b < kNumBins; ++b) {
            float mag = std::sqrt(re[b] * re[b] + im[b] * im[b]);
            frameEnergy += mag;
            // capture the frozen spectrum on engagement, refresh while held
            if (frz > 0.02f && (freezeEnergy < 1e-6f || holdCounter == 0)) {
                freezeRe[b] = re[b];
                freezeIm[b] = im[b];
            }
            // blend the live spectrum toward the frozen one
            re[b] = re[b] * (1.0f - frz) + freezeRe[b] * frz;
            im[b] = im[b] * (1.0f - frz) + freezeIm[b] * frz;
        }
        freezeEnergy = frameEnergy;
        holdCounter = (holdCounter + 1) % 64;

        // force conjugate symmetry and reconstruct
        for (int b = 1; b < kNumBins - 1; ++b) {
            re[kFFTSize - b] = re[b];
            im[kFFTSize - b] = -im[b];
        }
        fft.inverse(re.data(), im.data());

        // overlap-add the windowed frame into the persistent circular tail
        const float gain = frz * 0.5f;
        for (int i = 0; i < kFFTSize; ++i) {
            float s = re[i] * window[i] * gain;
            tailL[(tailW + i) % tailLen_] += s;
            tailR[(tailW + i) % tailLen_] += s;
        }
        tailW = (tailW + kHop) % tailLen_;
        if (!tailStarted) {
            tailStarted = true;
            tailActive = true;
            tailRead = 0;
        }
    }

public:
    // parameters
    Params target;
    // smoothing states
    float smMix = 0.5f, smGrav = 0.4f, smFreeze = 0.0f, smAbsorb = 0.5f;
    float smPitch = 0.0f, smWidth = 1.0f, smOut = 1.0f;
    float bypassSm = 1.0f;

private:
    double sr = 44100.0;
    int blockSize = 512;
    FFT fft;
    std::vector<float> window, analysisBuf, re, im;
    std::vector<float> freezeRe, freezeIm, freezeMag;
    int hopCount = 0, holdCounter = 0;
    float freezeEnergy = 0.0f;

    // freeze overlap-add tail
    std::vector<float> tailL, tailR;
    int tailLen_ = 0, tailW = 0, tailRead = 0;
    bool tailStarted = false, tailActive = false;

    std::vector<float> pitchDelay1, pitchDelay2;
    float p1 = 0, p2 = 0, wp1 = 0, wp2 = 0;
    float pitchLag1 = 1.0f, pitchLag2 = 1.0f;
    std::vector<float> combL, combR;
    size_t combIdxL = 0, combIdxR = 0;
    float lpStateL = 0.0f, lpStateR = 0.0f;
    std::vector<float> gravDelayL, gravDelayR;
    size_t gravIdxL = 0, gravIdxR = 0;
    float gravLpL = 0.0f, gravLpR = 0.0f, gravPhaseL = 0.0f, gravPhaseR = 0.0f;

    // analysis smoothing
    float smoothLow = 0, smoothMid = 0, smoothHigh = 0, smoothRms = 0;
    float lpAnLow = 0, lpAnMid = 0;
    std::atomic<float> bandLow{0}, bandMid{0}, bandHigh{0}, rmsIn{0};
};

} // namespace BH
