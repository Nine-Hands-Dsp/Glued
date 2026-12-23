#pragma once
#include <cmath>
#include <algorithm>
#include <vector>
#include <cstddef>
//==============================================================================
//  GLUED (NINE HANDS | DSP) : compresseur de bus a VCA, retroaction
//
//  entree -> anti-continu -+-> VCA principal (reduction + MAKEUP) -> MIX -> PEAK CLIP -> sortie
//                          +--------------------(signal sec)---------^
//  (entree ou EXT) -> coupe-bas 6 dB/oct -> VCA de detection (seuil) -> redresseur / coude (ratio, RANGE)
//        ^-- meme tension de commande <-- condensateurs (ATTACK / RELEASE, RANGE) <--+
//
//  Le caractere vient de la commande (retroaction, coude, plafond de tension, ondulation du detecteur),
//  pas d'une saturation ajoutee : le chemin audio est un gain pur tant que PEAK CLIP est coupe.
//  Code et constantes propres a GLUED. Aucune mesure d'un materiel ni d'un autre plugin.
//==============================================================================
namespace glued
{
constexpr double kPi = 3.14159265358979323846;
inline double dbToLin (double d) noexcept { return std::exp (d * 0.11512925464970229); }

// Le seuil effectif de The Glue est 0,75 dB au-dessus de la valeur affichee (mesure Klone, sinus en crete)
constexpr double kThOffset = 0.63;   // 4:1
inline double kThOffsetR[3] { -9.10, 0.63, 3.69 };   // 2:1, 4:1, 10:1 : sur The Glue, le seuil reel depend du ratio (mesure Klone)
// VCA : harmonique 2 proportionnelle a la reduction (par dB de reduction, pleine echelle)
constexpr double kVcaH2 = 0.00201;
inline double kVcaH2Scale = 0.0;   // 1.2.3 : retiree. Avec les temps recales, la distorsion de The Glue vient toute de l'ondulation du gain (Klone)
inline double kRangeOff = 0.8, kRangeExp = 6.5, kRangeLeak = 0.0;   // Range : plafond reel = valeur affichee - 0,8 dB (mesure Klone sur The Glue)
// 1.2.5 : coude quadratique (rien sous le debut du coude, comme The Glue) ; largeur et decalage de seuil par ratio 2:1 / 4:1 / 10:1 (mesures Klone)
inline bool kKneeQuad = true; inline double kKneeK = 1.025;
inline double kQW[3] { 6.7, 4.25, 2.1 }, kQO[3] { -9.327, 0.5, 3.601 };
// 1.2.6 : courant de charge qui grandit avec le depassement (x (1 + depassement / 30 dB)) : sur un son tenu, attaque lente = moins de reduction, comme The Glue (Klone)
inline double kChargeSat = -30.0, kAttMul = 1.0;
inline double kOutOff = 0.0, kOutExp = 6.0;   // plafond de sortie distinct de la charge : essaye, moins fidele (0 = coupe)

// Constantes de temps internes par cran, recalees sur The Glue (mesure Klone : marche -30 / -6 / -30 dBFS, 63 % du chemin)
constexpr double kAttNom[] { 0.01, 0.1, 0.3, 1, 3, 10, 30 };
inline double kAttRaw[] { 0.40, 0.51, 0.843, 1.8216, 4.2976, 11.709, 38.269 };   // 1.2.6 : recale avec la charge acceleree (Klone : temps ET niveau sur son tenu)
constexpr double kRelNom[] { 0.1, 0.2, 0.4, 0.6, 0.8, 1.2 };
inline double kRelRaw[] { 0.0803, 0.1232, 0.1584, 0.2273, 0.3055, 0.4036 };
inline double kAutoFast = 0.181;
inline double tableMap (double v, const double* nom, const double* raw, int n)
{   if (v <= nom[0]) return raw[0] * v / nom[0]; for (int i = 1; i < n; ++i) if (v <= nom[i]) { const double f = std::log (v / nom[i - 1]) / std::log (nom[i] / nom[i - 1]); return std::exp (std::log (raw[i - 1]) + f * (std::log (raw[i]) - std::log (raw[i - 1]))); }
    return raw[n - 1] * v / nom[n - 1]; }
inline double attackRaw (double ms) { return tableMap (ms, kAttNom, kAttRaw, 7); }
inline double releaseRaw (double s) { return tableMap (s, kRelNom, kRelRaw, 6); }

// Range reel : sur The Glue, la reduction plafonne environ 1 dB sous la valeur affichee (mesure Klone)
inline double rangeEff (double r) { return r >= 2 * kRangeOff ? r - kRangeOff : r * 0.5; }

struct Params
{
    double thresholdDb = -20, rangeDb = 82, makeupDb = 0, attackMs = 10;
    double releaseS = 0.4;                       // valeur gravee ; <= 0 : AUTO
    bool rawTimes = false; double autoFast = 0.09; double thOff = 1e9;   // thOff : decalage de seuil impose (ajustement)   // reglage : constantes brutes (ajustement sur The Glue)
    double ratio = 4, mix = 1, hpHz = 0, link = 1;
    bool in = true, clip = false, ext = false, dcBlock = false;   // dcBlock : anti-continu 2 Hz (DC Block de The Glue, coupe par defaut)
};

// Course du potard MIX : fine aux extremites, plus rapide au centre (position 0..1 -> dosage 0..1)
inline double mixFromKnob (double p) noexcept { return 0.35 * p + 0.65 * p * p * (3.0 - 2.0 * p); }

// PEAK CLIP : droit jusqu'a -2 dBFS, parabole raccordee en pente, plat a -0,5 dBFS
inline double peakClip (double x) noexcept
{
    constexpr double t = 0.79432823472428150, top = 0.94406087628592340, h = top - t;
    const double a = std::abs (x);
    if (a <= t) return x;
    const double d = a - t;
    return std::copysign (d >= 2 * h ? top : t + d - d * d / (4 * h), x);
}

//------------------------------------------------------------------ cellule de commande (un canal)
struct Cell
{
    double c1 = 0, c2 = 0;                       // charge rapide + charge lente (dB de reduction)
    struct K { double k, knee, hA, d1, d2, share2; };

