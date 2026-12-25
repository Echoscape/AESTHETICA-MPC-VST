// Aesthetica - 16 one-knob creative effects for MPC standalone. By ECHOSCAPE.
// SPDX-License-Identifier: MIT
//
// Pick an effect, turn up the Mix. Link mode chains any effects whose own amount is above zero.
// Effects: Mallsoft, Bad Signal, Dream, Cassette, VHS, Chopped, Degrade, Underwater, Radio,
//          Wide Space, Octaver, Glitch, Phaser, Jet Flange, Warped Vinyl, Reverser.
#include "FxGrid.h"

using namespace fx;

namespace {
const char* const kNames[16] = { "Mallsoft", "Bad Signal", "Dream", "Cassette", "VHS", "Chopped", "Degrade", "Underwater",
                                 "Radio", "Wide Space", "Octaver", "Glitch", "Phaser", "Jet Flange", "Warped Vinyl", "Reverser" };
enum { kMallsoft, kBadSignal, kDream, kCassette, kVhs, kChopped, kDegrade, kUnderwater,
       kRadio, kWide, kOctaver, kGlitch, kPhaser, kJet, kVinyl, kReverser };
// 16-step gate pattern for "Chopped" (1 = open)
const int kChop[16] = { 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1 };

struct ModDelay   // stereo delay line with a fractional, modulated read
{
    Delay l, r;
    void prepare(int n) { l.prepare(n); r.prepare(n); }
    void reset() { l.reset(); r.reset(); }
};
} // namespace

class Aesthetica : public FxGrid
{
public:
    static mpc::PluginInfo info()
    {
        mpc::PluginInfo i; i.name = "Aesthetica"; i.vendor = "ECHOSCAPE";
        i.uniqueId = MPC_FOURCC('E', 'h', 'u', 'G'); i.version = 1000; i.isInstrument = false;
        i.numInputs = 2; i.numOutputs = 2; i.tailSamples = (int)(kSR * 6);
        return i;
    }
    Aesthetica() : FxGrid(info(), kNames) {}

protected:
    void fxPrepare() override
    {
        mallShift_.prepare(60.0f); mallVerb_.prepare(2.0f);
        dreamVerb_.prepare(2.2f); dreamShift_.prepare(70.0f); dreamChorus_.prepare(2048);
        cass_.prepare(1024); vhs_.prepare(4096); under_.prepare(2048); wide_.prepare(2048); wideVerb_.prepare(1.0f);
        octDown_.prepare(70.0f); octUp_.prepare(40.0f);
        glitch_.prepare((int)(kSR * 3)); jet_.prepare(1024); vinyl_.prepare(2048);
        rev_.prepare((int)(kSR * 2.2f));
        for (int k = 0; k < 16; ++k) fxReset(k);
    }

    void fxReset(int k) override
    {
        switch (k)
        {
        case kMallsoft: mallShift_.reset(); mallVerb_.reset(); mallLp_.reset(); break;
        case kBadSignal: badBp_.reset(); badHp_.reset(); badGate_ = 1.0f; badStep_ = -1; break;
        case kDream: dreamVerb_.reset(); dreamShift_.reset(); dreamChorus_.reset(); dreamFbL_ = dreamFbR_ = 0.0f; break;
        case kCassette: cass_.reset(); cassLp_.reset(); break;
        case kVhs: vhs_.reset(); vhsLp_.reset(); break;
        case kChopped: chopG_ = 1.0f; break;
        case kDegrade: dec_.reset(); break;
        case kUnderwater: under_.reset(); underF_.reset(); break;
        case kRadio: radioHp_.reset(); radioLp_.reset(); break;
        case kWide: wide_.reset(); wideVerb_.reset(); break;
        case kOctaver: octDown_.reset(); octUp_.reset(); octLp_.reset(); break;
        case kGlitch: glitch_.reset(); glStep_ = -1; glMode_ = 0; glFade_ = 1.0f; break;
        case kPhaser: for (auto& s : phL_) s = 0.0f; for (auto& s : phR_) s = 0.0f; phFbL_ = phFbR_ = 0.0f; break;
        case kJet: jet_.reset(); jetFbL_ = jetFbR_ = 0.0f; break;
        case kVinyl: vinyl_.reset(); vinylLp_.reset(); break;
        case kReverser: rev_.reset(); break;
        }
        if (k == 0) { rng_.seed(12345); }
    }

