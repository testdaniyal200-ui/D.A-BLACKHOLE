// BLACKHOLE — dependency-free DSP test suite
#include "DSP/SpectralEngine.h"
#include "Presets/FactoryPresets.h"
#include <cstdio>
#include <cmath>
#include <vector>
#include <random>
#include <string>
#include <memory>
#include <limits>

using namespace BH;

static int passed = 0, failed = 0;

#define CHECK(cond, msg) do { \
    if (cond) { ++passed; } \
    else { ++failed; std::printf("FAIL: %s\n", msg); } \
} while (0)

static bool finiteBuf(const float* b, int n) {
    for (int i = 0; i < n; ++i) if (!std::isfinite(b[i])) return false;
    return true;
}

static std::unique_ptr<SpectralEngine> makeEngine(double sr = 48000.0, int block = 512) {
    auto e = std::make_unique<SpectralEngine>();
    e->prepare(sr, block);
    return e;
}

static void fillSine(std::vector<float>& b, float freq, float amp, double sr) {
    for (size_t i = 0; i < b.size(); ++i)
        b[i] = amp * std::sin(2.0f * kPi * freq * static_cast<float>(i) / (float)sr);
}

int main() {
    // ---- 1. default params pass audio through mix ----
    {
        auto e = makeEngine();
        Params p; p.mix = 0.0f; // full dry
        e->setParams(p);
        std::vector<float> in(512), outL(512), outR(512);
        fillSine(in, 440.0f, 0.5f, 48000.0);
        // warm up smoothing fully
        for (int k = 0; k < 500; ++k)
            e->process(outL.data(), outR.data(), in.data(), in.data(), 512);
        float maxDiff = 0;
        for (int i = 0; i < 512; ++i)
            maxDiff = std::max(maxDiff, std::abs(outL[i] - in[i]));
        CHECK(maxDiff < 0.01f, "dry path transparency (mix=0)");
        CHECK(finiteBuf(outL.data(), 512) && finiteBuf(outR.data(), 512), "finite output dry");
    }

    // ---- 2. bypass converges to unity ----
    {
        auto e = makeEngine();
        Params p; p.bypass = true;
        e->setParams(p);
        std::vector<float> in(512), outL(512, 0.0f), outR(512, 0.0f);
        fillSine(in, 220.0f, 0.4f, 48000.0);
        for (int k = 0; k < 500; ++k)
            e->process(outL.data(), outR.data(), in.data(), in.data(), 512);
        float maxDiff = 0;
        for (int i = 0; i < 512; ++i)
            maxDiff = std::max(maxDiff, std::abs(outL[i] - in[i]));
        CHECK(maxDiff < 0.03f, "bypass transparency after settle");
    }

    // ---- 3. silence in -> silence out ----
    {
        auto e = makeEngine();
        Params p; p.mix = 1.0f; p.gravity = 0.9f; p.freeze = 0.5f; p.absorb = 0.9f;
        e->setParams(p);
        std::vector<float> in(512, 0.0f), outL(512, 0.0f), outR(512, 0.0f);
        for (int k = 0; k < 200; ++k)
            e->process(outL.data(), outR.data(), in.data(), in.data(), 512);
        float maxAbs = 0;
        for (int i = 0; i < 512; ++i) maxAbs = std::max(maxAbs, std::abs(outL[i]));
        CHECK(maxAbs < 1e-3f, "silence stays silent");
    }

    // ---- 4. high amplitude input stays finite (NaN/Inf guard) ----
    {
        auto e = makeEngine();
        Params p; p.gravity = 1.0f; p.freeze = 1.0f; p.absorb = 1.0f; p.mix = 1.0f;
        p.pitchDive = -12.0f; p.width = 2.0f;
        e->setParams(p);
        std::vector<float> in(512), outL(512, 0.0f), outR(512, 0.0f);
        for (int i = 0; i < 512; ++i) in[i] = (i % 2 ? -50.0f : 50.0f); // hot square
        for (int k = 0; k < 300; ++k)
            e->process(outL.data(), outR.data(), in.data(), in.data(), 512);
        CHECK(finiteBuf(outL.data(), 512) && finiteBuf(outR.data(), 512),
              "NaN/Inf protection under hot input");
    }

    // ---- 5. all sample rates ----
    {
        double rates[] = {8000.0, 44100.0, 48000.0, 96000.0, 192000.0, 384000.0};
        bool allOk = true;
        for (double sr : rates) {
            auto e = makeEngine(sr, 256);
            Params p; p.gravity = 0.7f; p.pitchDive = -3.5f; p.freeze = 0.2f;
            e->setParams(p);
            std::vector<float> in(256), outL(256, 0.0f), outR(256, 0.0f);
            fillSine(in, 1000.0f, 0.3f, (float)sr);
            for (int k = 0; k < 100; ++k)
                e->process(outL.data(), outR.data(), in.data(), in.data(), 256);
            if (!finiteBuf(outL.data(), 256)) allOk = false;
        }
        CHECK(allOk, "six sample rates 8k..384k");
    }

    // ---- 6. rapid parameter changes stay stable ----
    {
        auto e = makeEngine();
        std::vector<float> in(512), outL(512, 0.0f), outR(512, 0.0f);
        fillSine(in, 300.0f, 0.5f, 48000.0);
        std::mt19937 rng(42);
        std::uniform_real_distribution<float> u(0.0f, 1.0f);
        bool ok = true;
        for (int k = 0; k < 400; ++k) {
            Params p;
            p.gravity = u(rng); p.pitchDive = -12 + 24 * u(rng);
            p.freeze = u(rng); p.absorb = u(rng);
            p.width = 2.0f * u(rng); p.mix = u(rng);
            p.outputDb = -24 + 36 * u(rng);
            p.bypass = u(rng) > 0.9f;
            e->setParams(p);
            e->process(outL.data(), outR.data(), in.data(), in.data(), 512);
            if (!finiteBuf(outL.data(), 512)) ok = false;
        }
        CHECK(ok, "rapid automation stability");
    }

    // ---- 7. width=0 collapses wet to mono ----
    {
        auto e = makeEngine();
        Params p; p.width = 0.0f; p.mix = 1.0f; p.gravity = 0.3f;
        e->setParams(p);
        std::vector<float> inL(512), inR(512), outL(512, 0.0f), outR(512, 0.0f);
        fillSine(inL, 500.0f, 0.5f, 48000.0);
        for (int i = 0; i < 512; ++i) inR[i] = -inL[i]; // anti-phase
        for (int k = 0; k < 200; ++k)
            e->process(outL.data(), outR.data(), inL.data(), inR.data(), 512);
        float maxDiff = 0;
        for (int i = 0; i < 512; ++i)
            maxDiff = std::max(maxDiff, std::abs(outL[i] - outR[i]));
        CHECK(maxDiff < 0.05f, "width=0 mono collapse of wet");
    }

    // ---- 8. visualizer bands respond to input ----
    {
        auto e = makeEngine();
        std::vector<float> in(512), inR(512);
        fillSine(in, 80.0f, 0.8f, 48000.0); // bass heavy
        inR = in;
        for (int k = 0; k < 100; ++k) e->publishAnalysis(in.data(), inR.data(), 512);
        CHECK(e->getBandLow() > e->getBandHigh(), "low band > high band for bass sine");
        CHECK(e->getRmsIn() > 0.1f, "rms responds");
    }

    // ---- 9. all 50 presets: valid ranges + finite output ----
    {
        bool ok = true;
        for (int i = 0; i < kNumPresets; ++i) {
            const auto& pr = factoryPresets()[static_cast<size_t>(i)];
            const auto& p = pr.p;
            if (p.gravity < 0 || p.gravity > 1) ok = false;
            if (p.pitchDive < -12 || p.pitchDive > 12) ok = false;
            if (p.freeze < 0 || p.freeze > 1) ok = false;
            if (p.absorb < 0 || p.absorb > 1) ok = false;
            if (p.width < 0 || p.width > 2) ok = false;
            if (p.mix < 0 || p.mix > 1) ok = false;
            if (p.outputDb < -24 || p.outputDb > 12) ok = false;

            auto e = makeEngine();
            e->setParams(p);
            std::vector<float> in(512), outL(512, 0.0f), outR(512, 0.0f);
            fillSine(in, 440.0f, 0.5f, 48000.0);
            for (int k = 0; k < 60; ++k)
                e->process(outL.data(), outR.data(), in.data(), in.data(), 512);
            if (!finiteBuf(outL.data(), 512) || !finiteBuf(outR.data(), 512)) ok = false;
        }
        CHECK(ok, "all 50 presets ranges + finite output");

        // unique names
        bool uniq = true;
        for (int i = 0; i < kNumPresets; ++i)
            for (int j = i + 1; j < kNumPresets; ++j)
                if (std::string(factoryPresets()[i].name) == factoryPresets()[j].name)
                    uniq = false;
        CHECK(uniq, "50 unique preset names");
    }

    // ---- 10. reset/prepare idempotent ----
    {
        auto e = makeEngine();
        e->prepare(44100.0, 256);
        e->prepare(48000.0, 1024); // re-prepare
        std::vector<float> in(1024, 0.25f), outL(1024, 0.0f), outR(1024, 0.0f);
        e->process(outL.data(), outR.data(), in.data(), in.data(), 1024);
        CHECK(finiteBuf(outL.data(), 1024), "re-prepare then process");
    }

    // Irregular host blocks must never write beyond the actual sample count.
    {
        auto e = makeEngine(48000.0, 1024);
        Params p; p.freeze = 1.0f;
        e->setParams(p);
        bool ok = true;
        for (int n : {16, 31, 64, 127, 256, 511, 1024, 2048}) {
            std::vector<float> in(n, 0.2f), l(n), r(n);
            for (int k = 0; k < 150; ++k)
                e->process(l.data(), r.data(), in.data(), in.data(), n);
            ok = ok && finiteBuf(l.data(), n) && finiteBuf(r.data(), n);
        }
        CHECK(ok, "freeze handles actual irregular block lengths");
    }

    // A new prepare must be equivalent to preparing a fresh engine.
    {
        auto used = makeEngine(192000.0, 512);
        std::vector<float> in(512, 0.2f), l(512), r(512), freshL(512), freshR(512);
        for (int k = 0; k < 60; ++k)
            used->process(l.data(), r.data(), in.data(), in.data(), 512);
        used->prepare(8000.0, 512);
        auto fresh = makeEngine(8000.0, 512);
        used->process(l.data(), r.data(), in.data(), in.data(), 512);
        fresh->process(freshL.data(), freshR.data(), in.data(), in.data(), 512);
        CHECK(l == freshL && r == freshR, "prepare resets all audio state");
    }

    // Bypass must use current input, not the previous contents of output buffers.
    {
        auto e = makeEngine();
        std::vector<float> in(512, 0.25f), l(512), r(512);
        e->process(l.data(), r.data(), in.data(), in.data(), 512);
        Params p; p.bypass = true; e->setParams(p);
        std::fill(l.begin(), l.end(), std::numeric_limits<float>::quiet_NaN());
        std::fill(r.begin(), r.end(), std::numeric_limits<float>::quiet_NaN());
        e->process(l.data(), r.data(), in.data(), in.data(), 512);
        CHECK(finiteBuf(l.data(), 512) && finiteBuf(r.data(), 512), "bypass ignores output storage contents");
    }

    // A dry signal must remain dry even while spectral freeze is active.
    {
        auto e = makeEngine();
        Params p; p.mix = 0.0f; p.freeze = 1.0f;
        e->setParams(p);
        std::vector<float> in(512, 0.25f), l(512), r(512);
        for (int k = 0; k < 500; ++k)
            e->process(l.data(), r.data(), in.data(), in.data(), 512);
        bool ok = true;
        for (int i = 0; i < 512; ++i)
            ok = ok && std::abs(l[i] - in[i]) < 1e-6f && std::abs(r[i] - in[i]) < 1e-6f;
        CHECK(ok, "mix zero remains dry with freeze enabled");
    }

    // Non-finite upstream audio must not poison delay/FFT or analysis state.
    {
        auto e = makeEngine();
        Params p; p.freeze = 1.0f; e->setParams(p);
        std::vector<float> in(512, 0.1f), l(512), r(512);
        in[0] = std::numeric_limits<float>::quiet_NaN();
        in[1] = std::numeric_limits<float>::infinity();
        e->publishAnalysis(in.data(), in.data(), 512);
        e->process(l.data(), r.data(), in.data(), in.data(), 512);
        bool ok = finiteBuf(l.data(), 512) && finiteBuf(r.data(), 512) && std::isfinite(e->getRmsIn());
        std::fill(in.begin(), in.end(), 0.1f);
        for (int k = 0; k < 100; ++k) {
            e->process(l.data(), r.data(), in.data(), in.data(), 512);
            ok = ok && finiteBuf(l.data(), 512) && finiteBuf(r.data(), 512);
        }
        CHECK(ok, "NaN and Inf input do not poison processing");
    }

    // Stereo channels must stay independent: L input must not leak into R output.
    {
        auto e = makeEngine();
        Params p; p.gravity = 1.0f; p.absorb = 1.0f; p.mix = 1.0f;
        e->setParams(p);
        std::vector<float> l(512, 0.0f), r(512, 0.0f), outL(512), outR(512);
        // feed a strong signal only on L
        for (int k = 0; k < 200; ++k) {
            std::fill(l.begin(), l.end(), 0.5f);
            std::fill(r.begin(), r.end(), 0.0f);
            e->process(outL.data(), outR.data(), l.data(), r.data(), 512);
        }
        float leak = 0.0f;
        for (float v : outR) leak += std::abs(v);
        CHECK(leak < 512.0f * 0.02f, "L signal does not leak into R (no shared delay state)");
    }

    // Freeze must sustain: after input stops, energy should persist, not vanish.
    {
        auto e = makeEngine();
        Params p; p.freeze = 1.0f; p.mix = 1.0f; p.gravity = 0.0f; p.absorb = 0.0f;
        e->setParams(p);
        std::vector<float> in(512, 0.3f), l(512), r(512);
        for (int k = 0; k < 300; ++k)
            e->process(l.data(), r.data(), in.data(), in.data(), 512);
        // stop the input
        std::vector<float> silence(512, 0.0f);
        float energyDuring = 0.0f, energyAfter = 0.0f;
        for (int k = 0; k < 5; ++k) {
            e->process(l.data(), r.data(), silence.data(), silence.data(), 512);
            for (int i = 0; i < 512; ++i) energyDuring += std::abs(l[i]) + std::abs(r[i]);
        }
        for (int k = 0; k < 40; ++k) {
            e->process(l.data(), r.data(), silence.data(), silence.data(), 512);
            for (int i = 0; i < 512; ++i) energyAfter += std::abs(l[i]) + std::abs(r[i]);
        }
        CHECK(energyAfter > 0.0f, "freeze sustains energy after input stops");
        CHECK(energyAfter < energyDuring * 40.0f + 1.0f, "freeze tail decays, not infinite");
    }

    // Pitch at 0 semitones should be a near-pass-through (no big delay/artifact).
    {
        auto e = makeEngine();
        Params p; p.pitchDive = 0.0f; p.mix = 1.0f; p.gravity = 0.0f; p.absorb = 0.0f;
        e->setParams(p);
        std::vector<float> in(512), l(512), r(512);
        for (int i = 0; i < 512; ++i) in[i] = 0.2f * std::sin(0.05f * i);
        e->process(l.data(), r.data(), in.data(), in.data(), 512);
        float err = 0.0f;
        for (int i = 64; i < 512; ++i) err += std::abs(l[i] - in[i]);
        CHECK(err < 512.0f * 0.05f, "pitch 0 semitones is near pass-through");
    }

    // Freeze must not add energy while bypass is engaged.
    {
        auto e = makeEngine();
        Params p; p.freeze = 1.0f; p.mix = 1.0f; p.bypass = true;
        e->setParams(p);
        std::vector<float> in(512, 0.25f), l(512), r(512);
        for (int k = 0; k < 600; ++k)
            e->process(l.data(), r.data(), in.data(), in.data(), 512);
        bool ok = true;
        for (int i = 0; i < 512; ++i)
            ok = ok && std::abs(l[i] - in[i]) < 1e-6f && std::abs(r[i] - in[i]) < 1e-6f;
        CHECK(ok, "freeze is silent while bypass is on");
    }

    std::printf("\nDSP checks: %d passed, %d failed (total %d)\n",
                passed, failed, passed + failed);
    return failed == 0 ? 0 : 1;
}