    // plafond progressif de la tension de commande (RANGE) et sa derivee
    static double ceiling (double v, double R, double& dv) noexcept
    {
        if (v <= 0) { dv = 1; return 0; }
        const double q4 = std::pow (v / R, kRangeExp), s = std::pow (1.0 + q4, -1.0 / kRangeExp), d0 = s / (1.0 + q4);
        dv = d0 + kRangeLeak * (1.0 - d0); return v * s + kRangeLeak * (v - v * s);   // fuite : la reduction monte encore un peu au-dela du plafond
    }
    // plafond de la reduction appliquee (sous celui de la charge : la charge continue de monter, d'ou un relachement retarde)
    static double outCap (double c, double Ro, double& dg) noexcept
    {
        if (c <= 0 || Ro > 1.0e3) { dg = 1; return c; }
        const double q = std::pow (c / Ro, kOutExp), s = std::pow (1.0 + q, -1.0 / kOutExp);
        dg = s / (1.0 + q); return c * s;
    }
    // Boucle de retroaction resolue sans retard : c = c0 + hA * (plafond (k * coude (x - c - T)) - c)
    double step (double xDb, double T, double R, const K& n, double Ro = 1.0e9) noexcept
    {
        c1 *= n.d1; c2 *= n.d2;
        const double c0 = c1 + c2;
        double lo = c0, hi = std::max (c0, R), c = c0;      // encadrement : Newton ne peut pas diverger
        for (int i = 0; i < 12; ++i)
        {
            double dg; const double gc = outCap (c, Ro, dg);
            const double u = (xDb - gc - T) / n.knee;
            double sp, sg;
            if (kKneeQuad)
            {   // coude quadratique : rien sous le debut du coude (comme The Glue), droite au-dessus
                if (u <= -0.5) { sp = 0; sg = 0; } else if (u >= 0.5) { sp = u; sg = 1; } else { sp = 0.5 * (u + 0.5) * (u + 0.5); sg = u + 0.5; }
            }
            else if (u > 30) { sp = u; sg = 1; }
            else if (u < -30) { sp = 0; sg = 0; }
            else { const double e = std::exp (u); sp = std::log1p (e); sg = e / (1 + e); }
            double dv; const double tgt = ceiling (n.k * n.knee * sp, R, dv);
            if (i == 0 && tgt <= c0) { double d2; return outCap (c0, Ro, d2); }             // diode bloquee : decharge seule
            const double e = tgt - c, ep = std::max (0.0, e);
            const double w = kChargeSat > 0 ? 1.0 / (1.0 + ep / kChargeSat) : (kChargeSat < 0 ? 1.0 - ep / kChargeSat : 1.0);
            const double dw = kChargeSat > 0 ? w * w : (kChargeSat < 0 ? 1.0 - 2.0 * ep / kChargeSat : 1.0);   // derivee de e * w
            const double f = c - c0 - n.hA * e * w;
            if (f > 0) hi = c; else lo = c;
            double nx = c - f / (1 + n.hA * dw * (1 + dv * n.k * sg * dg));
            if (std::abs (nx - c) < 1.0e-9) break;           // deja a l'equilibre : surtout aucun saut
            if (nx < lo || nx > hi) nx = 0.5 * (lo + hi);
            c = nx;
        }
        const double dc = std::max (0.0, c - c0);
        c1 += dc * (1 - n.share2); c2 += dc * n.share2;
        double dg; return outCap (c1 + c2, Ro, dg);
    }
};

struct Smooth                                    // anti-zip des reglages continus
{
    double y = 0, t = 0;
    void snap (double v) { y = t = v; }
    double next (double a) noexcept { y += a * (t - y); return y; }
};

//------------------------------------------------------------------ moteur (a la frequence surechantillonnee)
struct Engine
{
    double fs = 48000, sm = 0, smK = 0, dcA = 0, mA = 0, mPow = 0, sqA = 0;
    Cell cell[2]; Cell::K n {}; Params p;
    double dx[2] {}, dy[2] {}, hx[2] {}, hy[2] {}, sq[2] {}, hpA = 1;
    Smooth T, R, mk, mix, link, hp, in, clip, lnA;   // lnA : temps d'attaque (log), glisse au lieu de sauter
    double grPeak = 0, outPeak = 0, clipAmount = 0;          // remis a zero par clearMeters()