    float fxTail(int k) override
    {
        switch (k) { case kMallsoft: return 4.0f; case kDream: return 12.0f; case kWide: return 1.5f;
                     case kOctaver: case kGlitch: case kReverser: return 0.1f; default: return 0.05f; }
    }

    void fxRun(int k, float* L, float* R, const float* a, int n) override
    {
        switch (k)
        {
        case kMallsoft:
        {
            mallLp_.l.lowPass(3200.0f, 0.6f); mallLp_.copy();
            mallVerb_.setSize(1.6f); mallVerb_.set(0.78f, 0.55f, 0.9f, 30.0f);
            for (int i = 0; i < n; ++i)
            {
                const float x = L[i], y = R[i];
                float sl, sr; mallShift_.run(x * a[i], y * a[i], 0.8409f, sl, sr);   // -3 semitones
                mallLp_.run(sl, sr);
                float vl, vr; mallVerb_.run(sl, sr, vl, vr);
                L[i] = x * (1.0f - a[i]) + sl * 0.95f + vl * 0.55f;
                R[i] = y * (1.0f - a[i]) + sr * 0.95f + vr * 0.55f;
            }
            break;
        }
        case kBadSignal:
        {
            badBp_.l.bandPass(1400.0f, 0.9f); badBp_.copy();
            badHp_.l.highPass(450.0f); badHp_.copy();
            for (int i = 0; i < n; ++i)
            {
                const long step = (long)std::floor(beatAt(i) * 4.0);   // 1/16 notes
                if (step != badStep_) { badStep_ = step; badOpen_ = rng_.uni() > 0.28f; badCrackle_ = rng_.uni() < 0.35f; }
                badGate_ += ((badOpen_ ? 1.0f : 0.0f) - badGate_) * 0.02f;
                float l = L[i], r = R[i];
                float bl = l, br = r; badBp_.run(bl, br); badHp_.run(bl, br);
                bl = hardClip(bl * 4.0f, 0.6f); br = hardClip(br * 4.0f, 0.6f);
                float cr = 0.0f; if (badCrackle_ && rng_.uni() < 0.003f) cr = rng_.bi() * 0.25f;
                const float m = 0.5f * (bl + br) * badGate_ + cr;
                L[i] = lerp(l, m * 1.7f, a[i]); R[i] = lerp(r, m * 1.7f, a[i]);
            }
            break;
        }
        case kDream:
        {
            dreamVerb_.setSize(2.0f); dreamVerb_.set(0.85f, 0.35f, 1.0f, 40.0f);
            for (int i = 0; i < n; ++i)
            {
                const float x = L[i], y = R[i];
                // chorus
                dreamPh_ += 0.4f / kSR; if (dreamPh_ >= 1.0f) dreamPh_ -= 1.0f;
                dreamChorus_.l.push(x); dreamChorus_.r.push(y);
                const float cl = dreamChorus_.l.tap(400.0f + 150.0f * fastSin01(dreamPh_));
                const float cr = dreamChorus_.r.tap(400.0f + 150.0f * fastSin01(dreamPh_ + 0.5f));
                // shimmer: an octave-up copy of the tail is fed back into the reverb
                float sl, sr; dreamShift_.run(dreamFbL_, dreamFbR_, 2.0f, sl, sr);
                float vl, vr; dreamVerb_.run((cl + x) * 0.5f * a[i] + sl * 0.018f, (cr + y) * 0.5f * a[i] + sr * 0.018f, vl, vr);
                dreamFbL_ = vl; dreamFbR_ = vr;
                L[i] = x * (1.0f - 0.35f * a[i]) + (cl - x) * 0.4f * a[i] + vl * 1.4f;
                R[i] = y * (1.0f - 0.35f * a[i]) + (cr - y) * 0.4f * a[i] + vr * 1.4f;
            }
            break;
        }
        case kCassette:
        case kVhs:
        {
            ModDelay& d = k == kCassette ? cass_ : vhs_;
            StereoBiquad& lp = k == kCassette ? cassLp_ : vhsLp_;
            const bool vhs = k == kVhs;
            lp.l.lowPass(vhs ? 4800.0f : 9500.0f, 0.65f); lp.copy();
            float& ph1 = vhs ? vhsWow_ : cassWow_; float& ph2 = vhs ? vhsFl_ : cassFl_;
            const float wowHz = vhs ? 0.33f : 0.55f, wowD = vhs ? 26.0f : 7.0f, flHz = vhs ? 5.5f : 7.8f, flD = vhs ? 2.0f : 0.9f;
            const float drive = vhs ? 1.9f : 1.6f, norm = 0.72f / fastTanh(drive);
            for (int i = 0; i < n; ++i)
            {
                ph1 += wowHz / kSR; if (ph1 >= 1.0f) ph1 -= 1.0f;
                ph2 += flHz / kSR; if (ph2 >= 1.0f) ph2 -= 1.0f;
                const float x = L[i], y = R[i];
                d.l.push(x); d.r.push(y);
                const float base = wowD + flD + 4.0f;
                const float m = wowD * fastSin01(ph1) + flD * fastSin01(ph2);
                const float m2 = vhs ? wowD * fastSin01(ph1 + 0.31f) + flD * fastSin01(ph2 + 0.5f) : m;
                float wl = d.l.tap(base + m), wr = d.r.tap(base + m2);
                wl = fastTanh(wl * drive) * norm; wr = fastTanh(wr * drive) * norm;
                lp.run(wl, wr);
                const float hiss = rng_.bi() * (vhs ? 0.006f : 0.0025f);
                if (vhs) { const float mid = 0.5f * (wl + wr), side = 0.5f * (wl - wr) * 0.6f; wl = mid + side; wr = mid - side; }
                L[i] = lerp(x, wl + hiss, a[i]); R[i] = lerp(y, wr + hiss, a[i]);
            }
            break;
        }
        case kChopped:
        {
            for (int i = 0; i < n; ++i)
            {
                const double b = beatAt(i) * 4.0;
                const int step = ((int)std::floor(b)) & 15;
                const float frac = (float)(b - std::floor(b));
                const float want = (kChop[step] && frac < 0.82f) ? 1.0f : 0.0f;
                chopG_ += (want - chopG_) * 0.06f;
                L[i] = lerp(L[i], L[i] * chopG_, a[i]); R[i] = lerp(R[i], R[i] * chopG_, a[i]);
            }
            break;
        }
        case kDegrade:
        {
            for (int i = 0; i < n; ++i)
            {
                const float s = a[i];
                const float levels = fastExp2(11.0f - 8.0f * s) ;
                const float hold = 1.0f + 14.0f * s * s;
                float l = L[i], r = R[i];
                float cl = quantize(l, levels), cr = quantize(r, levels);
                dec_.run(cl, cr, hold);
                const float m = std::min(1.0f, s * 2.5f);
                L[i] = lerp(l, cl, m); R[i] = lerp(r, cr, m);
            }
            break;
        }
        case kUnderwater:
        {
            for (int i = 0; i < n; ++i)
            {
                if ((i & 15) == 0)
                {
                    underPh_ += 16.0f * 0.21f / kSR; if (underPh_ >= 1.0f) underPh_ -= 1.0f;
                    const float fc = 520.0f * fastExp2(0.8f * fastSin01(underPh_));
                    underF_.set(fc, 1.3f);
                }
                const float x = L[i], y = R[i];
                under_.l.push(x); under_.r.push(y);
                const float wob = 180.0f + 60.0f * fastSin01(underPh_ * 3.0f);
                float wl = under_.l.tap(wob), wr = under_.r.tap(wob + 37.0f);
                underF_.l.run(wl); underF_.r.run(wr);
                wl = underF_.l.lp * 1.25f; wr = underF_.r.lp * 1.25f;
                L[i] = lerp(x, wl, a[i]); R[i] = lerp(y, wr, a[i]);
            }
            break;
        }
        case kRadio:
        {
            radioHp_.l.highPass(520.0f, 0.9f); radioHp_.copy(); radioLp_.l.lowPass(3300.0f, 1.1f); radioLp_.copy();
            for (int i = 0; i < n; ++i)
            {
                const float x = L[i], y = R[i];
                float m = 0.5f * (x + y);
                m = radioHp_.l.run(m); m = radioLp_.l.run(m);
                m = fastTanh(m * 3.0f) * 0.95f + rng_.bi() * 0.003f;
                L[i] = lerp(x, m, a[i]); R[i] = lerp(y, m, a[i]);
            }
            break;
        }
        case kWide:
        {
            wideVerb_.setSize(0.55f); wideVerb_.set(0.35f, 0.4f, 1.0f, 8.0f);
            for (int i = 0; i < n; ++i)
            {
                const float x = L[i], y = R[i];
                wide_.l.push(x); wide_.r.push(y);
                const float dl = wide_.l.tap(1.0f), dr = wide_.r.tap(530.0f);   // 12 ms Haas on the right
                float mid = 0.5f * (dl + dr), side = 0.5f * (dl - dr) * 1.6f;
                float vl, vr; wideVerb_.run(x * a[i], y * a[i], vl, vr);
                L[i] = lerp(x, mid + side, a[i]) + vl * 0.22f;
                R[i] = lerp(y, mid - side, a[i]) + vr * 0.22f;
            }
            break;
        }
        case kOctaver:
        {
            octLp_.l.lowPass(2500.0f); octLp_.copy();
            for (int i = 0; i < n; ++i)
            {
                const float x = L[i], y = R[i];
                float dl, dr, ul, ur;
                octDown_.run(x, y, 0.5f, dl, dr); octUp_.run(x, y, 2.0f, ul, ur);
                octLp_.run(dl, dr);
                const float wl = (x + dl * 0.9f + ul * 0.35f) * 0.72f, wr = (y + dr * 0.9f + ur * 0.35f) * 0.72f;
                L[i] = lerp(x, wl, a[i]); R[i] = lerp(y, wr, a[i]);
            }
            break;
        }
        case kGlitch:
        {
            for (int i = 0; i < n; ++i)
            {
                const float x = L[i], y = R[i];
                glitch_.l.push(x); glitch_.r.push(y);
                ++glCount_;
                const long step = (long)std::floor(beatAt(i) * 4.0);
                if (step != glStep_)
                {
                    glStep_ = step; glPos_ = 0;
                    const float u = rng_.uni();
                    glMode_ = u < 0.45f ? 0 : (u < 0.70f ? 1 : (u < 0.85f ? 2 : 3));   // pass, stutter 1/32, stutter 1/64, reverse
                    glSlice_ = glMode_ == 1 ? spb_ * 0.125f : (glMode_ == 2 ? spb_ * 0.0625f : spb_ * 0.25f);
                }
                float wl = x, wr = y;
                if (glMode_ != 0)
                {
                    const float sl = std::max(64.0f, glSlice_);
                    const float inSlice = std::fmod((float)glPos_, sl);
                    float back;   // samples behind "now"
                    if (glMode_ == 3) back = 2.0f * (float)glPos_ + 1.0f;       // reverse: read backwards from the step start
                    else back = (float)glPos_ - inSlice + 1.0f;                // repeat the first slice of the step
                    back = std::min(back, (float)(glitch_.l.size() - 8));
                    wl = glitch_.l.tap(back); wr = glitch_.r.tap(back);
                    const float e = std::min(1.0f, std::min(inSlice, sl - inSlice) / 88.0f);
                    if (glMode_ != 3) { wl *= e; wr *= e; }
                }
                ++glPos_;
                L[i] = lerp(x, wl, a[i]); R[i] = lerp(y, wr, a[i]);
            }
            break;
        }
        case kPhaser:
        {
            for (int i = 0; i < n; ++i)
            {
                if ((i & 7) == 0)
                {
                    const float p = phaseOf(beatAt(i), 8.0);   // 2-bar sweep
                    const float f = 250.0f * fastExp2(3.6f * (0.5f + 0.5f * fastSin01(p)));
                    const float t = std::tan(kPi * f / kSR);
                    phA_ = (t - 1.0f) / (t + 1.0f);
                }
                const float x = L[i], y = R[i];
                float sl = x + phFbL_ * 0.55f, sr = y + phFbR_ * 0.55f;
                for (int s = 0; s < 6; ++s)
                {
                    const float ol = phA_ * sl + phL_[s]; phL_[s] = flushDenormal(sl - phA_ * ol); sl = ol;
                    const float or_ = phA_ * sr + phR_[s]; phR_[s] = flushDenormal(sr - phA_ * or_); sr = or_;
                }
                phFbL_ = sl; phFbR_ = sr;
                const float wl = (x + sl) * 0.62f, wr = (y + sr) * 0.62f;
                L[i] = lerp(x, wl, a[i]); R[i] = lerp(y, wr, a[i]);
            }
            break;
        }
        case kJet:
        {
            for (int i = 0; i < n; ++i)
            {
                const float p = phaseOf(beatAt(i), 16.0);   // 4-bar sweep
                const float d = 25.0f + 230.0f * (0.5f + 0.5f * fastSin01(p));
                const float x = L[i], y = R[i];
                jet_.l.push(x + jetFbL_ * 0.7f); jet_.r.push(y + jetFbR_ * 0.7f);
                const float dl = jet_.l.tap(d), dr = jet_.r.tap(d * 1.03f + 3.0f);
                jetFbL_ = dl; jetFbR_ = dr;
                L[i] = lerp(x, (x + dl) * 0.55f, a[i]); R[i] = lerp(y, (y + dr) * 0.55f, a[i]);
            }
            break;
        }
        case kVinyl:
        {
            vinylLp_.l.lowPass(6500.0f, 0.7f); vinylLp_.copy();
            for (int i = 0; i < n; ++i)
            {
                vinylPh_ += 0.55f / kSR; if (vinylPh_ >= 1.0f) vinylPh_ -= 1.0f;    // one wobble per record turn (33 rpm)
                const float x = L[i], y = R[i];
                vinyl_.l.push(x); vinyl_.r.push(y);
                const float d = 70.0f + 45.0f * fastSin01(vinylPh_) + 12.0f * fastSin01(vinylPh_ * 3.0f + 0.2f);
                float wl = vinyl_.l.tap(d), wr = vinyl_.r.tap(d);
                vinylLp_.run(wl, wr);
                wl = fastTanh(wl * 1.4f) * 0.85f; wr = fastTanh(wr * 1.4f) * 0.85f;
                float c = 0.0f; if (rng_.uni() < 0.0009f) c = rng_.bi() * 0.35f;
                L[i] = lerp(x, wl + c, a[i]); R[i] = lerp(y, wr + c, a[i]);
            }
            break;
        }
        case kReverser:
        {
            rev_.setLen((int)spb_);
            for (int i = 0; i < n; ++i)
            {
                float wl, wr; rev_.run(L[i], R[i], wl, wr);
                L[i] = lerp(L[i], wl, a[i]); R[i] = lerp(R[i], wr, a[i]);
            }
            break;
        }
        }
    }

private:
    Rng rng_;
    PitchShifter mallShift_; Reverb mallVerb_; StereoBiquad mallLp_;
    StereoBiquad badBp_, badHp_; float badGate_ = 1.0f; long badStep_ = -1; bool badOpen_ = true, badCrackle_ = false;
    Reverb dreamVerb_; PitchShifter dreamShift_; ModDelay dreamChorus_; float dreamFbL_ = 0, dreamFbR_ = 0, dreamPh_ = 0;
    ModDelay cass_, vhs_; StereoBiquad cassLp_, vhsLp_; float cassWow_ = 0, cassFl_ = 0, vhsWow_ = 0, vhsFl_ = 0;
    float chopG_ = 1.0f;
    Decimator dec_;
    ModDelay under_; StereoSvf underF_; float underPh_ = 0;
    StereoBiquad radioHp_, radioLp_;
    ModDelay wide_; Reverb wideVerb_;
    PitchShifter octDown_, octUp_; StereoBiquad octLp_;
    ModDelay glitch_; long glStep_ = -1, glPos_ = 0, glCount_ = 0; int glMode_ = 0; float glSlice_ = 1000.0f, glFade_ = 1.0f;
    float phL_[6] = {}, phR_[6] = {}, phFbL_ = 0, phFbR_ = 0, phA_ = 0;
    ModDelay jet_; float jetFbL_ = 0, jetFbR_ = 0;
    ModDelay vinyl_; StereoBiquad vinylLp_; float vinylPh_ = 0;
    Reverser rev_;
};

MPC_PLUGIN_ENTRY(Aesthetica)
