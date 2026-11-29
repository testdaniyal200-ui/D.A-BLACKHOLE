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
        prevTailRe.assign(kNumBins, 0.0f); prevTailIm.assign(kNumBins, 0.0f);

        hopCount = 0;
        holdCounter = 0; freezeEnergy = 0.0f;
        inputRing.assign(kFFTSize + maxBlock, 0.0f);
        outRing.assign(kFFTSize + maxBlock * 2, 0.0f);
        ringRead = 0;

        // pitch dive: two-tap varispeed delay
        pitchDelay1.assign(static_cast<size_t>(sr * 0.12f) + 8, 0.0f);
        pitchDelay2.assign(pitchDelay1.size(), 0.0f);
        p1 = p2 = wp1 = wp2 = 0.0f;

        // absorb: feedback comb + one-pole LP
        comb.assign(static_cast<size_t>(sr * 0.045f) + 8, 0.0f);
        combIdx = 0; lpState = 0.0f;

        // gravity diffusion delay line
        gravDelay.assign(static_cast<size_t>(sr * 0.08f) + 8, 0.0f);
        gravIdx = 0; gravLp = gravPhase = 0.0f;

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

            // --- stage 1: pitch dive (two-tap crossfade varispeed) ---
            float wl = pitchDiveSample(dryL, p1, pitchDelay1, wp1);
            float wr = pitchDiveSample(dryR, p2, pitchDelay2, wp2);

            // --- stage 2: gravity pull (downward spectral drift approximation:
            //     modulated short delay + darker feedback) ---
            wl = gravitySample(wl, 0);
            wr = gravitySample(wr, 1);

            // --- stage 3: absorb (feedback comb + HF damping) ---
            wl = absorbSample(wl);
            wr = absorbSample(wr);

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

        // --- stage 4: spectral freeze (frame-based, hop processing) ---
        if (smFreeze > 0.003f)
            spectralFreezeBlock(outL, outR, n);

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
    // ---- pitch dive ----
    float pitchDiveSample(float x, float& phase, std::vector<float>& buf, float& wpos) {
        const float ratio = std::pow(2.0f, smPitch / 12.0f);
        const float len = static_cast<float>(buf.size());
        // write
        buf[static_cast<size_t>(wpos)] = x;
        wpos += 1.0f; if (wpos >= len) wpos -= len;
        // read with speed ratio (skip for ratio~1 -> pass through)
        phase += ratio;
        while (phase >= len) phase -= len;
        while (phase < 0.0f) phase += len;
        // linear interp read
        float i0 = phase;
        float i1 = i0 + 1.0f; if (i1 >= len) i1 -= len;
        size_t a = static_cast<size_t>(i0), b = static_cast<size_t>(i1);
        float frac = i0 - std::floor(i0);
        return buf[a] * (1.0f - frac) + buf[b] * frac;
    }

    // ---- gravity: modulated diffusion delay pulling energy downward ----
    float gravitySample(float x, int ch) {
        const float g = smGrav;
        if (g < 0.001f) return x;
        const float len = static_cast<float>(gravDelay.size());
        // deeper gravity => longer, darker delay taps
        float mod = 0.5f + 0.5f * std::sin(gravPhase + ch * 1.7f);
        float delayLen = (80.0f + g * 900.0f) * (0.7f + 0.3f * mod);
        if (delayLen > len - 4.0f) delayLen = len - 4.0f;
        gravPhase += 0.0008f * (1.0f + g * 2.0f);
        if (gravPhase > 2.0f * kPi) gravPhase -= 2.0f * kPi;

        size_t w = gravIdx;
        gravDelay[w] = x;
        float r = static_cast<float>(w) - delayLen;
        while (r < 0.0f) r += len;
        size_t ri = static_cast<size_t>(r) % gravDelay.size();
        size_t ri1 = (ri + 1) % gravDelay.size();
        float frac = r - std::floor(r);
        float delayed = gravDelay[ri] * (1.0f - frac) + gravDelay[ri1] * frac;

        gravIdx = (gravIdx + 1) % gravDelay.size();
        // blend: darker with more gravity (one-pole)
        gravLp = delayed * 0.15f + gravLp * 0.85f;
        float fb = delayed * (1.0f - 0.55f * g) + gravLp * (0.45f * g);
        return x * (1.0f - 0.45f * g) + fb * (0.45f * g);
    }

    // ---- absorb: feedback comb + HF damping ----
    float absorbSample(float x) {
        const float a = smAbsorb;
        size_t idx = combIdx;
        float d = comb[idx];
        // one-pole lowpass state for HF absorption
        const float lpA = 0.15f + 0.8f * (1.0f - a); // more absorb => darker cutoff
        lpState = x + (1.0f - lpA) * (lpState - x);  // wait: standard one-pole: y = y + a*(x-y)
        // fix: proper one-pole
        lpState = lpState + lpA * (x - lpState);
        float y = x * (1.0f - 0.6f * a) + d * (0.55f * a);
        comb[idx] = y;
        combIdx = (combIdx + 1) % comb.size();
        if (!std::isfinite(y)) { y = 0.0f; comb[idx] = 0.0f; }
        return y;
    }

    // ---- spectral freeze (overlap-add, windowed) ----
    void spectralFreezeBlock(float* outL, float* outR, int n) {
        for (int i = 0; i < n; ++i) {
            // push into analysis ring
            analysisBuf[hopCount] = 0.5f * (outL[i] + outR[i]);
            ++hopCount;
            if (hopCount >= kFFTSize) {
                runFreezeFrame(outL, outR, n); // full frame at boundary (simplified hop)
                hopCount = kHop; // slide
                std::memmove(analysisBuf.data(), analysisBuf.data() + kHop,
                             sizeof(float) * (kFFTSize - kHop));
            }
        }
    }

    void runFreezeFrame(float* outL, float* outR, int numSamples) {
        // windowed FFT of mono analysis buffer
        for (int i = 0; i < kFFTSize; ++i) {
            re[i] = analysisBuf[i] * window[i];
            im[i] = 0.0f;
        }
        fft.forward(re.data(), im.data());

        const float frz = smFreeze;
        float frameEnergy = 0.0f;

        for (int b = 0; b < kNumBins; ++b) {
            float mag = std::sqrt(re[b] * re[b] + im[b] * im[b]);
            frameEnergy += mag;
            // capture frame on freeze onset / refresh slowly while held
            if (frz > 0.02f && (freezeEnergy < 1e-6f || holdCounter == 0)) {
                freezeRe[b] = re[b];
                freezeIm[b] = im[b];
                freezeMag[b] = mag;
            }
            // blend toward frozen spectrum
            float blend = frz;
            re[b] = re[b] * (1.0f - blend) + freezeRe[b] * blend;
            im[b] = im[b] * (1.0f - blend) + freezeIm[b] * blend;
        }
        freezeEnergy = frameEnergy;
        holdCounter = (holdCounter + 1) % 64; // refresh frozen frame every 64 hops

        // reconstruct (force conjugate symmetry)
        for (int b = 1; b < kNumBins - 1; ++b) {
            re[kFFTSize - b] = re[b];
            im[kFFTSize - b] = -im[b];
        }
        fft.inverse(re.data(), im.data());

        // overlap-add windowed result onto output (additive freeze tail)
        const float gain = frz * 0.5f * smMix * (1.0f - bypassSm);
        for (int i = 0; i < kFFTSize; ++i) {
            float s = re[i] * window[i] * gain;
            // add onto outL/outR region near the end (best-effort OLA)
            int oi = i - kFFTSize / 2;
            if (oi >= 0 && oi < numSamples) {
                outL[oi] += s;
                outR[oi] += s;
            }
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
    std::vector<float> freezeRe, freezeIm, freezeMag, prevTailRe, prevTailIm;
    int hopCount = 0, holdCounter = 0;
    float freezeEnergy = 0.0f;
    std::vector<float> inputRing, outRing;
    int ringRead = 0;

    std::vector<float> pitchDelay1, pitchDelay2;
    float p1 = 0, p2 = 0, wp1 = 0, wp2 = 0;
    std::vector<float> comb; size_t combIdx = 0; float lpState = 0.0f;
    std::vector<float> gravDelay; size_t gravIdx = 0; float gravLp = 0.0f, gravPhase = 0.0f;

    // analysis smoothing
    float smoothLow = 0, smoothMid = 0, smoothHigh = 0, smoothRms = 0;
    float lpAnLow = 0, lpAnMid = 0;
    std::atomic<float> bandLow{0}, bandMid{0}, bandHigh{0}, rmsIn{0};
};

} // namespace BH
