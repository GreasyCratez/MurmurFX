// MurmurFX.cpp - Murmur FX: live granular effect for standalone MPCs (and the MPC Sample as Knob FX). GreasyCratez.
//
// SPDX-License-Identifier: MIT
//
// Signal flow:
//
//   in --+--------------------------------------------------------------------------- dry ----+
//        |                                                                                    |
//        +--> history (last ~10 s, stereo) --> grains --> Filter -> Drift -> Width -> Delay -> Reverb
//             ^   (Freeze stops writing)         |   Position = how far back, Spray, Size, Density / Sync,     |
//             |                                  |   Pitch + Pitch Spray (Spray Scale), Reverse, Pan / Gain    |
//             +---- Feedback (soft clip, DC) ----+   Spray, window Sides / Tilt / Curve                        |
//                                                                                     Duck (input loud = less) |
//                                                                         Mix (equal power) <------------------+
//                                                                                    |
//                                                                     Level -> DC block / soft clip -> out
//
// Grains are placed so they never read across the write head (the newest sample next to the oldest): a grain read
// faster than real time starts far enough back, a slow or reversed one not so far back that it runs off the end.
// With Freeze on, Scan moves the cloud through the frozen history.
//
// Touch surface (GRAINS page; settings on TOUCH). 0.3.0: a touch strip where the drawn history was. "Strip To" picks
// what it plays (a pick-list on the page: Open List): Position (default) binds the strip to Position itself, how far
// back, so the knob follows the finger; any other target is bent by Strip (rest 0.5) times Strip Depth, and springs
// back if Strip Spring is on. Beside it the cloud pad: Density (up) and Spray (across). Flock Lag glides the cloud
// after the finger; with Freeze, the strip on Position scratches through the frozen past. 0.3.1 took the ribbon and
// the Steer / Bow switch out (they did not work on the MPC): their parameters stay, hidden and ignored, so saved
// projects keep their place, and a project saved in Bow mode just plays normally. (The instrument's live
// markers are left out here: they need a thread that talks to the host, and this effect has none. For the same
// reason a pick-list stays open after a choice, until Done or a touch outside it.)
//
// The engine in src/mm is the same as the Murmur instrument's (keep the two copies identical). No worker thread:
// everything is set up in prepare(), and process() never allocates, locks, logs or touches files.
//
// Parameter order is permanent (saved projects, MPC Sample knob mapping in plugin.json): append only.

#include "mpc_plugin.h"
#include "gc_preset_report.h"   // the MPC's knobs follow a preset pick
#include "mm/common.h"
#include "mm/fx.h"
#include "mm/grains.h"
#include "mm/touch.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

using namespace mm;

namespace {

enum Param
{
    kLevel = 0, kMix, kFeedback, kPos, kSize, kDensity, kSpray, kScan, kJitter, kPitch, kPitchSpray, kScale, kReverse,
    kPanSpray, kGainSpray, kFreeze, kSync, kDuck, kWidth, kSides, kTilt, kCurve,
    kFType, kCutoff, kReso, kDrift,
    kDTime, kDSync, kDFb, kDTone, kDMix, kDPing,
    kRSize, kRDecay, kRDamp, kRMix, kRPre,
    kKillDry,
    // touch surface (appended in 0.2.0)
    kTouchY, kRibbon, kRibbonY, kPadMode, kPadY, kPadYDepth, kPadSpring, kLag, kBowRel,
    kRibDst, kRibDepth, kRibSpring, kSnap, kPadOn, kRibOn, kOrbPad,
    // screen only (0.3.0): which pick-list shows (0 closed, 1 Strip To, 2 Ribbon To)
    kOpenList,
    kNumParams
};

constexpr int kChunk = 32;
constexpr float kHistorySec = 10.0f;

std::string fmtMs(float ms)
{
    char b[32];
    if (ms < 10.0f) std::snprintf(b, sizeof b, "%.1f ms", (double)ms);
    else if (ms < 1000.0f) std::snprintf(b, sizeof b, "%.0f ms", (double)ms);
    else std::snprintf(b, sizeof b, "%.2f s", (double)ms * 0.001);
    return b;
}

} // namespace

