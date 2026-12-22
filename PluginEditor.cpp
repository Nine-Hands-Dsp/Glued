#include "PluginEditor.h"
#include "BinaryData.h"
using namespace juce;
using namespace GlUi;

namespace
{
    const Colour cAccent (0xff00d9a1), cInk (0xffe8ebf0), cDim (0xff8c8f99);
    double nowS() { return Time::getMillisecondCounterHiRes() * 0.001; }
    Image art (const char* file)
    {
        for (int i = 0; i < BinaryData::namedResourceListSize; ++i)
            if (String (BinaryData::originalFilenames[i]) == file)
            {
                int size = 0;
                if (auto* data = BinaryData::getNamedResource (BinaryData::namedResourceList[i], size)) return ImageCache::getFromMemory (data, size);
            }
        jassertfalse;
        return {};
    }
}

GluedEditor::GluedEditor (GluedProcessor& p) : AudioProcessorEditor (p), proc (p)
{
    fonts.reg  = Typeface::createSystemTypefaceFor (BinaryData::PoppinsRegular_ttf, BinaryData::PoppinsRegular_ttfSize);
    fonts.med  = Typeface::createSystemTypefaceFor (BinaryData::PoppinsMedium_ttf, BinaryData::PoppinsMedium_ttfSize);
    fonts.bold = Typeface::createSystemTypefaceFor (BinaryData::PoppinsBold_ttf, BinaryData::PoppinsBold_ttfSize);
    orbMed  = Typeface::createSystemTypefaceFor (BinaryData::OrbitronMedium_ttf, BinaryData::OrbitronMedium_ttfSize);
    orbBold = Typeface::createSystemTypefaceFor (BinaryData::OrbitronBold_ttf, BinaryData::OrbitronBold_ttfSize);
    menuLnf.f = fonts;

    panelSrc = art ("Panel.png");
    auto spr = [] (Sprite& s, const char* f) { s.src = art (f); s.w = (float) s.src.getWidth(); s.h = (float) s.src.getHeight(); };
    spr (key[0], "Key_Off.png"); spr (key[1], "Key_On.png"); spr (key[2], "Key_PressOff.png"); spr (key[3], "Key_PressOn.png");
    spr (ledOff, "LED_Off.png"); spr (ledOn, "LED_On.png"); spr (ledHalo, "LED_Halo.png"); spr (ledRed, "LED_Red.png"); spr (ledRedHalo, "LED_RedHalo.png");
    spr (vuGlow, "VU_Glow.png"); spr (vuScale, "VU_Scale.png"); spr (vuOverlay, "VU_Overlay.png");

    for (auto* a : { &bigArt, &smallArt })
    { a->crown = art ("knob_0_couronne.png"); a->centre = art ("knob_1_centre.png"); a->reflect = art ("knob_2_reflet.png"); a->marker = art ("knob_3_indicateur.png"); }
    bigArt.knobDesign = 380.0f; smallArt.knobDesign = 220.0f;
    for (int i = 0; i < 8; ++i)
    {
        knobs[i] = std::make_unique<glk::Knob> (GlLayout::knobs[i].size > 300 ? &bigArt : &smallArt);
        knobs[i]->designScale = [this] { return sc(); };
        knobs[i]->glow = [this] { return glow(); };
        knobs[i]->onRightClick = [this] (RangedAudioParameter* prm) { showParamMidiMenu (prm); };
        knobs[i]->attach (proc.apvts.getParameter (GlLayout::knobs[i].id));
        addAndMakeVisible (*knobs[i]);
    }
    setOpaque (true);
    for (auto* prm : proc.getParameters()) lastParamValues.push_back (prm->getValue());
    powerLed = proc.raw ("power") > 0.5f ? 1.0f : 0.0f;
    lastSerial = proc.presetSerial.load();
    setResizable (true, true);
    const int idx = proc.uiSizeIdx.load();
    appliedDefaultIdx = readDefaultSizeIdx();
    setScaleIndex (idx < 0 ? appliedDefaultIdx : idx);
    startTimerHz (30);
}
GluedEditor::~GluedEditor() { stopTimer(); PopupMenu::dismissAllActiveMenus(); hostLock.detach(); }

