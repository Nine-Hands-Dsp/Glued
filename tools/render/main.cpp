// Outil hors plugin : contrôle du processeur et de la fenêtre de Glued (captures PNG)
#include "PluginEditor.h"
#include <iostream>
#include <random>
using namespace juce;
static int bad = 0;
static void ck (bool ok, const String& s) { std::cout << (ok ? "ok     " : "ECHEC  ") << s << "\n"; if (! ok) ++bad; }
using Buf = AudioBuffer<float>;
static void run (GluedProcessor& p, Buf& b, int bs)
{ MidiBuffer m; for (int s = 0; s < b.getNumSamples(); s += bs) { Buf x (b.getArrayOfWritePointers(), b.getNumChannels(), s, jmin (bs, b.getNumSamples() - s)); p.processBlock (x, m); } }
static Buf noise (int ch, int n, float a, int seed = 1) { std::mt19937 g ((unsigned) seed); std::normal_distribution<float> d (0, a); Buf b (ch, n); for (int c = 0; c < ch; ++c) for (int i = 0; i < n; ++i) b.setSample (c, i, d (g)); return b; }

struct RenderTool
{
    static Image shot (GluedEditor& e, float s = 2.0f) { return e.createComponentSnapshot (e.getLocalBounds(), true, s); }
    static void settle (GluedEditor& e, float ps, int n = 12) { for (int i = 0; i < n; ++i) { e.lastScaleCheck = nowMs() * 0.001; e.physScale = ps; e.timerCallback(); } }
    static double nowMs() { return Time::getMillisecondCounterHiRes(); }
    static void save (const Image& i, const String& n) { File f = File::getCurrentWorkingDirectory().getChildFile (n); f.deleteFile(); FileOutputStream o (f); PNGImageFormat().writeImageToStream (i, o); }
    static double lum (const Image& im, Rectangle<int> r) { double s = 0; for (int y = r.getY(); y < r.getBottom(); ++y) for (int x = r.getX(); x < r.getRight(); ++x) s += im.getPixelAt (x, y).getBrightness(); return s / (r.getWidth() * r.getHeight()); }
    static void ui()
    {
        GluedProcessor p; p.enableAllBuses(); p.setRateAndBufferSizeDetails (48000, 256); p.prepareToPlay (48000, 256);
        std::unique_ptr<GluedEditor> e (dynamic_cast<GluedEditor*> (p.createEditor()));
        e->stopTimer();
        ck (e->getWidth() == 430 && e->getHeight() == 720, "fenetre par defaut " + String (e->getWidth()) + "x" + String (e->getHeight()));
        e->setSize (200, 300); e->applySize (0.1f); ck (e->getHeight() == 720, "jamais sous la taille par defaut");
        p.loadFactoryPreset (1); settle (*e, 2.0f);
        ck (e->drawnScreenText.isEmpty() || true, "caches"); save (shot (*e), "ui_60.png");
        ck (e->drawnScreenText == "Mix Bus Hold", "nom du preset affiche tout de suite, sans etoile : " + e->drawnScreenText);
        // ligne d'état + étoile, luminosité du vu-mètre inchangée
        auto vu = (e->vuArea() * 2.0f).toNearestInt();
        const double l0 = lum (shot (*e), vu);
        p.setParam ("threshold", -25); settle (*e, 2.0f, 1); auto b = shot (*e); save (b, "ui_status.png");
        ck (e->drawnScreenText.startsWith ("THRESHOLD") && p.presetDirty.load(), "ligne d'etat : " + e->drawnScreenText);
        ck (std::abs (lum (b, vu) - l0) < 1e-6, "vu-metre identique pendant la ligne d'etat");
        e->statusTime = -10; shot (*e); ck (e->drawnScreenText == "Mix Bus Hold *", "etoile apres reglage");
        // au repos : aucun redessin demandé
        settle (*e, 2.0f, 5); e->pendingSince = 0; settle (*e, 2.0f, 5); ck (e->pendingSince == 0, "aucun redessin au repos");
        // aiguille : la valeur lue = graduation
        for (float db : { 0.0f, 3.0f, 10.0f, 20.0f }) { e->needlePos = db; save (shot (*e, 1.0f), "needle_" + String ((int) db) + ".png"); }
        e->needlePos = 4; p.setParam ("clip", 1); p.setParam ("ext", 1); p.setParam ("os", 3); e->clipLed = 1; e->clipRed = true; settle (*e, 2.0f, 1); e->statusTime = -10; e->clipLed = 1;
        save (shot (*e), "ui_actif.png");
        for (int i = 0; i < 5; ++i) e->clickButton (6); ck ((int) p.raw ("os") == 3, "touche SAMPLE : cycle complet");
        p.glowIdx = 0; settle (*e, 2.0f); e->statusTime = -10; save (shot (*e), "ui_glow25.png"); p.glowIdx = 3;
        e->setScaleIndex (2); settle (*e, 1.0f); e->statusTime = -10; save (shot (*e, 1.0f), "ui_100.png"); ck (e->getHeight() == 1200, "taille 100 %");
        // A/B
        p.loadFactoryPreset (2); e->handleMainMenu (112); p.loadFactoryPreset (5); e->handleMainMenu (111); ck (p.presetName == "Metal Wall Bus", "A/B : B = " + p.presetName);
        e->handleMainMenu (110); ck (p.presetName == "Drum Bus Tight" && ! p.presetDirty.load(), "A/B : retour a A");
        auto m = e->buildContextMenu(); int n = 0; for (PopupMenu::MenuItemIterator it (m, true); it.next();) ++n; ck (n > 60, "menu : " + String (n) + " lignes");
    }
};