class MurmurFX : public mpc::Plugin
{
public:
    MurmurFX() : mpc::Plugin(makeInfo())
    {
        declareParams();
        if (numParams() != kNumParams) mpc::log("Murmur FX: parameter count mismatch (%d)", numParams());
        addPrograms();
    }

    void prepare(double sampleRate, int maxBlockSize) override
    {
        sr_ = (float)sampleRate;
        uint32_t n = 1;
        while ((float)n < (kHistorySec + 0.6f) * sr_) n <<= 1;
        ringL_.assign(n, 0.0f); ringR_.assign(n, 0.0f);
        mask_ = n - 1;
        histLen_ = std::min((float)(n - 64), kHistorySec * sr_);
        post_.prepare(sr_, std::max(maxBlockSize, kChunk));
        dc_.prepare(sr_);
        fbDc_.prepare(sr_);
        envFollow_ = 0.0f;
        levelSm_ = levelGain(get(kLevel));
        resetState();
    }

    void reset() override { resetState(); }

    void process(mpc::ProcessContext& ctx) override
    {
        if (ringL_.empty()) return;
        const int total = ctx.numFrames;
        ringL_.tend(total); ringR_.tend(total);
        const float* inL = ctx.inputs[0];
        const float* inR = ctx.numInputs > 1 ? ctx.inputs[1] : ctx.inputs[0];
        float* outL = ctx.outputs[0];
        float* outR = ctx.numOutputs > 1 ? ctx.outputs[1] : ctx.outputs[0];
        readBlockParams(ctx);
        for (int done = 0; done < total; done += kChunk)
        {
            const int m = std::min(kChunk, total - done);
            renderChunk(inL + done, inR + done, outL + done, outR + done, m);
        }
    }

    bool formatValue(int index, float v, std::string& out) override
    {
        char b[48];
        const int iv = (int)std::lround(v);
        switch (index)
        {
            case kLevel: case kMix: case kSpray: case kJitter: case kReverse: case kPanSpray: case kGainSpray: case kDuck:
            case kWidth: case kSides: case kCurve: case kReso: case kDrift: case kDFb: case kDTone: case kDMix: case kRSize:
            case kRDamp: case kRMix: case kFeedback:
                std::snprintf(b, sizeof b, "%d%%", iv); out = b; return true;
            case kPos:
                std::snprintf(b, sizeof b, "-%.2f s", (double)(v * 0.01f * kHistorySec)); out = b; return true;
            case kSize: out = fmtMs(v); return true;
            case kDensity:
                if (getBool(kSync)) { out = grainDivName(stepOf(getNormalised(kDensity), kNumGrainDivs)); return true; }
                std::snprintf(b, sizeof b, v < 10.0f ? "%.1f /s" : "%.0f /s", (double)v); out = b; return true;
            case kScan:
                if (std::fabs(v) < 0.01f) { out = "Hold"; return true; }
                std::snprintf(b, sizeof b, "%+.2fx", (double)v); out = b; return true;
            case kPitch: std::snprintf(b, sizeof b, iv == 0 ? "0 st" : "%+d st", iv); out = b; return true;
            case kPitchSpray: std::snprintf(b, sizeof b, "%.1f st", (double)v); out = b; return true;
            case kTilt:
                if (iv == 0) { out = "Even"; return true; }
                std::snprintf(b, sizeof b, iv < 0 ? "Swell %d" : "Pluck %d", std::abs(iv)); out = b; return true;
            case kCutoff:
                if (v >= 1000.0f) std::snprintf(b, sizeof b, "%.1f kHz", (double)v * 0.001);
                else std::snprintf(b, sizeof b, "%.0f Hz", (double)v);
                out = b; return true;
            case kDTime:
                if (getBool(kDSync)) { out = delayDivName(stepOf(getNormalised(kDTime), kNumDelayDivs)); return true; }
                out = fmtMs(v); return true;
            case kRDecay: std::snprintf(b, sizeof b, v < 10.0f ? "%.1f s" : "%.0f s", (double)v); out = b; return true;
            case kRPre: out = fmtMs(v); return true;
            case kTouchY:
                touchText(b, sizeof b, getInt(kPadY), v, get(kPadYDepth) * 0.01f, getInt(kSnap), getInt(kScale), true);
                out = b; return true;
            case kRibbon:
                touchText(b, sizeof b, getInt(kRibDst), v, get(kRibDepth) * 0.01f, getInt(kSnap), getInt(kScale), true);
                out = b; return true;
            case kPadYDepth: case kRibDepth: std::snprintf(b, sizeof b, "%+d%%", iv); out = b; return true;
            case kLag: if (v < 1.0f) { out = "Off"; return true; } out = fmtMs(v); return true;
            case kBowRel: out = fmtMs(v); return true;
            case kRibbonY: out = ""; return true;
            default: break;
        }
        return false;
    }

private:
    static mpc::PluginInfo makeInfo()
    {
        mpc::PluginInfo i;
        i.name = "Murmur FX";
        i.vendor = "GreasyCratez";
        i.uniqueId = MPC_FOURCC('M', 'r', 'F', 'x');   // == "uid" in plugin.json
        i.version = 3040;
        i.isInstrument = false;
        i.numInputs = 2;
        i.numOutputs = 2;
        i.tailSamples = 0;   // grains, feedback and reverb ring on
        return i;
    }