void GluedEditor::applySize (float scale)
{
    const int minW = (int) std::round (kRefW * kDefaultScale), minH = (int) std::round (kRefH * kDefaultScale);
    const int maxW = (int) std::round (kRefW * kMaxScale), maxH = (int) std::round (kRefH * kMaxScale);
    setResizeLimits (minW, minH, maxW, maxH);
    getConstrainer()->setFixedAspectRatio ((double) GlLayout::W / GlLayout::H);
    hostLock.setMinimumSize (minW, minH);
    hostLock.setMaximumSize (maxW, maxH);
    scale = jlimit (kDefaultScale, kMaxScale, scale);
    setSize ((int) std::round (kRefW * scale), (int) std::round (kRefH * scale));
}

void GluedEditor::setScaleIndex (int idx)
{
    static const float scales[3] = { 0.6f, 0.75f, 1.0f };
    applySize (scales[jlimit (0, 2, idx)]);
}

static File glSettingsFile()
{
    return File::getSpecialLocation (File::userApplicationDataDirectory)
               .getChildFile ("Nine Hands DSP").getChildFile ("Glued").getChildFile ("settings.xml");
}

int GluedEditor::readDefaultSizeIdx()
{
    if (auto xml = parseXML (glSettingsFile()))
        return jlimit (0, 2, xml->getIntAttribute ("defaultSize", 0));
    return 0;
}

void GluedEditor::writeDefaultSizeIdx (int idx)
{
    const auto f = glSettingsFile();
    std::unique_ptr<XmlElement> xml (parseXML (f));
    if (xml == nullptr) xml = std::make_unique<XmlElement> ("GluedSettings");
    xml->setAttribute ("defaultSize", jlimit (0, 2, idx));
    f.getParentDirectory().createDirectory();
    xml->writeTo (f);
}

void GluedEditor::resized()
{
    for (int i = 0; i < 8; ++i)
    {
        const auto& k = GlLayout::knobs[i];
        const float f = k.size * 1.04f;
        knobs[i]->setBounds (D (k.cx - f * 0.5f, k.cy - f * 0.5f, f, f).toNearestInt());
    }
    staticSettle = 0;
}

void GluedEditor::buildCaches (float ps)                        // timer seulement
{
    const int w = getWidth(), h = getHeight();
    if (w <= 0 || h <= 0) return;
    ps = jlimit (1.0f, 4.0f, ps);
    staticImg = glk::hqResize (panelSrc, roundToInt (w * ps), roundToInt (h * ps)).convertedToFormat (Image::RGB);
    const float px = sc() * ps;
    for (auto* s : { &key[0], &key[1], &key[2], &key[3], &ledOff, &ledOn, &ledHalo, &ledRed, &ledRedHalo, &vuGlow, &vuScale, &vuOverlay })
        s->cached = glk::hqResize (s->src, jmax (1, roundToInt (s->w * px)), jmax (1, roundToInt (s->h * px)));
    staticW = w; staticH = h; staticScale = ps;
}

//------------------------------------------------------------------ dessin
float GluedEditor::needleAngle (float db)                       // 0 dB à droite, 20 dB à gauche (même loi que la graduation)
{
    const float f = std::pow (jlimit (0.0f, 20.6f, db) / 20.0f, 0.62f);
    return GlLayout::vuHalfAngle * (1.0f - 2.0f * f);
}

void GluedEditor::paintNeedle (Graphics& g)
{
    Graphics::ScopedSaveState ss (g);
    g.addTransform (AffineTransform::scale (sc()));
    g.reduceClipRegion (Rectangle<int> ((int) GlLayout::vuX + 10, (int) GlLayout::vuY + 10, (int) GlLayout::vuW - 20, (int) GlLayout::vuH - 24));   // pied de l'aiguille caché sous la languette
    const float a = degreesToRadians (needleAngle ((float) needlePos));
    const Point<float> pivot (GlLayout::vuPivotX, GlLayout::vuPivotY), dir (std::sin (a), -std::cos (a));
    const auto from = pivot + dir * (190.0f / std::cos (a)), tip = pivot + dir * (GlLayout::vuRadius + 14.0f);
    const Point<float> off (13.0f, 13.0f);                      // ombre portée à 45°, sous la même aiguille
    const float wd[3] = { 12.0f, 9.0f, 6.0f }, al[3] = { 0.10f, 0.16f, 0.22f };
    auto line = [&] (Point<float> p, Point<float> q, float w, Colour c)
    { Path l; l.startNewSubPath (p); l.lineTo (q); g.setColour (c); g.strokePath (l, PathStrokeType (w, PathStrokeType::curved, PathStrokeType::rounded)); };
    for (int k = 0; k < 3; ++k) line (from + off, tip + off, wd[k], Colours::black.withAlpha (al[k]));
    line (from, tip, 4.6f, Colour (0xfff7fafa));
}

