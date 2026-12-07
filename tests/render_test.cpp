// render_test.cpp - Murmur FX through the real plugin code (in-process host): silence in gives silence out for
// every program, grains never read across the write head, and every program rendered over drums and piano to
// build/renders/NN Name.wav.
//
// SPDX-License-Identifier: MIT
//
// Build and run (from the project folder):  python tools/run_tests.py

#include "../src/MurmurFX.cpp"
#include "mini_host.h"

#include <cstdlib>
#include <functional>
#include <memory>

// a finger dragging Position back and forth (30 screen updates a second)
static std::function<void(int64_t)> bowFinger(mh::Host& h, float c, float a, double f)
{
    mh::Host* hp = &h;
    auto last = std::make_shared<int64_t>(-1);
    return [hp, c, a, f, last](int64_t at) {
        const int64_t step = (int64_t)(hp->sr / 30.0);
        if (*last >= 0 && at - *last < step) return;
        *last = at;
        const double t = (double)at / hp->sr;
        hp->setPlain(kPos, 100.0f * (c + a * (float)std::sin(2.0 * 3.14159265358979 * f * t)));
    };
}

static int g_fail = 0;
#define CHECK(cond, ...) do { if (!(cond)) { std::printf("FAIL  " __VA_ARGS__); std::printf("\n"); ++g_fail; } } while (0)