    void declareParams()
    {
        using namespace mpc;
        auto pct = [&](const char* id, const char* name, float def) { addParam(floatParam(id, name, 0.0f, 100.0f, def, "%", 0)); };
        auto choices = [](const char* const* n, int count) { std::vector<std::string> v; for (int i = 0; i < count; ++i) v.push_back(n[i]); return v; };
        pct("level", "Level", 100);                                         // output level (param 0: harmless)
        pct("mix", "Mix", 45);                                              // dry / cloud
        addParam(floatParam("feedback", "Feedback", 0.0f, 95.0f, 0.0f, "%", 0));   // cloud back into the history
        pct("pos", "Position", 8);                                          // how far back in the history
        addParam(logParam("size", "Size", 5.0f, 2000.0f, 160.0f, "ms", 1));
        addParam(logParam("density", "Density", 0.5f, 200.0f, 16.0f, "/s", 1));
        pct("spray", "Spray", 10);
        addParam(floatParam("scan", "Scan", -4.0f, 4.0f, 0.0f, "x", 2));     // moves through the history while frozen
        pct("jitter", "Time Jitter", 40);
        addParam(intParam("pitch", "Pitch", -24, 24, 0, "st"));
        addParam(floatParam("pspray", "Pitch Spray", 0.0f, 24.0f, 0.0f, "st", 1));
        addParam(choiceParam("scale", "Spray Scale", choices(scaleNames(), kNumScales), 0));
        pct("reverse", "Reverse", 0);
        pct("panspray", "Pan Spray", 50);
        pct("gainspray", "Gain Spray", 10);
        addParam(boolParam("freeze", "Freeze", false));
        addParam(boolParam("sync", "Sync", false));
        pct("duck", "Duck", 0);                                             // cloud dips while the input is loud
        addParam(floatParam("width", "Width", 0.0f, 200.0f, 100.0f, "%", 0));
        pct("sides", "Sides", 70);
        addParam(floatParam("tilt", "Tilt", -100.0f, 100.0f, 0.0f, "%", 0));
        pct("curve", "Curve", 50);
        addParam(choiceParam("ftype", "Filter Type", { "Off", "Low Pass", "Band Pass", "High Pass" }, 1));
        addParam(logParam("cutoff", "Cutoff", 20.0f, 20000.0f, 20000.0f, "Hz", 0));
        pct("reso", "Resonance", 10);
        pct("drift", "Drift", 15);
        addParam(logParam("dtime", "Delay Time", 1.0f, 2000.0f, 375.0f, "ms", 1));
        addParam(boolParam("dsync", "Delay Sync", false));
        addParam(floatParam("dfb", "Delay Fdbk", 0.0f, 95.0f, 35.0f, "%", 0));
        pct("dtone", "Delay Tone", 55);
        pct("dmix", "Delay Mix", 0);
        addParam(boolParam("dping", "Ping Pong", true));
        pct("rsize", "Room Size", 70);
        addParam(logParam("rdecay", "Reverb Decay", 0.3f, 30.0f, 4.0f, "s", 1));
        pct("rdamp", "Damping", 45);
        pct("rmix", "Reverb Mix", 20);
        addParam(floatParam("rpre", "Pre-Delay", 0.0f, 250.0f, 20.0f, "ms", 0));
        addParam(boolParam("killdry", "Kill Dry", false));                  // for send / return use

        // ---- touch surface (0.2.0; renamed for the 0.3.0 strip, ids kept). Strip and Ribbon are automatable, so a
        // touch performance can be recorded.
        const std::vector<std::string> dsts = choices(touchDstNames(true), kNumTouchDst);
        addParam(floatParam("touchy", "Strip", 0.0f, 1.0f, 0.5f, "", 3));            // the touch strip (0.5 = rest)
        // the ribbon and Pad Mode / Bow Release were removed in 0.3.1: kept (ids and order are permanent), not
        // automatable, not on any page, and never read
        auto gone = [this](mpc::Param p) { p.automatable = false; addParam(p); };
        gone(floatParam("ribbon", "Ribbon", 0.0f, 1.0f, 0.5f, "", 3));
        { mpc::Param p = floatParam("ribbony", "Ribbon Y", 0.0f, 1.0f, 0.5f, "", 3); p.automatable = false; addParam(p); }
        gone(choiceParam("padmode", "Pad Mode", { "Steer", "Bow" }, 0));
        addParam(choiceParam("pady", "Strip To", dsts, kTdPosition));                // Position: the strip IS Position
        addParam(floatParam("padydep", "Strip Depth", -100.0f, 100.0f, 60.0f, "%", 0));
        addParam(boolParam("padspring", "Strip Spring", false));
        addParam(floatParam("lag", "Flock Lag", 0.0f, 3000.0f, 120.0f, "ms", 0, 0.4f));
        gone(logParam("bowrel", "Bow Release", 20.0f, 3000.0f, 300.0f, "ms", 1));
        gone(choiceParam("ribdst", "Ribbon To", dsts, kTdPitch));
        gone(floatParam("ribdep", "Ribbon Depth", -100.0f, 100.0f, 50.0f, "%", 0));
        gone(boolParam("ribspring", "Ribbon Spring", true));
        addParam(choiceParam("snap", "Pitch Snap", { "Off", "Semitones", "Scale" }, kSnapSemi));
        addParam(boolParam("padon", "Touch Strip", true));
        gone(boolParam("ribon", "Ribbon Strip", true));
        addParam(boolParam("orbpad", "Cloud Pad", true));
        { mpc::Param p = choiceParam("uiopen", "Open List", { "Closed", "Strip To", "Ribbon To" }, 0); p.automatable = false; addParam(p); }
    }