void GluedEditor::paintScreen (Graphics& g)
{
    Graphics::ScopedSaveState ss (g);                           // preset OU ligne d'état, jamais les deux
    const auto r = screen();
    const float s = sc();
    const bool st = nowS() - statusTime < 2.5;
    const String text = st ? status : proc.presetName + (proc.presetDirty.load() ? " *" : "");
    drawnScreenText = text;
    g.setColour (st ? cAccent : cInk);
    g.setFont (Font (FontOptions (orbMed).withHeight (40.0f * s)));
    g.drawFittedText (text, r.reduced (95.0f * s, 0.0f).toNearestInt(), Justification::centred, 1, 0.6f);
    if (st) return;
    for (int side = 0; side < 2; ++side)
    {
        const auto z = side == 0 ? screenPrev() : screenNext();
        const float k = side == 0 ? -1.0f : 1.0f, cx = z.getCentreX(), cy = z.getCentreY();
        Path t; t.addTriangle (cx + 9.0f * k * s, cy, cx - 7.0f * k * s, cy - 12.0f * s, cx - 7.0f * k * s, cy + 12.0f * s);
        g.setColour (hoverZone == side + 1 ? Colours::white : cDim);
        g.fillPath (t);
    }
}

void GluedEditor::paint (Graphics& g)
{
    lastPaint = nowS(); pendingSince = 0;
    g.fillAll (Colour (0xff1c1c1f));
    g.setOpacity (1.0f);
    const float phys = g.getInternalContext().getPhysicalPixelScaleFactor();
    paintScale = phys;                                          // lecture seule : le timer reconstruit les caches si besoin
    const bool cached = staticImg.isValid() && staticW == getWidth() && staticH == getHeight();
    const bool exact = cached && std::abs (phys - staticScale) < 0.001f;
    g.setImageResamplingQuality (Graphics::highResamplingQuality);
    auto put = [&] (const Image& cache, const Image& src, Rectangle<float> r, float opacity)
    {
        if (opacity < 0.003f) return;
        g.setOpacity (jmin (1.0f, opacity));
        if (exact && cache.isValid())
        {
            Graphics::ScopedSaveState ss (g);
            g.addTransform (AffineTransform::scale (1.0f / staticScale));
            g.drawImageAt (cache, roundToInt (r.getX() * staticScale), roundToInt (r.getY() * staticScale));
        }
        else g.drawImage (cached && cache.isValid() ? cache : src, r);
        g.setOpacity (1.0f);
    };
    auto spr = [&] (const Sprite& s, Rectangle<float> r, float o) { put (s.cached, s.src, r, o); };
    put (staticImg, panelSrc, getLocalBounds().toFloat(), 1.0f);

    for (int i = 0; i < 7; ++i)
    {
        const bool on = buttonOn (i);
        const auto r = buttonArea (i);
        spr (key[on ? 1 : 0], r, 1.0f);
        spr (key[on ? 3 : 2], r, pressAmt[i]);
        Graphics::ScopedSaveState ss (g);
        g.setFont (Font (FontOptions (orbBold).withHeight (31.0f * sc())));
        if (on)                                                 // lueur du texte, dosée par Glow
        {
            GlyphArrangement ga; ga.addFittedText (g.getCurrentFont(), buttonText (i), r.getX(), r.getY(), r.getWidth(), r.getHeight(), Justification::centred, 1);
            Path p; ga.createPath (p);
            g.setColour (cAccent.withAlpha (0.03f * glow())); g.strokePath (p, PathStrokeType (9.0f * sc()));
            g.setColour (cAccent.withAlpha (0.05f * glow())); g.strokePath (p, PathStrokeType (5.0f * sc()));
            g.setColour (cAccent); g.fillPath (p);
        }
        else { g.setColour (cDim); g.drawText (buttonText (i), r, Justification::centred, false); }
    }
    g.setOpacity (1.0f);
    for (int i = 0; i < 2; ++i)
    {
        const float lv = i == 0 ? powerLed : clipLed;
        const bool red = i == 1 && clipRed;
        spr (red ? ledRedHalo : ledHalo, haloArea (i), lv * glow());
        spr (ledOff, ledArea (i), 1.0f);
        spr (red ? ledRed : ledOn, ledArea (i), lv);
    }
    spr (vuGlow, vuArea(), glow() * powerLed);
    spr (vuScale, vuArea(), 1.0f);
    paintNeedle (g);
    g.setOpacity (1.0f);
    spr (vuOverlay, vuArea(), 1.0f);
    paintScreen (g);
}