int main(int argc, char** argv)
{
    const std::string out = argc > 1 ? argv[1] : "build/renders";
    const std::string content = argc > 2 ? argv[2] : "build/test-inputs";
    const double sr = 44100.0;
    int nProg = 0;
    { mh::Host h(new MurmurFX(), sr); nProg = h.programs(); }

    // ---------------------------------------------------------------- silence in, silence out
    for (int pi = 0; pi < nProg; ++pi)
    {
        mh::Host h(new MurmurFX(), sr);
        h.program(pi);
        h.run((int)(3.0 * sr), [](int64_t) { return 0.0f; });
        const mh::Stats s = mh::measure(h.outL, h.outR, 0, h.outL.size());
        CHECK(s.finite && s.peak < 1e-5f, "%s: silence in gave %.1f dB out", h.programName(pi).c_str(), mh::dB(s.peak));
    }
    std::printf("silence: %d programs checked\n", nProg);

    // ---------------------------------------------------------------- write head: a pure sine stays smooth
    // Any grain that read across the write head would splice old and new audio: a step in the waveform.
    struct Case { const char* what; float pos, size, pitch, rev, scan; bool freeze; };
    const Case cases[] = {
        { "pos 0, 2 s grains, +12 st",          0.0f, 2000.0f,  12.0f,   0.0f, 0.0f, false },
        { "pos 0, 2 s grains, +24 st",          0.0f, 2000.0f,  24.0f,   0.0f, 0.0f, false },
        { "pos 0, 300 ms grains, -24 st",       0.0f,  300.0f, -24.0f,   0.0f, 0.0f, false },
        { "pos 0, 2 s grains, reverse",         0.0f, 2000.0f,   0.0f, 100.0f, 0.0f, false },
        { "pos 100, 2 s grains, +24 st",      100.0f, 2000.0f,  24.0f,  50.0f, 0.0f, false },
        { "frozen, scan +4x, +12 st",          30.0f,  500.0f,  12.0f,  50.0f, 4.0f, true  },
        { "frozen, scan -4x, -12 st",          30.0f,  500.0f, -12.0f,   0.0f, -4.0f, true },
    };
    const double f0 = 110.0;
    for (const Case& c : cases)
    {
        mh::Host h(new MurmurFX(), sr);
        h.program(0);
        h.setPlain(kMix, 100.0f); h.setPlain(kKillDry, 1.0f); h.setPlain(kFeedback, 0.0f);
        h.setPlain(kPos, c.pos); h.setPlain(kSize, c.size); h.setPlain(kDensity, 60.0f); h.setPlain(kSpray, 100.0f);
        h.setPlain(kJitter, 100.0f); h.setPlain(kPitch, c.pitch); h.setPlain(kPitchSpray, 0.0f); h.setPlain(kReverse, c.rev);
        h.setPlain(kFType, 0.0f); h.setPlain(kDrift, 0.0f); h.setPlain(kDMix, 0.0f); h.setPlain(kRMix, 0.0f);
        h.setPlain(kDuck, 0.0f); h.setPlain(kGainSpray, 0.0f); h.setPlain(kScan, c.scan);
        auto sine = [&](int64_t i) { return 0.5f * (float)std::sin(6.283185307179586 * f0 * (double)i / sr); };
        h.run((int)(11.0 * sr), sine);                      // history full (and the first grains well inside it)
        if (c.freeze) h.setPlain(kFreeze, 1.0f);
        h.clear();
        h.run((int)(6.0 * sr), sine);
        const mh::Stats s = mh::measure(h.outL, h.outR, 0, h.outL.size());
        // the smoothest possible output: sines at f0 * 2^(pitch/12) and its scan-shifted neighbours
        const double fmax = f0 * std::pow(2.0, std::fabs(c.pitch) / 12.0) * (c.freeze ? 5.0 : 1.0);
        const double w = 6.283185307179586 * fmax / sr;
        const float limit = (float)(std::max(0.02, 4.0 * s.peak * w * w));
        std::printf("write head: %-30s peak %6.1f dB  d2 %.4f (smooth below %.4f)\n", c.what, mh::dB(s.peak), s.d2, limit);
        CHECK(s.finite, "write head %s: NaN/Inf", c.what);
        CHECK(s.peak > 0.01f, "write head %s: no grains", c.what);
        CHECK(s.d2 < limit, "write head %s: step in the waveform (d2 %.4f)", c.what, s.d2);
    }

    // ---------------------------------------------------------------- every program over drums, then piano
    std::vector<float> drums = mh::readWavMono(content + "/15 Drum Loop.wav");
    std::vector<float> piano = mh::readWavMono(content + "/04 Felt Piano.wav");
    if (drums.empty() || piano.empty()) { std::printf("FAIL  test inputs missing in %s\n", content.c_str()); return 1; }
    const int64_t nD = (int64_t)(5.0 * sr), nP = (int64_t)(5.0 * sr);
    auto input = [&](int64_t i) -> float {
        if (i < nD) return 0.8f * drums[(size_t)(i % (int64_t)drums.size())];
        if (i < nD + nP) return 0.8f * piano[(size_t)((i - nD) % (int64_t)piano.size())];
        return 0.0f;
    };
    std::printf("Murmur FX: %d programs -> %s\n", nProg, out.c_str());
    std::printf("  %-18s %8s %8s %8s %8s %7s\n", "program", "peak", "rms", "tail", "dc", "d2");
    for (int pi = 0; pi < nProg; ++pi)
    {
        mh::Host h(new MurmurFX(), sr);
        h.program(pi);
        const std::string name = h.programName(pi);
        if (name == "Scratch") h.before = bowFinger(h, 0.25f, 0.15f, 0.4);
        h.run((int)(13.0 * sr), input);
        const mh::Stats all = mh::measure(h.outL, h.outR, 0, h.outL.size());
        const mh::Stats on = mh::measure(h.outL, h.outR, (size_t)(0.5 * sr), (size_t)(10.0 * sr));
        const mh::Stats tail = mh::measure(h.outL, h.outR, (size_t)(12.5 * sr), (size_t)(13.0 * sr));
        std::printf("  %-18s %6.1fdB %6.1fdB %6.1fdB %+8.4f %7.3f\n", name.c_str(), mh::dB(all.peak), mh::dB(on.rms),
                    mh::dB(tail.rms), all.dc, all.d2);
        CHECK(all.finite, "%s: NaN/Inf", name.c_str());
        CHECK(all.peak < 0.995f, "%s: peak %.3f clips", name.c_str(), all.peak);
        CHECK(on.rms > 0.003f, "%s: almost silent (%.1f dB)", name.c_str(), mh::dB(on.rms));
        CHECK(std::fabs(all.dc) < 0.01f, "%s: DC %.4f", name.c_str(), all.dc);
        char fn[512];
        std::snprintf(fn, sizeof fn, "%s/%02d %s.wav", out.c_str(), pi + 1, name.c_str());
        mh::writeWav(fn, h.outL, h.outR, (int)sr);
    }
    // ---------------------------------------------------------------- touch 0.3.1: Freeze + the strip on Position
    // scratches the history; Bow and the ribbon are gone (a project saved in Bow mode plays as always)
    {
        mh::Host h(new MurmurFX(), sr);
        h.program(0);
        CHECK(h.p->getInt(kPadY) == kTdPosition, "touch: Strip To starts at %d, not Position", h.p->getInt(kPadY));
        CHECK(h.p->getInt(kOpenList) == 0, "touch: a pick-list is open at start");
        h.setPlain(kMix, 100.0f); h.setPlain(kKillDry, 1.0f); h.setPlain(kRMix, 0.0f); h.setPlain(kDMix, 0.0f);
        h.setPlain(kPadMode, 1.0f); h.setPlain(kBowRel, 150.0f); h.setPlain(kDensity, 60.0f); h.setPlain(kSize, 120.0f);
        h.run((int)(4.0 * sr), input, {}, false);           // fill the history with drums
        h.setPlain(kFreeze, 1.0f);
        h.clear();
        h.run((int)(1.5 * sr), input);                       // frozen, finger still: the cloud still plays
        h.before = bowFinger(h, 0.3f, 0.2f, 0.5);
        h.run((int)(2.0 * sr), input);                       // scratching
        h.before = nullptr;
        const mh::Stats still = mh::measure(h.outL, h.outR, (size_t)(0.5 * sr), (size_t)(1.5 * sr));
        const mh::Stats moving = mh::measure(h.outL, h.outR, (size_t)(2.0 * sr), (size_t)(3.5 * sr));
        std::printf("touch: frozen, old Bow setting: still %.1f dB, scratching %.1f dB\n", mh::dB(still.rms), mh::dB(moving.rms));
        CHECK(still.rms > 0.02f, "touch: a project saved in Bow mode is silent at rest (%.1f dB)", mh::dB(still.rms));
        CHECK(moving.rms > 0.02f, "touch: scratching is too quiet (%.1f dB)", mh::dB(moving.rms));
        h.setPlain(kPadYDepth, 50.0f); h.setPlain(kPadY, (float)kTdPitch); h.setPlain(kTouchY, 1.0f);
        CHECK(h.display(kTouchY) == "Pitch +12 st", "touch: strip -> Pitch reads '%s'", h.display(kTouchY).c_str());
        h.setPlain(kPadY, (float)kTdBlend);
        CHECK(h.display(kTouchY) == "Mix +50%", "touch: strip -> Mix reads '%s'", h.display(kTouchY).c_str());
    }
    {
        // the ribbon does nothing any more: a saved ribbon bend changes not one sample
        auto render = [&](bool ribbon) {
            mh::Host h(new MurmurFX(), sr);
            h.program(0);
            h.setPlain(kMix, 100.0f);
            if (ribbon) { h.setPlain(kRibDst, (float)kTdPitch); h.setPlain(kRibDepth, 100.0f); h.setPlain(kRibbon, 1.0f); }
            h.run((int)(3.0 * sr), input);
            return std::make_pair(h.outL, h.outR);
        };
        const auto plain = render(false), bent = render(true);
        float diff = 0.0f;
        for (size_t i = 0; i < plain.first.size(); ++i)
            diff = std::max(diff, std::max(std::fabs(plain.first[i] - bent.first[i]), std::fabs(plain.second[i] - bent.second[i])));
        std::printf("touch: old ribbon bend, largest difference %.2g\n", diff);
        CHECK(diff < 1e-6f, "touch: the removed ribbon still changes the sound (%.3g)", diff);
    }
    std::printf("render_test: %s (%d failures)\n", g_fail ? "FAIL" : "PASS", g_fail);
    return g_fail ? 1 : 0;
}