    void addPrograms()
    {
        std::vector<float> def((size_t)numParams());
        for (int i = 0; i < numParams(); ++i) def[(size_t)i] = param(i).def;
        struct KV { int p; float v; };
        auto prog = [&](const char* name, std::initializer_list<KV> kv) {
            std::vector<float> v = def;
            for (const KV& x : kv) v[(size_t)x.p] = x.v;
            addProgram(name, v);
        };
        prog("Init", {});
        prog("Cloud Wash", { { kMix, 55 }, { kPos, 15 }, { kSize, 280 }, { kDensity, 22 }, { kSpray, 30 }, { kPanSpray, 80 },
                             { kRMix, 40 }, { kRDecay, 7 }, { kDrift, 35 } });
        prog("Octave Shimmer", { { kMix, 45 }, { kPitchSpray, 12 }, { kScale, kScaleOct }, { kSize, 220 }, { kDensity, 20 },
                                 { kSpray, 20 }, { kFeedback, 35 }, { kRMix, 45 }, { kRDecay, 10 }, { kRSize, 95 } });
        prog("Reverse Echoes", { { kMix, 50 }, { kReverse, 100 }, { kPos, 12 }, { kSize, 420 }, { kDensity, 6 }, { kTilt, -70 },
                                 { kDMix, 25 }, { kDSync, 1 }, { kRMix, 25 } });
        prog("Stutter Sync", { { kMix, 60 }, { kSync, 1 }, { kDensity, 25.0f }, { kSize, 70 }, { kPos, 3 }, { kSpray, 2 },
                               { kJitter, 0 }, { kTilt, 40 }, { kPanSpray, 30 }, { kRMix, 10 } });
        prog("Tape Smear", { { kMix, 50 }, { kSize, 600 }, { kDensity, 10 }, { kSpray, 12 }, { kPitchSpray, 0.3f }, { kDrift, 70 },
                             { kFType, 1 }, { kCutoff, 5000 }, { kFeedback, 25 }, { kRMix, 20 } });
        prog("Glitch Rain", { { kMix, 50 }, { kSize, 30 }, { kDensity, 90 }, { kSpray, 70 }, { kJitter, 95 }, { kPitchSpray, 12 },
                              { kScale, kScalePenta }, { kReverse, 30 }, { kGainSpray, 60 }, { kPanSpray, 100 }, { kRMix, 25 } });
        prog("Dark Halo", { { kMix, 55 }, { kPitch, -12 }, { kSize, 500 }, { kDensity, 14 }, { kSpray, 25 }, { kFType, 1 },
                            { kCutoff, 1800 }, { kReso, 15 }, { kRMix, 45 }, { kRDecay, 12 }, { kRDamp, 70 }, { kWidth, 150 } });
        prog("Vocal Choir", { { kMix, 50 }, { kPitchSpray, 7 }, { kScale, kScaleMajTriad }, { kSize, 180 }, { kDensity, 30 },
                              { kSpray, 18 }, { kDrift, 40 }, { kRMix, 30 }, { kDuck, 40 } });
        prog("Drum Smash", { { kMix, 40 }, { kSize, 90 }, { kDensity, 40 }, { kSpray, 8 }, { kPos, 2 }, { kTilt, 60 },
                             { kFeedback, 30 }, { kDuck, 60 }, { kRMix, 15 }, { kWidth, 160 } });
        prog("Infinite Bloom", { { kMix, 65 }, { kFeedback, 70 }, { kSize, 800 }, { kDensity, 8 }, { kSpray, 40 }, { kSides, 95 },
                                 { kDrift, 50 }, { kRMix, 50 }, { kRDecay, 18 }, { kFType, 1 }, { kCutoff, 7000 } });
        // ---- 0.3.1: no ribbon and no Bow any more; these play on the strip alone
        prog("Scratch", { { kMix, 70 }, { kPos, 20 }, { kSize, 80 }, { kDensity, 80 }, { kSpray, 0 }, { kJitter, 5 },
                          { kPanSpray, 15 }, { kLag, 0 }, { kPadY, kTdPosition }, { kRMix, 8 }, { kDrift, 0 } });
        prog("Strip Pitch", { { kMix, 55 }, { kSize, 200 }, { kDensity, 30 }, { kSpray, 8 }, { kPadY, kTdPitch }, { kPadYDepth, 50 },
                              { kPadSpring, 1 }, { kSnap, kSnapSemi }, { kRMix, 25 } });
        prog("Two Times", { { kMix, 55 }, { kPos, 4 }, { kSize, 240 }, { kDensity, 24 }, { kSpray, 6 }, { kPadY, kTdCloud2 },
                            { kPadYDepth, 50 }, { kPadSpring, 0 }, { kTouchY, 0.6f }, { kRMix, 30 }, { kDrift, 30 } });
    }