//------------------------------------------------------------------ touches
int GluedEditor::buttonAt (Point<float> p) const { for (int i = 0; i < 7; ++i) if (buttonArea (i).reduced (8.0f * sc()).contains (p)) return i; return -1; }
bool GluedEditor::buttonOn (int i) const
{
    if (i < 3) return (int) proc.raw ("ratio") == i;
    return proc.raw (GlLayout::keys[i].id) > 0.5f;             // OS : index 0 = OFF (gris)
}
String GluedEditor::buttonText (int i) const
{
    static const char* os[5] = { "OFF", "2X", "4X", "8X", "16X" };
    return i == 6 ? os[jlimit (0, 4, (int) proc.raw ("os"))] : GlLayout::keys[i].text;
}
void GluedEditor::clickButton (int i)
{
    if (i < 3) setChoice ("ratio", i);
    else if (i == 6) setChoice ("os", ((int) proc.raw ("os") + 1) % 5);
    else toggleParam (GlLayout::keys[i].id);
}

//------------------------------------------------------------------ souris
void GluedEditor::mouseMove (const MouseEvent& e)
{
    const int z = screenPrev().contains (e.position) ? 1 : screenNext().contains (e.position) ? 2 : 0;
    if (z != hoverZone) { hoverZone = z; askRepaint (screen().expanded (4).toNearestInt()); }
    setMouseCursor (screen().contains (e.position) || buttonAt (e.position) >= 0 || ledArea (0).contains (e.position) ? MouseCursor::PointingHandCursor : MouseCursor::NormalCursor);
}
void GluedEditor::mouseExit (const MouseEvent&) { if (hoverZone != 0) { hoverZone = 0; askRepaint (screen().expanded (4).toNearestInt()); } }
void GluedEditor::mouseDrag (const MouseEvent& e)
{
    if (pressedBtn < 0) return;
    const bool in = buttonAt (e.position) == pressedBtn;            // glisser hors du bouton : il remonte, rien n'est déclenché
    if (in != pressInside) { pressInside = in; askRepaint (buttonArea (pressedBtn).toNearestInt().expanded (2)); }
}

void GluedEditor::mouseUp (const MouseEvent& e)
{
    if (pressedBtn < 0) return;
    const int b = pressedBtn;
    pressedBtn = -1;
    if (pressInside && buttonAt (e.position) == b) clickButton (b);
    pressInside = false;
    askRepaint (buttonArea (b).toNearestInt().expanded (2));
}

void GluedEditor::toggleParam (const char* id)
{
    if (auto* p = proc.apvts.getParameter (id))
    {
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->getValue() > 0.5f ? 0.0f : 1.0f);
        p->endChangeGesture();
        if (String (id) != "power") proc.presetDirty = true;
    }
}

void GluedEditor::setChoice (const char* id, int index)
{
    proc.setParam (id, (float) index);
    if (String (id) != "os") proc.presetDirty = true;
    repaint();
}

void GluedEditor::mouseDown (const MouseEvent& e)
{
    const auto p = e.position;
    const int b = buttonAt (p);
    if (e.mods.isPopupMenu())
    {
        if (b >= 0) showParamMidiMenu (proc.apvts.getParameter (GlLayout::keys[b].id));
        else if (ledArea (0).contains (p)) showParamMidiMenu (proc.apvts.getParameter ("power"));
        else showMainMenu();
        return;
    }
    if (screen().contains (p))
    {
        if (nowS() - statusTime < 2.5) { statusTime = -10.0; askRepaint (screen().expanded (4).toNearestInt()); }
        else if (screenPrev().contains (p)) prevNextPreset (-1);
        else if (screenNext().contains (p)) prevNextPreset (1);
        else showPresetMenu();
        return;
    }
    if (b >= 0) { pressedBtn = b; pressInside = true; askRepaint (buttonArea (b).toNearestInt().expanded (2)); return; }
    if (ledArea (0).expanded (10 * sc()).contains (p)) toggleParam ("power");
}

