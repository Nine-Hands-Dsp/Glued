#pragma once
#include <juce_gui_extra/juce_gui_extra.h>
#include "PluginProcessor.h"
#include "NhMenu.h"
#include "WindowMinSize.h"
#include "NineHandsDefaultSize.h"
#include "GlKnob.h"
#include "GluedLayout.h"

//==============================================================================
//  Interface GLUED : façade verticale, repère de conception 1600 x 2680 (GluedLayout.h)
//  « 60 % » = 430 x 720 (taille par défaut et minimum), 100 % = 716 x 1200, jusqu'à 150 %
//==============================================================================
namespace GlUi
{
    constexpr float kRefW = 716.418f, kRefH = 1200.0f, kDefaultScale = 0.6f, kMaxScale = 1.5f;
}

class GluedEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit GluedEditor (GluedProcessor&);
    ~GluedEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void parentHierarchyChanged() override;
    void visibilityChanged() override;

    juce::PopupMenu buildContextMenu();
    void handleMainMenu (int r);
    void timerCallback() override;

    GluedProcessor& proc;
    NhMenu::Fonts fonts;
    NhMenu::MenuLnf menuLnf;

private:
    friend struct RenderTool;                                  // tools/render
    float sc() const { return (float) getWidth() / GlLayout::W; }
    float glow() const { return 0.25f * (float) (juce::jlimit (0, 3, proc.glowIdx.load()) + 1); }
    juce::Rectangle<float> D (float x, float y, float w, float h) const { const float s = sc(); return { x * s, y * s, w * s, h * s }; }
    juce::Rectangle<float> screen() const     { return D (GlLayout::screenX, GlLayout::screenY, GlLayout::screenW, GlLayout::screenH); }
    juce::Rectangle<float> screenPrev() const { return D (GlLayout::screenX, GlLayout::screenY, 90, GlLayout::screenH); }
    juce::Rectangle<float> screenNext() const { return D (GlLayout::screenX + GlLayout::screenW - 90, GlLayout::screenY, 90, GlLayout::screenH); }
    juce::Rectangle<float> vuArea() const     { return D (GlLayout::vuX, GlLayout::vuY, GlLayout::vuW, GlLayout::vuH); }
    juce::Rectangle<float> ledArea (int i) const  { return D (GlLayout::ledX[i], GlLayout::ledY, GlLayout::ledSize, GlLayout::ledSize); }
    juce::Rectangle<float> haloArea (int i) const { return D (GlLayout::ledX[i] - 70, GlLayout::ledY - 70, GlLayout::haloSize, GlLayout::haloSize); }
    juce::Rectangle<float> buttonArea (int i) const { return D (GlLayout::keys[i].cx - GlLayout::keyW * 0.5f, GlLayout::keyY - GlLayout::keyH * 0.5f, GlLayout::keyW, GlLayout::keyH); }

    void applySize (float scale);
    void setScaleIndex (int idx);
    static int scaleWidth (int idx);               // largeur de la fenetre a chaque taille du menu
    void useSoftwareRenderer();
    void trackHostWindow();
    void askRepaint (juce::Rectangle<int> r);
    void prevNextPreset (int dir);
    void savePreset();
    void loadPreset();
    void toggleParam (const char* id);
    void setChoice (const char* id, int index);
    void showStatus (const juce::String& s);
    void showMainMenu();
    void showPresetMenu();
    void showParamMidiMenu (juce::RangedAudioParameter* p);
    void buildCaches (float physicalScale);
    void paintNeedle (juce::Graphics&);
    void paintScreen (juce::Graphics&);
    int  buttonAt (juce::Point<float> p) const;
    bool buttonOn (int i) const;
    juce::String buttonText (int i) const;
    void clickButton (int i);
    static float needleAngle (float db);

    struct Sprite { juce::Image src, cached; float w = 0, h = 0; };
    juce::Image panelSrc, staticImg;
    Sprite key[4], ledOff, ledOn, ledHalo, ledRed, ledRedHalo, vuGlow, vuScale, vuOverlay;
    glk::KnobArt bigArt, smallArt;
    std::unique_ptr<glk::Knob> knobs[8];
    juce::Typeface::Ptr orbMed, orbBold;
    int staticW = 0, staticH = 0, staticSettle = 0;
    float staticScale = 0.0f, physScale = 1.0f;
    std::atomic<float> paintScale { 0.0f };

    wiga::WindowMinSize hostLock;
    nhsize::SizeKeeper sizeKeeper;
    void* lastPeer = nullptr;
    double lastRendererCheck = 0, lastPaint = 0, pendingSince = 0, lastScaleCheck = 0, lastPressTime = 0;
    std::unique_ptr<juce::FileChooser> chooser;

    juce::String status, drawnScreenText;
    double statusTime = -10.0;
    int hoverZone = 0, pressedBtn = -1;
    bool pressInside = false;
    float pressAmt[7] {};

    // aiguille (second ordre), lumières
    double needlePos = 0, needleVel = 0, lastVuTime = 0, idle = 0, lightIdle = 0;
    int lastBlock = -1;
    float drawnAngle = 1.0e9f, powerLed = 1.0f, clipLed = 0.0f;
    bool clipRed = false;
    std::vector<float> lastParamValues;
    int lastGlow = -1, lastSerial = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (GluedEditor)
};