    void resetState()
    {
        pool_.clear();
        ringL_.clear();
        ringR_.clear();
        w_ = 0;
        filled_ = 0.0f;
        nextOnset_ = 0.0f;
        scanOff_ = 0.0f;
        envFollow_ = 0.0f;
        post_.reset();
        dc_.reset();
        fbDc_.reset();
        fbL_ = fbR_ = 0.0f;
        motion_.reset();
        bowGain_ = 1.0f;
    }

    struct BlockParams
    {
        CloudParams cp;
        float mix, feedback, duck, scan, level;
        bool freeze, killDry;
        int ftype; float cutoff, reso;
        PostFX::Settings fx;
        // touch surface
        float rawPos, lagSec, bowRel, wetTouch;
        int padMode;
        TouchOut to;
    };

    void readBlockParams(const mpc::ProcessContext& ctx)
    {
        BlockParams& b = bp_;
        const double bpm = (ctx.transport.valid && ctx.transport.tempoValid && ctx.transport.bpm > 20.0) ? ctx.transport.bpm : 120.0;
        CloudParams& cp = b.cp;
        cp.pos = get(kPos) * 0.01f;
        cp.sizeSec = get(kSize) * 0.001f;
        cp.density = getBool(kSync) ? (float)(bpm / 60.0 / grainDivBeats(stepOf(getNormalised(kDensity), kNumGrainDivs))) : get(kDensity);
        cp.spray = get(kSpray) * 0.01f;
        cp.jitter = get(kJitter) * 0.01f;
        cp.pitch = (float)getInt(kPitch);
        cp.pitchSpray = get(kPitchSpray);
        cp.scale = getInt(kScale);
        cp.reverse = get(kReverse) * 0.01f;
        cp.panSpray = get(kPanSpray) * 0.01f;
        cp.gainSpray = get(kGainSpray) * 0.01f;
        cp.gain = 0.8f;
        b.mix = get(kMix) * 0.01f;
        b.feedback = get(kFeedback) * 0.01f;
        b.duck = get(kDuck) * 0.01f;
        b.scan = get(kScan);
        if (std::fabs(b.scan) < 0.01f) b.scan = 0.0f;
        b.freeze = getBool(kFreeze);
        b.killDry = getBool(kKillDry);
        b.level = levelGain(get(kLevel));
        b.ftype = getInt(kFType); b.cutoff = get(kCutoff); b.reso = get(kReso) * 0.01f;
        PostFX::Settings& f = b.fx;
        f.drift = get(kDrift) * 0.01f;
        f.width = get(kWidth) * 0.01f;
        f.dSec = getBool(kDSync) ? (float)(delayDivBeats(stepOf(getNormalised(kDTime), kNumDelayDivs)) * 60.0 / bpm) : get(kDTime) * 0.001f;
        f.dFb = get(kDFb) * 0.01f; f.dTone = get(kDTone) * 0.01f; f.dMix = get(kDMix) * 0.01f; f.ping = getBool(kDPing);
        f.rSize = get(kRSize) * 0.01f; f.rDecay = get(kRDecay); f.rDamp = get(kRDamp) * 0.01f; f.rMix = get(kRMix) * 0.01f;
        f.rPre = get(kRPre) * 0.001f;
        win_.build(get(kSides) * 0.01f, get(kTilt) * 0.01f, get(kCurve) * 0.01f);
        if (!b.freeze) scanOff_ = 0.0f;

        // touch surface: the Strip moves the cloud like the instrument's matrix would (the ribbon is gone). Strip To =
        // Position: the skin binds the strip to Position itself, so Strip is not read (it may hold an old value).
        TouchOut& to = b.to;
        to = TouchOut();
        if (getInt(kPadY) != kTdPosition)
            applyTouch(to, getInt(kPadY), get(kTouchY), get(kPadYDepth) * 0.01f, getInt(kSnap), cp.scale);
        cp.pitch += to.pitch;
        cp.sizeSec = clampv(cp.sizeSec * std::exp2(to.size * 3.0f), 0.004f, 4.0f);
        cp.density = clampv(cp.density * std::exp2(to.density * 4.0f), 0.1f, 400.0f);
        cp.spray = clampv(cp.spray + to.spray, 0.0f, 1.0f);
        cp.pitchSpray = clampv(cp.pitchSpray + to.pitchSpray * 24.0f, 0.0f, 36.0f);
        cp.reverse = clampv(cp.reverse + to.reverse, 0.0f, 1.0f);
        b.scan += to.scan;
        b.mix = clampv(b.mix + to.blend, 0.0f, 1.0f);
        b.cutoff = clampv(b.cutoff * std::exp2(to.cutoff * 6.0f + to.tone * 3.0f), 20.0f, 20000.0f);
        b.wetTouch = std::max(0.0f, 1.0f + to.level);
        b.rawPos = clampv(cp.pos + to.pos, 0.0f, 1.0f);
        b.lagSec = get(kLag) * 0.001f;
        b.bowRel = get(kBowRel) * 0.001f;
        b.padMode = 0;                                       // Bow was removed in 0.3.1: always plays
    }