void GluedEditor::showPresetMenu()
{
    PopupMenu m; m.setLookAndFeel (&menuLnf);
    NhMenu::addHeader (m, fonts, NhMenu::icoPreset, cAccent, "Presets", proc.presetName);
    const auto& fp = GluedProcessor::factoryPresets();
    for (int i = 0; i < (int) fp.size(); ++i) m.addItem (i + 1, fp[(size_t) i].name, true, proc.currentPreset.load() == i && ! proc.presetDirty.load());
    m.addSeparator();
    m.addItem (900, "Save preset...");
    m.addItem (901, "Load preset...");
    m.showMenuAsync (PopupMenu::Options().withTargetScreenArea (localAreaToGlobal (screen().toNearestInt())), [safe = SafePointer<GluedEditor> (this)] (int r)
    {
        if (safe == nullptr) return;
        if (r >= 1 && r < 900) safe->proc.loadFactoryPreset (r - 1);
        else if (r == 900) safe->savePreset();
        else if (r == 901) safe->loadPreset();
    });
}
void GluedEditor::showStatus (const String& s) { status = s; statusTime = nowS(); }

void GluedEditor::prevNextPreset (int dir)
{
    const int n = (int) GluedProcessor::factoryPresets().size();
    const int cur = proc.currentPreset.load();
    proc.loadFactoryPreset (((cur < 0 ? 0 : cur) + dir + n) % n);
    repaint();
}

static File presetFolder()
{
    auto f = File::getSpecialLocation (File::userDocumentsDirectory).getChildFile ("Nine Hands DSP").getChildFile ("Glued");
    f.createDirectory();
    return f;
}

void GluedEditor::savePreset()
{
    chooser = std::make_unique<FileChooser> ("Save Glued preset", presetFolder().getChildFile (proc.presetName + ".glued"), "*.glued");
    chooser->launchAsync (FileBrowserComponent::saveMode | FileBrowserComponent::canSelectFiles | FileBrowserComponent::warnAboutOverwriting,
                          [this] (const FileChooser& fc)
    {
        auto f = fc.getResult();
        if (f == File()) return;
        f = f.withFileExtension ("premix");
        if (auto xml = proc.savePresetTree().createXml()) xml->writeTo (f);
        proc.presetName = f.getFileNameWithoutExtension();
        proc.presetDirty = false; proc.currentPreset = -1;
        repaint();
    });
}

void GluedEditor::loadPreset()
{
    chooser = std::make_unique<FileChooser> ("Load Glued preset", presetFolder(), "*.glued");
    chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles, [this] (const FileChooser& fc)
    {
        const auto f = fc.getResult();
        if (! f.existsAsFile()) return;
        if (auto xml = XmlDocument::parse (f))
            proc.loadPresetTree (ValueTree::fromXml (*xml), f.getFileNameWithoutExtension());
        repaint();
    });
}

void GluedEditor::showParamMidiMenu (RangedAudioParameter* p)
{
    auto* wp = dynamic_cast<AudioProcessorParameterWithID*> (p);
    if (wp == nullptr) return;
    const int pi = proc.paramIndexOf (wp->paramID);
    if (pi < 0) return;
    const int cc = proc.ccForParam (pi);
    const String name = p->getName (40);
    PopupMenu m; m.setLookAndFeel (&menuLnf);
    NhMenu::addHeader (m, fonts, NhMenu::icoMidi, cAccent, name, cc >= 0 ? "MIDI: CC " + String (cc) : String ("MIDI: not assigned"));
    m.addItem (1, "MIDI Learn: " + name, true, proc.learnParam.load() == pi);
    m.addItem (2, "Clear MIDI: " + name, cc >= 0);
    m.addItem (3, "Cancel MIDI learn", proc.learnParam.load() >= 0);
    m.showMenuAsync (PopupMenu::Options().withMousePosition(), [safe = SafePointer<GluedEditor> (this), pi] (int r)
    {
        if (safe == nullptr) return;
        auto& proc = safe->proc;
        if (r == 1) proc.learnParam = pi;
        else if (r == 2) proc.clearMidiFor (pi);
        else if (r == 3) proc.learnParam = -1;
    });
}

static const char* const kMidiIds[] = { "threshold", "makeup", "ratio", "attack", "release", "range", "mix", "hp", "link", "clip", "ext", "in", "power" };
static constexpr int kNumMidiIds = (int) (sizeof (kMidiIds) / sizeof (kMidiIds[0]));