    void prepare (double rate)
    {
        fs = rate; sm = 1 - std::exp (-1 / (fs * 0.008)); smK = 1 - std::exp (-1 / (fs * 0.025));
        sqA = 1 - std::exp (-2 * kPi * 8.0 / fs); mA = 1 - std::exp (-1 / (fs * 0.06));
        dcA = std::exp (-2 * kPi * 2.0 / fs);
        set (p); reset();
    }
    void reset()
    {
        cell[0] = cell[1] = {}; for (int i = 0; i < 2; ++i) dx[i] = dy[i] = hx[i] = hy[i] = sq[i] = 0;
        for (auto* s : { &T, &R, &mk, &mix, &link, &hp, &in, &clip, &lnA }) s->snap (s->t);
        n.hA = std::exp (lnA.y);
        mPow = 0; clearMeters();
    }
    void clearMeters() { grPeak = outPeak = clipAmount = 0; }
    double grRms() const { return std::sqrt (mPow); }        // aiguille « moyenne » ; grPeak : vraie crete

    void set (const Params& q)
    {
        p = q;
        T.t = p.thresholdDb + (p.thOff < 1e8 ? p.thOff : (kKneeQuad ? kQO : kThOffsetR)[p.ratio < 3 ? 0 : (p.ratio < 7 ? 1 : 2)]); R.t = std::max (0.001, rangeEff (p.rangeDb)); mk.t = p.makeupDb; mix.t = p.mix; link.t = p.link;
        hp.t = p.hpHz; in.t = p.in; clip.t = p.clip;
        n.k = (p.ratio - 1) * kKneeK;   // pente mesuree sur The Glue (Klone)
        { const int ri = p.ratio < 3 ? 0 : (p.ratio < 7 ? 1 : 2); n.knee = kKneeQuad ? kQW[ri] : (p.ratio < 3 ? 1.26 : (p.ratio < 7 ? 0.8 : 0.4)); }   // coude mesure sur The Glue (Klone, dec. 2026)
        // la retroaction accelere l'attaque : constante RC = 4 x la valeur gravee -> 63 % a l'heure en 4:1
        lnA.t = std::log (1000.0 / (fs * (p.rawTimes ? p.attackMs : attackRaw (p.attackMs)) * kAttMul * 4.0));
        if (p.releaseS > 0)
        {
            const double r = p.rawTimes ? p.releaseS : releaseRaw (p.releaseS);
            n.d1 = std::exp (-1 / (fs * r)); n.d2 = n.d1; n.share2 = 0;
        }
        else { n.d1 = std::exp (-1 / (fs * (p.rawTimes ? p.autoFast : kAutoFast))); n.d2 = std::exp (-1 / (fs * 5.0)); n.share2 = 1 / 15.5; }
    }