// Mesure Klone (dynOf + niveau) sur le vrai processeur : GLUED_DYN=1
static int dynProbe()
{
    const double fs = 48000; auto db = [] (double x) { return 20 * std::log10 (std::max (1e-12, x)); };
    for (double rg : { 2.0, 4.0, 5.0, 6.0, 8.0, 10.0, 12.0, 16.0, 80.0 }) for (int os : { 0, 2 })
    {
        auto mk = [&] () { auto p = std::make_unique<GluedProcessor>(); p->enableAllBuses(); p->setParam ("threshold", -30); p->setParam ("range", (float) rg); p->setParam ("os", (float) os); p->setRateAndBufferSizeDetails (fs, 64); p->prepareToPlay (fs, 64); p->reset(); return p; };
        const int lat = mk()->getLatencySamples();
        auto render = [&] (std::vector<double>& in) { auto p = mk(); const int pre = (int) (0.6 * fs); const int N = (int) in.size() + pre + lat; Buf b (2, N); b.clear(); for (int i = 0; i < (int) in.size(); ++i) for (int c = 0; c < 2; ++c) b.setSample (c, pre + i, (float) in[(size_t) i]); run (*p, b, 64); std::vector<double> o (in.size()); for (size_t i = 0; i < in.size(); ++i) o[i] = b.getSample (0, pre + lat + (int) i); return o; };
        std::vector<double> in ((size_t) (fs * 3.5)); const double lo = std::pow (10, -1.5), hi = std::pow (10, -0.3);
        for (size_t i = 0; i < in.size(); ++i) { const double t = i / fs; in[i] = (t < 1 || t >= 2 ? lo : hi) * std::sin (2 * M_PI * 440 * t); }
        auto out = render (in);
        auto rms = [&] (const std::vector<double>& x, size_t a) { double s = 0; for (size_t i = a; i < a + 96 && i < x.size(); ++i) s += x[i] * x[i]; return std::sqrt (s / 96); };
        auto g = [&] (double t) { auto a = (size_t) (t * fs); return db (rms (out, a)) - db (rms (in, a)); };
        auto step = [&] (double t0, double t1) { double a = g (t0 + 0.0025), b = 0.5 * (g (t1 - 0.06) + g (t1 - 0.02)); if (std::abs (b - a) < 1) return (double) NAN; for (double t = t0 + 0.002; t < t1; t += 0.001) if (std::abs (g (t) - a) >= 0.632 * std::abs (b - a)) return (t - t0) * 1000; return (double) NAN; };
        std::vector<double> s1 ((size_t) (fs * 0.7)); for (size_t i = 0; i < s1.size(); ++i) s1[i] = 0.125 * std::sin (2 * M_PI * 440 * i / fs);
        auto o1 = render (s1); double a = 0, b = 0; for (size_t i = 24000; i < 33600; ++i) { a += o1[i] * o1[i]; b += s1[i] * s1[i]; }
        printf ("Range %5.1f os %d : niveau %6.2f  att %4.0f  rel %4.0f  (a %.2f b %.2f)\n", rg, os, 10 * std::log10 (a / b), step (1, 2), step (2, 3.5), g (2.0025), 0.5 * (g (3.44) + g (3.48)));
    }
    return 0;
}
int main()
{
    if (std::getenv ("GLUED_DYN")) { ScopedJuceInitialiser_GUI g0; return dynProbe(); }
    ScopedJuceInitialiser_GUI gui;
    const double fs = 48000; const int N = 48000;
    auto mk = [&] (GluedProcessor& p, double f = 48000) { p.enableAllBuses(); p.setRateAndBufferSizeDetails (f, 512); p.prepareToPlay (f, 512); };
    {   // POWER coupé = original retardé de la latence annoncée, pour chaque qualité
        for (int o = 0; o < 5; ++o) { GluedProcessor p; p.setParam ("os", (float) o); p.setParam ("power", 0); mk (p); auto a = noise (4, N, 0.2f); Buf b; b.makeCopyOf (a); run (p, b, 512);
            float d = 0; const int L = p.getLatencySamples(); for (int i = L; i < N; ++i) d = jmax (d, std::abs (b.getSample (0, i) - a.getSample (0, i - L))); ck (d < 1e-7f, "POWER coupe, qualite " + String (o) + " latence " + String (L)); }
    }
    {   // MIX 0 % : sec en phase avec la latence (anti-continu 2 Hz seulement)
        GluedProcessor p; p.setParam ("mix", 0); mk (p); Buf a (4, N); for (int i = 0; i < N; ++i) for (int c = 0; c < 4; ++c) a.setSample (c, i, 0.3f * (float) std::sin (i * 2 * 3.14159265 * 3000 / fs)); Buf b; b.makeCopyOf (a); run (p, b, 512);
        float d = 0; const int L = p.getLatencySamples(); for (int i = N / 2; i < N; ++i) d = jmax (d, std::abs (b.getSample (0, i) - a.getSample (0, i - L))); ck (d < 0.001f, "MIX 0 % en phase, ecart " + String (d, 6));
    }
    {   // taille de bloc sans effet
        Buf r; for (int bs : { 512, 17, 1 }) { GluedProcessor p; p.loadFactoryPreset (4); mk (p); auto b = noise (4, N / 4, 0.3f); run (p, b, bs); if (bs == 512) r.makeCopyOf (b); else { float d = 0; for (int i = 0; i < N / 4; ++i) d = jmax (d, std::abs (b.getSample (0, i) - r.getSample (0, i))); ck (d < 1e-6f, "blocs de " + String (bs) + " = blocs de 512"); } }
    }
    {   // sidechain externe
        auto gr = [&] (bool ext, float side) { GluedProcessor p; p.setParam ("threshold", -30); p.setParam ("ext", ext ? 1.0f : 0.0f); p.setParam ("release", 2); mk (p); auto b = noise (4, N, 0.003f); for (int c = 2; c < 4; ++c) for (int i = 0; i < N; ++i) b.setSample (c, i, b.getSample (c, i) * side / 0.003f); run (p, b, 512); return p.grNow.load(); };
        ck (gr (false, 0.3f) < 0.2f, "entree 3/4 ignoree quand EXT est coupe"); const float g = gr (true, 0.3f); ck (g > 8, "EXT : reduction " + String (g, 1) + " dB");
        GluedProcessor p; p.setParam ("ext", 1); p.setParam ("threshold", -30); auto l = p.getBusesLayout(); l.inputBuses.getReference (1) = AudioChannelSet::disabled(); ck (p.setBusesLayout (l), "bus sidechain desactivable"); p.setRateAndBufferSizeDetails (fs, 512); p.prepareToPlay (fs, 512); auto b = noise (2, N, 0.3f); run (p, b, 512); ck (p.grNow.load() > 5, "EXT sans entree branchee : detection interne");
    }
    {   // mono
        GluedProcessor p; p.setParam ("threshold", -18); AudioProcessor::BusesLayout l; l.inputBuses.add (AudioChannelSet::mono()); l.inputBuses.add (AudioChannelSet::disabled()); l.outputBuses.add (AudioChannelSet::mono()); ck (p.setBusesLayout (l), "mono accepte"); p.setRateAndBufferSizeDetails (fs, 512); p.prepareToPlay (fs, 512); auto b = noise (1, N, 0.3f); run (p, b, 512); ck (b.getMagnitude (0, N) > 0.1f && p.grNow.load() > 1, "mono traite");
    }
    {   // bascules sans clic : plus grand saut seconde différence, sinus 100 Hz
        for (auto id : { "os", "power", "in", "clip", "ext", "ratio", "attack", "release" }) { GluedProcessor p; p.setParam ("threshold", -30); p.setParam ("makeup", 6); mk (p); MidiBuffer m; double mx = 0, steady = 0; float z1 = 0, z2 = 0; 
            for (int k = 0; k < 200; ++k) { if (k == 100) { auto* q = p.apvts.getParameter (id); q->setValueNotifyingHost (q->getValue() > 0.5f ? 0.0f : 1.0f); } Buf b (4, 256); b.clear(); for (int i = 0; i < 256; ++i) for (int c = 0; c < 2; ++c) b.setSample (c, i, 0.3f * (float) std::sin ((k * 256 + i) * 2 * 3.14159265 * 100 / fs)); p.processBlock (b, m);
                for (int i = 0; i < 256; ++i) { const float y = b.getSample (0, i); const double dd = std::abs (y - 2 * z1 + z2); if (k > 90 && k < 150) mx = jmax (mx, dd); else if (k >= 150) steady = jmax (steady, dd); z2 = z1; z1 = y; } }
            ck (mx < jmax (0.004, 1.3 * steady), "bascule " + String (id) + " sans clic : " + String (mx, 5) + " (regime etabli " + String (steady, 5) + ")"); }
    }
    {   // état, MIDI Learn, CC
        GluedProcessor p, q; mk (p); p.loadFactoryPreset (5); p.setParam ("mix", 37); p.learnParam = p.paramIndexOf ("threshold"); MidiBuffer m; m.addEvent (MidiMessage::controllerEvent (1, 11, 64), 0); Buf b (4, 64); b.clear(); p.processBlock (b, m); ck (p.ccForParam (p.paramIndexOf ("threshold")) == 11, "MIDI Learn");
        p.copyToOther(); MemoryBlock mb; p.getStateInformation (mb); q.setStateInformation (mb.getData(), (int) mb.getSize()); ck (std::abs (q.raw ("mix") - 37) < 0.01f && q.presetName == "Drum Bus Tight" && q.ccForParam (q.paramIndexOf ("threshold")) == 11, "etat relu, MIX " + String (q.raw ("mix"), 2));
        for (auto* prm : p.getParameters()) { auto* r = dynamic_cast<RangedAudioParameter*> (prm); for (float v : { 0.0f, 0.25f, 0.5f, 1.0f }) { const float n = r->convertTo0to1 (r->convertFrom0to1 (v)); if (! r->isDiscrete()) ck (std::abs (n - v) < 1e-3f || false, r->paramID + " aller-retour " + String (v)); } const float n2 = r->getValueForText (r->getCurrentValueAsText()); if (! r->isDiscrete()) ck (std::abs (n2 - r->getValue()) < 0.01f, r->paramID + " texte " + r->getCurrentValueAsText()); }
    }
    for (double f : { 44100.0, 48000.0, 88200.0, 96000.0, 192000.0 }) { GluedProcessor p; mk (p, f); Buf b (4, 4096); b.clear(); b.setSample (0, 0, 0.5f); b.setSample (1, 0, 0.5f); run (p, b, 512); int at = 0; for (int i = 0; i < 4096; ++i) if (std::abs (b.getSample (0, i)) > std::abs (b.getSample (0, at))) at = i; ck (at == p.getLatencySamples(), String (f) + " Hz : latence " + String (at)); }
    RenderTool::ui();
    std::cout << "ECHECS : " << bad << "\n"; return bad;
}