PopupMenu GluedEditor::buildContextMenu()
{
    PopupMenu m; m.setLookAndFeel (&menuLnf);
    NhMenu::addHeader (m, fonts, NhMenu::icoEq, cAccent, "Glued", "Bus compressor  v" + String (JucePlugin_VersionString));
    PopupMenu fact, settings, qual, cmp, midi, size, gl, def;
    const auto& fp = GluedProcessor::factoryPresets();
    for (int i = 0; i < (int) fp.size(); ++i) fact.addItem (1 + i, fp[(size_t) i].name, true, proc.currentPreset.load() == i && ! proc.presetDirty.load());
    m.addSubMenu ("Factory presets", fact);
    m.addItem (90, "Load user preset...");
    m.addItem (91, "Save user preset...");
    m.addSeparator();
    cmp.addItem (110, "Settings A", true, proc.abSlot == 0);
    cmp.addItem (111, "Settings B", true, proc.abSlot == 1);
    cmp.addSeparator();
    cmp.addItem (112, proc.abSlot == 0 ? "Copy A to B" : "Copy B to A");
    m.addSubMenu ("Compare A / B", cmp);
    static const char* q[5] = { "Off", "2X", "4X  (default)", "8X", "16X" };
    for (int i = 0; i < 5; ++i) qual.addItem (120 + i, q[i], true, (int) proc.raw ("os") == i);
    settings.addSubMenu ("Oversampling", qual);
    settings.addItem (100, "Compressor in", true, proc.raw ("in") > 0.5f);
    settings.addItem (101, "Peak clip", true, proc.raw ("clip") > 0.5f);
    settings.addItem (102, "External sidechain (inputs 3/4)", true, proc.raw ("ext") > 0.5f);
    settings.addItem (103, "DC block", true, proc.raw ("dcblock") > 0.5f);
    m.addSubMenu ("Settings", settings);
    m.addSeparator();
    midi.addSectionHeader ("MIDI LEARN");
    for (int i = 0; i < kNumMidiIds; ++i)
    {
        const int pi = proc.paramIndexOf (kMidiIds[i]), cc = proc.ccForParam (pi);
        midi.addItem (200 + i, "Learn: " + proc.getParameters()[pi]->getName (40) + (cc >= 0 ? "  (CC " + String (cc) + ")" : String ("  (not assigned)")), true, proc.learnParam.load() == pi);
    }
    midi.addSeparator();
    midi.addItem (250, "Cancel MIDI learn", proc.learnParam.load() >= 0);
    midi.addItem (251, "Clear all MIDI assignments");
    m.addSubMenu ("MIDI", midi);
    m.addSeparator();
    static const char* sz[3] = { "60 %", "75 %", "100 %" };
    const int defIdx = readDefaultSizeIdx(), cur = proc.uiSizeIdx.load() < 0 ? defIdx : proc.uiSizeIdx.load();
    for (int i = 0; i < 3; ++i) { size.addItem (130 + i, sz[i], true, cur == i); def.addItem (134 + i, sz[i], true, defIdx == i); }
    size.addSeparator();
    size.addSubMenu ("Default size (new windows)", def);
    m.addSubMenu ("Plugin size", size);
    for (int i = 0; i < 4; ++i) gl.addItem (140 + i, "Glow " + String ((i + 1) * 25) + " %" + (i == 3 ? "  (default)" : ""), true, proc.glowIdx.load() == i);
    m.addSubMenu ("Glow intensity", gl);
    return m;
}

void GluedEditor::handleMainMenu (int r)
{
    if (r >= 1 && r < 90) proc.loadFactoryPreset (r - 1);
    else if (r == 90) loadPreset();
    else if (r == 91) savePreset();
    else if (r == 100) toggleParam ("in");
    else if (r == 101) toggleParam ("clip");
    else if (r == 102) toggleParam ("ext");
    else if (r == 103) toggleParam ("dcblock");
    else if (r == 110 || r == 111)
    {
        if (proc.abSlot != r - 110) { proc.switchAB(); lastSerial = -1; timerCallback(); }
        showStatus (proc.abSlot == 0 ? "SETTINGS  A" : "SETTINGS  B");
    }
    else if (r == 112) { proc.copyToOther(); showStatus (proc.abSlot == 0 ? "A COPIED TO B" : "B COPIED TO A"); }
    else if (r >= 120 && r < 125) setChoice ("os", r - 120);
    else if (r >= 200 && r < 200 + kNumMidiIds) proc.learnParam = proc.paramIndexOf (kMidiIds[r - 200]);
    else if (r == 250) proc.learnParam = -1;
    else if (r == 251) { for (auto& x : proc.ccMap) x = -1; proc.learnParam = -1; }
    else if (r >= 130 && r < 133) { proc.uiSizeIdx = r - 130; setScaleIndex (r - 130); }
    else if (r >= 134 && r < 137) { writeDefaultSizeIdx (r - 134); appliedDefaultIdx = r - 134; proc.uiSizeIdx = -1; setScaleIndex (appliedDefaultIdx); }
    else if (r >= 140 && r < 144) { proc.glowIdx = r - 140; showStatus ("GLOW  " + String ((r - 139) * 25) + " %"); }
    repaint();
}