    // place a grain in the history so it never crosses the write head (see the top of the file)
    void spawn(int delay)
    {
        const CloudParams& cp = bp_.cp;
        const float avail = std::min(histLen_, filled_);
        if (avail < 0.05f * sr_) return;                                    // not enough history yet
        const float st = clampv(cp.pitch + sprayPitch(cp, rng_), -36.0f, 36.0f);
        const float ratio = semisToRatio(st);
        const bool rev = rng_.uni() < cp.reverse;
        const float inc = rev ? -ratio : ratio;
        const float h = bp_.freeze ? 0.0f : 1.0f;                           // how fast the write head moves
        const float margin = 64.0f + (float)delay;
        float len = std::max(64.0f, cp.sizeSec * sr_);
        // r = how fast the distance to the write head grows while the grain plays
        const float r = h - inc;
        if (std::fabs(r) * len > avail - 2.0f * margin) len = (avail - 2.0f * margin) / std::max(0.001f, std::fabs(r));
        if (len < 32.0f) return;
        float lo = margin, hi = avail - margin;
        if (r < 0.0f) lo = margin - r * len;          // catching up with the head: start further back
        else hi = avail - margin - r * len;           // falling behind: do not start so far back that it runs off the end
        if (hi < lo) return;
        float pos = (share2_ > 0.0f && rng_.uni() < share2_) ? pos2_ : posNow_;   // Cloud 2 takes its share
        if (bp_.freeze && scanOff_ != 0.0f) { pos += scanOff_; pos -= std::floor(pos); }
        float back = lo + pos * (avail - lo);
        back += cp.spray * std::sqrt(cp.spray) * 0.5f * avail * rng_.bi();
        back = clampv(back, lo, hi);
        Grain* g = pool_.alloc();
        if (g == nullptr) return;
        const double start = (double)w_ + (double)delay - (double)back;   // ring position the grain starts at
        const double fl = std::floor(start);
        g->src = nullptr; g->voice = 0; g->delay = delay;
        g->idx = (int32_t)((int64_t)fl & (int64_t)mask_);
        g->frac = (float)(start - fl);
        g->inc = inc;
        g->ph = 0.0f; g->phInc = 1.0f / len;
        float gl, gr;
        panGains(cp.panSpray * rng_.bi(), gl, gr);
        const float gain = cp.gain * overlapNorm(cp, win_) * (1.0f - cp.gainSpray * rng_.uni());
        g->gl = gl * gain; g->gr = gr * gain;
        g->bands = false;
    }

