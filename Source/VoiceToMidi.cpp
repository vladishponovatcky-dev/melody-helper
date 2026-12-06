#include "VoiceToMidi.h"
#include "Analyzer.h"
#include <cmath>
#include <algorithm>

namespace VoiceToMidi
{
namespace
{
struct Frame { double t; float midi; float rms; bool voiced; };

float yinPitch (const float* x, int n, double sr, float fmin, float fmax, float& conf)
{
    conf = 0.0f;
    const int tauMax = std::min ((int) (sr / fmin), n / 2);
    const int tauMin = std::max (2, (int) (sr / fmax));
    if (tauMax <= tauMin + 2) return 0.0f;
    const int W = n - tauMax;
    std::vector<float> d ((size_t) tauMax + 2, 0.0f), c ((size_t) tauMax + 2, 1.0f);
    for (int tau = 1; tau <= tauMax; ++tau)
    {
        double s = 0.0;
        for (int j = 0; j < W; ++j) { const float v = x[j] - x[j + tau]; s += (double) v * v; }
        d[(size_t) tau] = (float) s;
    }
    double run = 0.0;
    for (int tau = 1; tau <= tauMax; ++tau)
    {
        run += d[(size_t) tau];
        c[(size_t) tau] = run > 1e-12 ? (float) (d[(size_t) tau] * tau / run) : 1.0f;
    }
    int best = -1;
    for (int tau = tauMin; tau <= tauMax; ++tau)
        if (c[(size_t) tau] < 0.15f)
        {
            while (tau + 1 <= tauMax && c[(size_t) tau + 1] < c[(size_t) tau]) ++tau;
            best = tau;
            break;
        }
    if (best < 0)
    {
        best = tauMin;
        for (int tau = tauMin; tau <= tauMax; ++tau)
            if (c[(size_t) tau] < c[(size_t) best]) best = tau;
    }
    float t = (float) best;
    if (best > 1 && best < tauMax)
    {
        const float a = c[(size_t) best - 1], b = c[(size_t) best], e = c[(size_t) best + 1];
        const float den = a - 2.0f * b + e;
        if (std::abs (den) > 1e-9f) t += std::clamp (0.5f * (a - e) / den, -1.0f, 1.0f);
    }
    conf = 1.0f - std::clamp (c[(size_t) best], 0.0f, 1.0f);
    return t > 0.0f ? (float) (sr / t) : 0.0f;
}

float median (std::vector<float> v)
{
    if (v.empty()) return 0.0f;
    std::nth_element (v.begin(), v.begin() + (long) v.size() / 2, v.end());
    return v[v.size() / 2];
}

bool inScale (int pitch, int root, bool minor)
{
    static const bool maj[12] = { 1,0,1,0,1,1,0,1,0,1,0,1 };
    static const bool mnr[12] = { 1,0,1,1,0,1,0,1,1,0,1,0 };
    const int pc = ((pitch - root) % 12 + 12) % 12;
    return minor ? mnr[pc] : maj[pc];
}
}

float pitchOf (const float* x, int n, double sr, float fmin, float fmax, float* confidence)
{
    float conf = 0.0f;
    const float hz = yinPitch (x, n, sr, fmin, fmax, conf);
    if (confidence) *confidence = conf;
    return conf > 0.75f ? hz : 0.0f;
}

Result transcribe (const float* x, int n, double sr, const std::function<double (double)>& secToPpq, const Settings& s)
{
    Result res;
    if (x == nullptr || n <= 0 || sr <= 0) return res;
    const int hop = std::max (1, (int) (sr * 0.01));     // 10 мс
    const int win = std::max (64, (int) (sr * 0.045));   // 45 мс

    // ---- кадры: громкость и высота ----
    std::vector<Frame> fr;
    float peak = 0.0f;
    for (int st = 0; st + win <= n; st += hop)
    {
        double e = 0.0;
        for (int i = 0; i < win; ++i) e += (double) x[st + i] * x[st + i];
        const float rms = (float) std::sqrt (e / win);
        peak = std::max (peak, rms);
        fr.push_back ({ (st + win * 0.5) / sr, 0.0f, rms, false });
    }
    res.frames = (int) fr.size();
    if (fr.empty() || peak < 1e-4f) return res;
    const float gate = std::max (peak * 0.08f, 0.003f);   // ~ -22 дБ от пика
    for (size_t i = 0; i < fr.size(); ++i)
    {
        if (fr[i].rms < gate) continue;
        float conf = 0.0f;
        const float hz = yinPitch (x + (long) i * hop, win, sr, s.fminHz, s.fmaxHz, conf);
        if (hz > 0.0f && conf > 0.72f)
        {
            fr[i].midi = 69.0f + 12.0f * std::log2 (hz / 440.0f);
            fr[i].voiced = true;
            ++res.framesVoiced;
        }
    }
    // ---- октавные ошибки и сглаживание (медиана 5 кадров) ----
    {
        std::vector<float> all;
        for (auto& f : fr) if (f.voiced) all.push_back (f.midi);
        const float centre = median (all);
        for (auto& f : fr)
            if (f.voiced)
            {
                while (f.midi > centre + 9.0f) f.midi -= 12.0f;
                while (f.midi < centre - 9.0f) f.midi += 12.0f;
            }
        std::vector<float> sm (fr.size(), 0.0f);
        for (size_t i = 0; i < fr.size(); ++i)
        {
            if (! fr[i].voiced) continue;
            std::vector<float> w;
            for (int k = -2; k <= 2; ++k)
            {
                const long j = (long) i + k;
                if (j >= 0 && j < (long) fr.size() && fr[(size_t) j].voiced) w.push_back (fr[(size_t) j].midi);
            }
            sm[i] = median (w);
        }
        for (size_t i = 0; i < fr.size(); ++i) if (fr[i].voiced) fr[i].midi = sm[i];
    }

    // ---- разбиение на ноты ----
    struct Seg { size_t a, b; std::vector<float> m; float rmsMax = 0; };
    std::vector<Seg> segs;
    Seg cur; bool open = false; int gapCount = 0; int jumpCount = 0; size_t jumpStart = 0;
    float rmsMin = 1e9f;
    auto closeSeg = [&] (size_t endFrame)
    {
        if (open && endFrame > cur.a) { cur.b = endFrame; segs.push_back (cur); }
        open = false; cur = Seg(); jumpCount = 0; rmsMin = 1e9f;
    };
    for (size_t i = 0; i < fr.size(); ++i)
    {
        const auto& f = fr[i];
        if (! f.voiced)
        {
            if (open && ++gapCount >= 3) closeSeg (i - (size_t) gapCount + 1);
            continue;
        }
        gapCount = 0;
        if (! open) { cur = Seg(); cur.a = i; open = true; cur.m.push_back (f.midi); cur.rmsMax = f.rms; rmsMin = 1e9f; continue; }
        const float ref = median (cur.m);
        // смена высоты: держится > 40 мс
        if (std::abs (f.midi - ref) > 0.75f)
        {
            if (jumpCount == 0) jumpStart = i;
            if (++jumpCount >= 4)
            {
                closeSeg (jumpStart);
                cur.a = jumpStart; open = true;
                for (size_t k = jumpStart; k <= i; ++k) if (fr[k].voiced) cur.m.push_back (fr[k].midi);
                cur.rmsMax = f.rms;
                continue;
            }
        }
        else jumpCount = 0;
        // повтор той же ноты: провал громкости и новый подъём
        rmsMin = std::min (rmsMin, f.rms);
        if (rmsMin < cur.rmsMax * 0.35f && f.rms > rmsMin * 2.5f && f.rms > cur.rmsMax * 0.6f && i - cur.a > 8)
        {
            closeSeg (i);
            cur.a = i; open = true; cur.m.push_back (f.midi); cur.rmsMax = f.rms;
            continue;
        }
        if (jumpCount == 0) cur.m.push_back (f.midi);
        cur.rmsMax = std::max (cur.rmsMax, f.rms);
    }
    closeSeg (fr.size());

    // ---- ноты (ещё в секундах), отбрасываем короткие ----
    struct Raw { double t0, t1; float midi; float vel; };
    std::vector<Raw> raw;
    const double frameSec = hop / sr;
    for (auto& sg : segs)
    {
        const double t0 = fr[sg.a].t - frameSec * 0.5, t1 = fr[sg.b - 1].t + frameSec * 0.5;
        if (t1 - t0 < s.minNoteSec || sg.m.empty()) continue;
        raw.push_back ({ t0, t1, median (sg.m), std::clamp (0.45f + 0.55f * sg.rmsMax / peak, 0.3f, 1.0f) });
    }
    if (raw.empty()) return res;

    // ---- тональность ----
    NoteList prelim;
    for (auto& r : raw) prelim.push_back ({ (int) std::lround (r.midi), r.t0 * 2.0, (r.t1 - r.t0) * 2.0, r.vel });
    int root = 0; bool minor = false;
    if (s.keyChoice > 0) { root = (s.keyChoice - 1) % 12; minor = s.keyChoice > 12; res.keyFound = true; }
    else
    {
        const auto a = Analyzer::analyse (prelim, 4.0);
        if (a.valid) { root = a.keyRoot; minor = a.minor; res.keyFound = true; }
    }
    res.keyRoot = root; res.minor = minor;

    // ---- высота: округление и подтягивание к ладу ----
    for (auto& r : raw)
    {
        int p = (int) std::lround (r.midi);
        if (s.snapToScale && res.keyFound && ! inScale (p, root, minor))
        {
            const int down = p - 1, up = p + 1;   // соседи в ладу всегда на полутон рядом
            const bool dIn = inScale (down, root, minor), uIn = inScale (up, root, minor);
            if (dIn && uIn) p = (r.midi < (float) p) ? down : up;
            else p = dIn ? down : up;
        }
        MNote nn;
        nn.pitch = std::clamp (p, 0, 127);
        nn.start = secToPpq (r.t0);
        const double end = secToPpq (r.t1);
        nn.length = std::max (0.05, end - nn.start);
        nn.velocity = r.vel;
        res.notes.push_back (nn);
    }

    // ---- выравнивание по сетке ----
    if (s.grid > 0.0)
    {
        const double g = s.grid, k = std::clamp (s.strength, 0.0, 1.0);
        for (auto& nt : res.notes)
        {
            const double end = nt.start + nt.length;
            const double qs = std::round (nt.start / g) * g;
            double qe = std::round (end / g) * g;
            if (qe <= qs) qe = qs + g;
            nt.start = nt.start + (qs - nt.start) * k;
            const double e2 = end + (qe - end) * k;
            nt.length = std::max (g * 0.5 * k + 0.05 * (1.0 - k), e2 - nt.start);
        }
        std::sort (res.notes.begin(), res.notes.end(), [] (const MNote& a, const MNote& b) { return a.start < b.start; });
        // две ноты на одной позиции сетки — оставляем более длинную
        NoteList merged;
        for (auto& nt : res.notes)
        {
            if (! merged.empty() && std::abs (merged.back().start - nt.start) < 1e-6)
            {
                if (nt.length > merged.back().length) merged.back() = nt;
                continue;
            }
            merged.push_back (nt);
        }
        res.notes = merged;
    }
    // без наложений: конец ноты не заходит на следующую; маленькую щель (меньше шага сетки) закрываем — легато
    const double fillGap = s.grid > 0.0 ? s.grid * 1.01 * std::clamp (s.strength, 0.0, 1.0) : 0.0;
    for (size_t i = 0; i + 1 < res.notes.size(); ++i)
    {
        auto& a = res.notes[i];
        const auto& b = res.notes[i + 1];
        if (a.start + a.length > b.start) a.length = std::max (0.05, b.start - a.start);
        else if (b.start - (a.start + a.length) <= fillGap) a.length = b.start - a.start;
    }
    return res;
}
}