//------------------------------------------------------------------ anti-gel v2

void GluedEditor::showMainMenu()
{
    buildContextMenu().showMenuAsync (PopupMenu::Options().withMousePosition(), [safe = SafePointer<GluedEditor> (this)] (int r) { if (safe != nullptr) safe->handleMainMenu (r); });
}

void GluedEditor::useSoftwareRenderer()
{
    auto* peer = getPeer();
    if ((void*) peer != lastPeer) { lastPeer = (void*) peer; repaint(); }
    lastRendererCheck = nowS();
   #if JUCE_WINDOWS
    if (peer != nullptr)
    {
        int sw = peer->getAvailableRenderingEngines().indexOf ("Software Renderer");
        if (sw < 0) sw = 0;
        if (peer->getCurrentRenderingEngine() != sw) peer->setCurrentRenderingEngine (sw);
    }
   #endif
}

void GluedEditor::trackHostWindow()
{
    if (auto* peer = getPeer())
    {
        void* handle = peer->getNativeHandle();
        const float H = kRefH;
        if (handle != nullptr && ! hostLock.isAttachedTo (handle))
        {
            Component::SafePointer<Component> top (&peer->getComponent());
            hostLock.attach (handle, [top] { return top != nullptr ? top->getWidth() : 0; });
            hostLock.setMinimumSize ((int) std::round (kRefW * kDefaultScale), (int) std::round (H * kDefaultScale));
            hostLock.setMaximumSize ((int) std::round (kRefW * kMaxScale), (int) std::round (H * kMaxScale));
            hostLock.enforceNow();
        }
        if (getWidth() < (int) (kRefW * kDefaultScale) - 2) hostLock.enforceNow();
    }
    else hostLock.detach();
}

void GluedEditor::askRepaint (Rectangle<int> r)
{
    if (pendingSince <= 0.0) pendingSince = nowS();
    repaint (r);
}

void GluedEditor::parentHierarchyChanged() { useSoftwareRenderer(); trackHostWindow(); }
void GluedEditor::visibilityChanged()      { useSoftwareRenderer(); if (isShowing()) repaint(); }

