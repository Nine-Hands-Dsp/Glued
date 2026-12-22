#pragma once
// Repère de conception de la façade GLUED : 1600 x 2680 (valeurs communes avec tools/make_art.py)
namespace GlLayout
{
    constexpr float W = 1600.0f, H = 2680.0f;
    struct KnobSpec { const char* id; float cx, cy, size; };
    inline constexpr KnobSpec knobs[8] = {
        { "threshold", 430, 1452, 380 }, { "makeup", 1170, 1452, 380 },
        { "attack", 330, 1990, 220 }, { "range", 800, 1990, 220 }, { "release", 1270, 1990, 220 },
        { "hp", 330, 2400, 220 }, { "mix", 800, 2400, 220 }, { "link", 1270, 2400, 220 } };
    struct KeySpec { const char* id; const char* text; float cx; };       // touches de 162 x 88, centrées à y = 940
    inline constexpr KeySpec keys[7] = {
        { "ratio", "2:1", 322 }, { "ratio", "4:1", 473 }, { "ratio", "10:1", 624 },
        { "clip", "CLIP", 800 }, { "ext", "EXT", 951 }, { "in", "IN", 1127 }, { "os", "", 1278 } };
    constexpr float keyY = 940, keyW = 162, keyH = 88;
    constexpr float screenX = 353, screenY = 1062, screenW = 894, screenH = 70;
    constexpr float vuX = 250, vuY = 285, vuW = 1100, vuH = 560;
    constexpr float vuPivotX = 800, vuPivotY = 1025, vuRadius = 590, vuHalfAngle = 48;   // 0 dB à gauche, 20 dB à droite (comme The Glue)
    constexpr float ledX[2] = { 1260, 1420 }, ledY = 70, ledSize = 60, haloSize = 200;
}