    void process (double& l, double& r, double eL, double eR) noexcept
    {
        double x[2] { l, r }, s[2], det[2];
        for (int i = 0; i < 2; ++i)                          // anti-continu 2 Hz, commun au sec et au traite
        { const double y = x[i] - dx[i] + dcA * dy[i]; dx[i] = x[i]; dy[i] = y; if (p.dcBlock) x[i] = y; }
        if (std::abs (lnA.t - lnA.y) > 1.0e-5) n.hA = std::exp (lnA.next (sm));
        const double f = hp.next (sm);
        const double g = std::tan (kPi * std::min (f, fs * 0.45) / fs), a = g / (1 + g);
        const double src[2] { p.ext ? eL : x[0], p.ext ? eR : x[1] };
        for (int i = 0; i < 2; ++i)                          // coupe-bas 1er ordre (TPT), exact a toute frequence
        { const double v = (src[i] - hx[i]) * a, lp = v + hx[i]; hx[i] = lp + v; s[i] = f > 0.5 ? src[i] - lp : src[i]; det[i] = std::abs (s[i]); }
        const double m = std::max (det[0], det[1]), lk = link.next (sm), th = T.next (smK), rg = R.next (sm), rd = rg + kRangeOff, ro = kOutOff > 0 ? std::max (0.5 * rd, rd - kOutOff) : 1.0e9;
        const double on = in.next (sm), mx = mix.next (sm), mu = mk.next (smK), cl = clip.next (sm);
        double big = 0;
        for (int i = 0; i < 2; ++i)
        {
            const double xDb = 8.685889638065035 * std::log (det[i] + lk * (m - det[i]) + 1.0e-10);
            const double c = cell[i].step (xDb, th, rg, n, ro);
            big = std::max (big, c);
            const double x2 = x[i] * x[i]; sq[i] += sqA * (x2 - sq[i]);
            const double vca = x[i] + kVcaH2 * kVcaH2Scale * on * c * (x2 - sq[i]);   // VCA : H2 qui grandit avec la reduction
            const double wet = vca * dbToLin (on * (mu - c));   // COMP coupe : 0 dB de reduction et de MAKEUP
            double y = x[i] + mx * (wet - x[i]);
            outPeak = std::max (outPeak, std::abs (y));
            if (cl > 1.0e-4) { const double q = peakClip (y); clipAmount = std::max (clipAmount, std::abs (y - q)); y += cl * (q - y); }
            x[i] = y;
        }
        big *= on; grPeak = std::max (grPeak, big); mPow += mA * (big * big - mPow);
        l = x[0]; r = x[1];
    }
};

//------------------------------------------------------------------ demi-bande FIR a phase lineaire (x2)
struct HalfBand
{
    std::vector<double> h;                       // coefficients impairs, un cote
    int half = 0, pad = 0;                       // half = (N-1)/2 ; pad : retard ajoute pour une latence entiere
    void design (int H, double beta, int multiple)
    {
        half = H; h.clear(); double sum = 0;
        auto I0 = [] (double z) { double s = 1, t = 1; for (int k = 1; k < 60; ++k) { t *= (z / (2 * k)) * (z / (2 * k)); s += t; } return s; };
        for (int k = 1; k <= H; k += 2)
        { const double w = I0 (beta * std::sqrt (1 - (double) k * k / ((H + 1.0) * (H + 1.0)))) / I0 (beta); h.push_back (std::sin (kPi * k / 2) / (kPi * k) * w); sum += 2 * h.back(); }
        for (auto& v : h) v *= 0.5 / sum;
        pad = 0; while ((2 * H + pad) % multiple) ++pad;
    }
    struct Line                                  // ligne a retard doublee (lecture contigue)
    {
        std::vector<double> d; int n = 0, w = 0;
        void init (int N) { n = N; d.assign ((size_t) (2 * N), 0.0); w = 0; }
        void push (double x) noexcept { w = w == 0 ? n - 1 : w - 1; d[(size_t) w] = d[(size_t) (w + n)] = x; }
        const double* at() const noexcept { return &d[(size_t) w]; }
    };
    void up (Line& s, double x, double& a, double& b) const noexcept
    {
        s.push (x); const double* z = s.at(); const int c = (half - 1) / 2; double acc = 0;
        for (size_t i = 0; i < h.size(); ++i) acc += h[i] * (z[c - (int) i] + z[c + 1 + (int) i]);
        a = 2 * acc; b = z[c];                   // half impair : phase paire = FIR, phase impaire = retard pur
    }
    double down (Line& s, double a, double b) const noexcept
    {
        s.push (a); const double* z0 = s.at() + pad; double acc = 0.5 * z0[half];
        for (size_t i = 0; i < h.size(); ++i) acc += h[i] * (z0[half - 1 - 2 * (int) i] + z0[half + 1 + 2 * (int) i]);
        s.push (b); return acc;
    }
};

//------------------------------------------------------------------ traitement par blocs, x1 a x16
struct Processor
{
    Engine eng; int stages = 0, latency = 0; double fs = 48000;
    HalfBand hb[4]; HalfBand::Line u[4][4], d[4][2]; double buf[4][16] {};