//------------------------------------------------------------------ 30 Hz
void GluedEditor::timerCallback()
{
    const double t = nowS();
    if ((void*) getPeer() != lastPeer || t - lastRendererCheck > 1.0) { useSoftwareRenderer(); trackHostWindow(); }
    if (pendingSince > 0.0 && t - pendingSince > 1.5 && isShowing()) { lastPeer = nullptr; useSoftwareRenderer(); repaint(); pendingSince = 0.0; }   // chien de garde

    const double dt = lastVuTime > 0.0 ? jlimit (0.0, 0.1, t - lastVuTime) : 1.0 / 30.0;
    lastVuTime = t;
    for (int i = 0; i < 7; ++i)                                 // touches : 90 ms à l'appui, 170 ms au relâchement
    {
        const float target = (i == pressedBtn && pressInside) ? 1.0f : 0.0f;
        float v = pressAmt[i];
        if (v < target) v = jmin (target, v + (float) (dt / 0.09)); else if (v > target) v = jmax (target, v - (float) (dt / 0.17));
        if (v != pressAmt[i]) { pressAmt[i] = v; askRepaint (buttonArea (i).toNearestInt().expanded (2)); }
    }
    if (t - lastDefaultCheck > 2.0)                             // taille par défaut commune à toutes les fenêtres
    {
        lastDefaultCheck = t;
        const int d = readDefaultSizeIdx();
        if (d != appliedDefaultIdx) { appliedDefaultIdx = d; if (proc.uiSizeIdx.load() < 0) setScaleIndex (d); }
    }

    auto& params = proc.getParameters();
    const int serial = proc.presetSerial.load();
    if (serial != lastSerial)                                   // preset : ni ligne d'état ni étoile
    {
        lastSerial = serial;
        for (int i = 0; i < params.size(); ++i) lastParamValues[(size_t) i] = params[i]->getValue();
        statusTime = -10.0;
        repaint();
    }
    bool changed = false;
    for (int i = 0; i < params.size(); ++i)
    {
        const float v = params[i]->getValue();
        if (std::abs (v - lastParamValues[(size_t) i]) <= 0.0005f) continue;
        lastParamValues[(size_t) i] = v;
        showStatus (params[i]->getName (40).toUpperCase() + "   " + params[i]->getCurrentValueAsText());
        if (auto* wp = dynamic_cast<AudioProcessorParameterWithID*> (params[i])) if (wp->paramID != "power" && wp->paramID != "os") proc.presetDirty = true;
        changed = true;
    }
    if (changed) askRepaint (D (GlLayout::vuX - 20, GlLayout::keyY - 60, GlLayout::vuW + 40, 120).toNearestInt());
    if (proc.glowIdx.load() != lastGlow) { lastGlow = proc.glowIdx.load(); repaint(); }

    const int lp = proc.learnParam.load();
    if (lp >= 0) showStatus ("MIDI LEARN  " + params[lp]->getName (40));
    const int ll = proc.lastLearnedCc.exchange (-1);
    if (ll >= 0 && proc.ccMap[ll].load() >= 0) showStatus ("CC " + String (ll) + "  " + params[proc.ccMap[ll].load()]->getName (40));
    if ((t - statusTime < 2.5 ? status : proc.presetName + (proc.presetDirty.load() ? " *" : "")) != drawnScreenText) askRepaint (screen().expanded (4).toNearestInt());

    // aiguille : second ordre (99 % en 300 ms), dernière valeur gardée 165 ms sans audio puis retour à 0
    const int bc = proc.blockCount.load();
    if (bc != lastBlock) { lastBlock = bc; idle = 0.0; } else idle += dt;
    const double target = idle > 0.165 ? 0.0 : jmin (21.0, (double) proc.grNow.load());
    const int steps = jmax (1, (int) std::ceil (dt / 0.001));
    for (int i = 0; i < steps; ++i)
    {
        const double h = dt / steps, wn = 13.1;
        needleVel += (wn * wn * (target - needlePos) - 1.6 * wn * needleVel) * h; needlePos += needleVel * h;
        if (needlePos < 0.0) { needlePos = 0.0; needleVel = jmax (0.0, needleVel); }
        if (needlePos > 20.6) { needlePos = 20.6; needleVel = jmin (0.0, needleVel); }
    }
    if (target == 0.0 && needlePos < 0.002) needlePos = needleVel = 0.0;
    if (const float an = needleAngle ((float) needlePos); std::abs (an - drawnAngle) > 0.02f) { drawnAngle = an; askRepaint (vuArea().toNearestInt()); }

    // LED : fondus bornés sur la cible
    const float pt = proc.raw ("power") > 0.5f ? 1.0f : 0.0f;
    const float pl = pt > powerLed ? jmin (pt, powerLed + 0.45f) : jmax (pt, powerLed - 0.28f);
    if (pl != powerLed) { powerLed = pl; askRepaint (haloArea (0).expanded (2).toNearestInt()); askRepaint (vuArea().toNearestInt()); }
    // CLIP : rouge quand PEAK CLIP écrête ; vert quand il est coupé et que la sortie approche de 0 dBFS (-1 dB)
    const float pk = proc.outPeak.exchange (-1.0f), cp = proc.clipPeak.exchange (-1.0f);
    if (pk >= 0.0f) lightIdle = 0.0; else lightIdle += dt;
    const bool clipIn = proc.raw ("clip") > 0.5f;
    const bool hit = clipIn ? cp > 0.0005f : pk >= 0.8913f;
    float cl = hit ? 1.0f : (pk >= 0.0f || lightIdle > 0.165 ? jmax (0.0f, clipLed - (float) (dt / 0.45)) : clipLed);
    if (hit) clipRed = clipIn;
    if (cl != clipLed) { clipLed = cl; askRepaint (haloArea (1).expanded (2).toNearestInt()); }

    if (t - lastScaleCheck > 0.25)
    {
        lastScaleCheck = t;
        const float ps = paintScale.load();
        physScale = jlimit (1.0f, 4.0f, ps > 0.0f ? ps : (float) Component::getApproximateScaleFactorForComponent (this));
    }
    for (auto& k : knobs) k->tick (physScale);
    if (staticW != getWidth() || staticH != getHeight() || std::abs (staticScale - physScale) > 0.001f)
    {
        if (++staticSettle >= 3 || staticImg.isNull()) { staticSettle = 0; buildCaches (physScale); repaint(); }
    }
    else staticSettle = 0;
}