    void renderChunk(const float* inL, const float* inR, float* outL, float* outR, int m)
    {
        const BlockParams& b = bp_;
        const float dt = (float)m / sr_;
        // copy the input first: the host processes in place
        float dryL[kChunk], dryR[kChunk];
        for (int i = 0; i < m; ++i) { dryL[i] = inL[i]; dryR[i] = inR[i]; }

        // touch: Flock Lag on Position, the second cloud, the bow
        posNow_ = motion_.follow(b.rawPos, b.lagSec, dt);
        share2_ = b.to.cloud2 ? b.to.share2 : 0.0f;
        pos2_ = b.to.cloud2 ? motion_.follow2(b.to.pos2, b.lagSec, dt) : 0.5f;
        const float bowOpen = motion_.bowStep(b.rawPos, b.bowRel, dt);

        // new grains (placed against the write position at the start of this chunk)
        if (b.freeze) { scanOff_ += b.scan * dt / kHistorySec; scanOff_ -= std::floor(scanOff_); }
        while (nextOnset_ < (float)m)
        {
            spawn((int)nextOnset_);
            nextOnset_ += nextInterval(b.cp, rng_, sr_);
        }
        nextOnset_ -= (float)m;

        // grains read the history as it is now; the chunk's input is written after (a grain never needs it:
        // the head margin is larger than a chunk)
        float wl[kChunk], wr[kChunk];
        std::memset(wl, 0, sizeof wl); std::memset(wr, 0, sizeof wr);
        for (int i = 0; i < kMaxGrains; ++i)
        {
            Grain& g = pool_.g[i];
            if (!g.on) continue;
            renderRingGrain(g, win_, &ringL_[0], &ringR_[0], mask_, wl, wr, m);
            if (!g.on) --pool_.active;
        }

        // Bow and the Level touch: the cloud only while Position moves (before the feedback and the space)
        {
            const float g1 = (b.padMode == 1 ? bowOpen : 1.0f) * b.wetTouch, g0 = bowGain_;
            if (g0 != 1.0f || g1 != 1.0f)
            {
                const float gs = (g1 - g0) / (float)m;
                for (int i = 0; i < m; ++i) { const float g = g0 + gs * (float)(i + 1); wl[i] *= g; wr[i] *= g; }
            }
            bowGain_ = g1;
        }

        // history: input (+ feedback of the cloud) unless frozen
        if (!b.freeze)
        {
            const float fb = clampv(b.feedback, 0.0f, 0.95f);
            for (int i = 0; i < m; ++i)
            {
                const float fl = fbDc_.tick(0, softClip(wl[i] * fb));
                const float fr = fbDc_.tick(1, softClip(wr[i] * fb));
                ringL_[w_] = clampv(dryL[i] + fl, -4.0f, 4.0f);
                ringR_[w_] = clampv(dryR[i] + fr, -4.0f, 4.0f);
                w_ = (w_ + 1u) & mask_;
            }
            filled_ = std::min(filled_ + (float)m, histLen_);
        }

        // after the cloud
        post_.filter.set(b.ftype, b.cutoff, b.reso);
        post_.process(wl, wr, m, b.fx);

        // duck: follow the input level
        const float att = 1.0f - std::exp(-1.0f / (0.005f * sr_)), relc = 1.0f - std::exp(-1.0f / (0.25f * sr_));
        const float wetA = std::sin(0.5f * kPi * b.mix), dryA = b.killDry ? 0.0f : std::cos(0.5f * kPi * b.mix);
        const float lg = b.level, ls = (lg - levelSm_) / (float)m;
        for (int i = 0; i < m; ++i)
        {
            const float x = std::fmax(std::fabs(dryL[i]), std::fabs(dryR[i]));
            envFollow_ += (x - envFollow_) * (x > envFollow_ ? att : relc);
            const float duckG = 1.0f - b.duck * clampv(envFollow_ * 3.0f, 0.0f, 1.0f);
            levelSm_ += ls;
            const float l = (dryL[i] * dryA + wl[i] * wetA * duckG) * levelSm_;
            const float r = (dryR[i] * dryA + wr[i] * wetA * duckG) * levelSm_;
            outL[i] = softClip(dc_.tick(0, l));
            outR[i] = softClip(dc_.tick(1, r));
        }
        levelSm_ = lg;
    }

    float sr_ = 44100.0f;
    gc::Twin<float> ringL_, ringR_;      // two copies: a preset pick swaps them, it wipes nothing
    uint32_t mask_ = 0, w_ = 0;
    float histLen_ = 0.0f, filled_ = 0.0f;
    float nextOnset_ = 0.0f, scanOff_ = 0.0f, envFollow_ = 0.0f, levelSm_ = 0.8f;
    float fbL_ = 0.0f, fbR_ = 0.0f;
    BlockParams bp_{};
    Rng rng_;
    GrainPool pool_;
    Window win_;
    PostFX post_;
    DCBlock dc_, fbDc_;
    TouchMotion motion_;
    float posNow_ = 0.08f, share2_ = 0.0f, pos2_ = 0.5f, bowGain_ = 1.0f;
};

GC_PLUGIN_ENTRY(MurmurFX)