    // x2, x4... se rapportent a 44,1 / 48 kHz : un projet a 96 kHz en x2 n'est pas surechantillonne
    static int stagesFor (double rate, int mult)
    { const double base = std::fmod (rate, 44100.0) < 1 ? 44100 : 48000; int s = 0; while (s < 4 && rate * (1 << s) * 1.01 < base * mult) ++s; return mult <= 1 ? 0 : s; }

    void prepare (double rate, int mult)
    {
        fs = rate; stages = stagesFor (rate, mult); latency = 0;
        for (int i = 0; i < stages; ++i)
        {
            i == 0 ? hb[i].design (51, 7.4, 2) : hb[i].design (i == 1 ? 13 : 11, 8.9, 1 << (i + 1));   // 4X : 58 echantillons, comme The Glue
            latency += (2 * hb[i].half + hb[i].pad) >> (i + 1);
            for (auto& l : u[i]) l.init (hb[i].half + 1);
            for (auto& l : d[i]) l.init (2 * hb[i].half + 1 + hb[i].pad);
        }
        eng.prepare (rate * (1 << stages));
    }
    void set (const Params& q) { eng.set (q); }
    void clear()                                 // lignes a zero, sans allocation (bascule de qualite dans le thread audio)
    {
        for (int i = 0; i < stages; ++i)
        { for (auto& l : u[i]) std::fill (l.d.begin(), l.d.end(), 0.0); for (auto& l : d[i]) std::fill (l.d.begin(), l.d.end(), 0.0); }
        eng.reset();
    }
    void sample (double& l, double& r, double eL = 0, double eR = 0) noexcept
    {
        if (stages == 0) { eng.process (l, r, eL, eR); return; }
        const int nc = eng.p.ext ? 4 : 2; const double src[4] { l, r, eL, eR };
        for (int c = 0; c < nc; ++c)
        {
            double t[16]; buf[c][0] = src[c];
            for (int s = 0; s < stages; ++s)
            { const int n = 1 << s; for (int i = 0; i < n; ++i) hb[s].up (u[s][c], buf[c][i], t[2 * i], t[2 * i + 1]); std::copy (t, t + 2 * n, buf[c]); }
        }
        for (int i = 0; i < (1 << stages); ++i) eng.process (buf[0][i], buf[1][i], buf[2][i], buf[3][i]);
        for (int c = 0; c < 2; ++c)
            for (int s = stages - 1; s >= 0; --s)
                for (int i = 0; i < (1 << s); ++i) buf[c][i] = hb[s].down (d[s][c], buf[c][2 * i], buf[c][2 * i + 1]);
        l = buf[0][0]; r = buf[1][0];
    }
};
}
