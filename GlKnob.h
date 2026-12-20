#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include <functional>
#include <vector>

//==============================================================================
//  Potard GLUED : calques 800 px (couronne, centre, indicateur tournent ensemble, nets ; reflet fixe,
//  lumière en haut à gauche à 45°), piste et arc de valeur menthe en vectoriel, halo dosé par Glow.
//  L'ombre portée est dans Panel.png. Anti-gel v2 : calques réduits une fois dans le timer.
//==============================================================================
namespace glk
{
    using namespace juce;

    // réduction nette (1.1.0 r2) : Lanczos 3 séparable, noyau élargi du facteur de réduction (aucun
    // repliement), en ARGB prémultiplié, bornée pour éviter tout halo. Plus net que la moyenne par
    // moitiés + bilinéaire : les petits textes gravés dans les images restent lisibles à 60-100 %.
    inline Image hqResize (const Image& src, int w, int h)
    {
        if (src.isNull() || w <= 0 || h <= 0) return {};
        const Image in = src.convertedToFormat (Image::ARGB);
        const int sw = in.getWidth(), sh = in.getHeight();
        if (sw == w && sh == h) return in;
        struct Tap { int first; std::vector<float> wts; };
        auto weights = [] (int srcN, int dstN)
        {
            std::vector<Tap> taps ((size_t) dstN);
            const double scale = (double) dstN / srcN, f = jmin (1.0, scale), sup = 3.0 / f;
            for (int i = 0; i < dstN; ++i)
            {
                const double c = (i + 0.5) / scale - 0.5;
                const int lo = (int) std::floor (c - sup) + 1, hi = (int) std::ceil (c + sup) - 1;
                auto& t = taps[(size_t) i]; t.first = lo; double sum = 0;
                for (int k = lo; k <= hi; ++k)
                {
                    const double x = (k - c) * f;
                    double wv = 0;
                    if (std::abs (x) < 1.0e-9) wv = 1.0;
                    else if (std::abs (x) < 3.0) { const double px = MathConstants<double>::pi * x; wv = 3.0 * std::sin (px) * std::sin (px / 3.0) / (px * px); }
                    t.wts.push_back ((float) wv); sum += wv;
                }
                for (auto& wv : t.wts) wv = (float) (wv / sum);
            }
            return taps;
        };
        const auto tx = weights (sw, w), ty = weights (sh, h);
        std::vector<float> mid ((size_t) w * (size_t) sh * 4);
        {
            Image::BitmapData s (in, Image::BitmapData::readOnly);
            for (int y = 0; y < sh; ++y)
                for (int x = 0; x < w; ++x)
                {
                    const auto& t = tx[(size_t) x]; float acc[4] = {};
                    for (size_t k = 0; k < t.wts.size(); ++k)
                    {
                        const uint8* p = s.getPixelPointer (jlimit (0, sw - 1, t.first + (int) k), y);
                        for (int c = 0; c < 4; ++c) acc[c] += t.wts[k] * p[c];
                    }
                    float* o = &mid[((size_t) y * (size_t) w + (size_t) x) * 4];
                    for (int c = 0; c < 4; ++c) o[c] = acc[c];
                }
        }
        Image out (Image::ARGB, w, h, true);
        {
            Image::BitmapData d (out, Image::BitmapData::writeOnly);
            const int ai = PixelARGB::indexA;
            for (int y = 0; y < h; ++y)
            {
                const auto& t = ty[(size_t) y];
                for (int x = 0; x < w; ++x)
                {
                    float acc[4] = {};
                    for (size_t k = 0; k < t.wts.size(); ++k)
                    {
                        const float* p = &mid[((size_t) jlimit (0, sh - 1, t.first + (int) k) * (size_t) w + (size_t) x) * 4];
                        for (int c = 0; c < 4; ++c) acc[c] += t.wts[k] * p[c];
                    }
                    uint8* o = d.getPixelPointer (x, y);
                    const float a = jlimit (0.0f, 255.0f, acc[ai]);
                    for (int c = 0; c < 4; ++c)
                        o[c] = (uint8) roundToInt (c == ai ? a : jlimit (0.0f, a, acc[c]));   // prémultiplié : couleur <= alpha
                }
            }
        }
        return out;
    }

    struct KnobArt
    {
        Image crown, centre, reflect, marker;
        float knobDesign = 380.0f;                         // diamètre en repère de conception
        float frame() const { return knobDesign * 1.04f; }
    };

    class Knob : public Component
    {
    public:
        Knob (const KnobArt* a) : art (a) {}

        std::function<float()> designScale, glow;                 // pixels logiques par unité de conception
        std::function<void (RangedAudioParameter*)> onRightClick;
        std::function<void()> onTouched;

        void attach (RangedAudioParameter* p)
        {
            att.reset();
            param = p;
            if (p == nullptr) return;
            att = std::make_unique<ParameterAttachment> (*p, [this] (float v) { norm = param->convertTo0to1 (v); });
            att->sendInitialUpdate();
            lastAngle = angleOf (norm);
            dirty = true;
        }


        void resized() override { settle = 2; }

        void paint (Graphics& g) override
        {
            if (frame.isValid())
            {
                g.setOpacity (1.0f);
                g.drawImage (frame, getLocalBounds().toFloat());
            }
        }

        // 30 Hz, appelé par l'éditeur
        void tick (float physScale)
        {
            if (std::abs (physScale - scale) > 0.01f) { scale = physScale; settle = jmax (settle, 1); }
            if (settle > 0 && --settle == 0) { rebuild(); dirty = true; }

            const float a = angleOf (norm);
            const float gl = glow ? glow() : 1.0f;
            const bool changed = dirty || std::abs (a - drawnAngle) > 1.0e-4f || std::abs (gl - drawnGlow) > 1.0e-3f;
            if (changed && stack.isValid())
            {
                render (a);
                drawnAngle = a; drawnGlow = gl; dirty = false;
                repaint();
            }
        }

        float normValue() const { return norm; }

        void mouseDown (const MouseEvent& e) override
        {
            if (param == nullptr) return;
            if (onTouched) onTouched();
            if (e.mods.isPopupMenu()) { if (onRightClick) onRightClick (param); return; }
            dragging = true; dragStart = norm;
            att->beginGesture();
            e.source.enableUnboundedMouseMovement (true);
        }
        void mouseDrag (const MouseEvent& e) override
        {
            if (! dragging || param == nullptr) return;
            const float k = e.mods.isShiftDown() ? 0.0008f : 0.004f;
            const float s = designScale ? designScale() / 0.4478f : 1.0f;        // 0,4478 = fenêtre à 100 %
            const float v = jlimit (0.0f, 1.0f, dragStart - (float) e.getDistanceFromDragStartY() * k / jmax (0.6f, s));
            att->setValueAsPartOfGesture (param->convertFrom0to1 (v));
        }
        void mouseUp (const MouseEvent& e) override
        {
            if (! dragging) return;
            dragging = false;
            att->endGesture();
            e.source.enableUnboundedMouseMovement (false);
        }
        void mouseDoubleClick (const MouseEvent& e) override
        {
            if (param == nullptr || e.mods.isPopupMenu()) return;
            att->setValueAsCompleteGesture (param->convertFrom0to1 (param->getDefaultValue()));
        }
        void mouseWheelMove (const MouseEvent& e, const MouseWheelDetails& w) override
        {
            if (param == nullptr) return;
            if (onTouched) onTouched();
            if (param->isDiscrete())                                        // ATTACK, RELEASE : un cran à la fois
            {
                wheelAcc += w.deltaY * 4.0f;
                if (std::abs (wheelAcc) < 0.5f) return;
                const float one = 1.0f / (float) jmax (1, param->getNumSteps() - 1);
                att->setValueAsCompleteGesture (param->convertFrom0to1 (jlimit (0.0f, 1.0f, norm + (wheelAcc > 0 ? one : -one))));
                wheelAcc = 0.0f;
                return;
            }
            const float step = (e.mods.isShiftDown() ? 0.01f : 0.04f) * (w.deltaY >= 0 ? 1.0f : -1.0f) * jmin (1.0f, std::abs (w.deltaY) * 4.0f);
            att->setValueAsCompleteGesture (param->convertFrom0to1 (jlimit (0.0f, 1.0f, norm + step)));
        }

        // vrai seulement sur le disque du potard (les coins du composant laissent passer les clics)
        bool hitTest (int x, int y) override
        {
            const auto c = getLocalBounds().toFloat().getCentre();
            return c.getDistanceFrom ({ (float) x, (float) y }) <= getWidth() * 0.5f;
        }

    private:
        static float angleOf (float v) { return degreesToRadians (-135.0f + 270.0f * v); }

        // pixels logiques par unité de conception
        float ds() const { return designScale ? designScale() : 1.0f; }

        void rebuild()
        {
            const float px = ds() * scale;                                   // pixels physiques par unité
            const int kpx = jmax (8, roundToInt (art->knobDesign * px));
            stack = Image (Image::ARGB, kpx, kpx, true);
            {
                Graphics g (stack);
                g.drawImageAt (hqResize (art->crown, kpx, kpx), 0, 0);
                g.drawImageAt (hqResize (art->centre, kpx, kpx), 0, 0);
            }
            reflect = hqResize (art->reflect, kpx, kpx);
            marker  = hqResize (art->marker, kpx, kpx);
        }

        AffineTransform place (const Image& img, Point<float> c, float a) const
        {
            return AffineTransform::translation (-img.getWidth() * 0.5f, -img.getHeight() * 0.5f)
                       .rotated (a).translated (c.x, c.y);
        }

        void render (float a)
        {
            const int w = roundToInt (getWidth() * scale), h = roundToInt (getHeight() * scale);
            if (w <= 0 || h <= 0) return;
            if (frame.getWidth() != w || frame.getHeight() != h) frame = Image (Image::ARGB, w, h, true);
            frame.clear (frame.getBounds());
            Graphics g (frame);
            g.setImageResamplingQuality (Graphics::highResamplingQuality);
            const float px = ds() * scale;
            const Point<float> kc ((float) w * 0.5f, (float) h * 0.5f);

            g.drawImageTransformed (stack, place (stack, kc, a), false);                              // couronne + centre (tournent)
            g.setOpacity (1.0f);
            g.drawImageAt (reflect, roundToInt (kc.x - reflect.getWidth() * 0.5f), roundToInt (kc.y - reflect.getHeight() * 0.5f));
            g.drawImageTransformed (marker, place (marker, kc, a), false);                             // indicateur (tourne)
            g.setOpacity (1.0f);
            drawArc (g, kc, px);
        }

        // piste sombre, halo (dosé par Glow) puis arc net
        void drawArc (Graphics& g, Point<float> c, float px)
        {
            const float R = art->knobDesign * 0.5f * px, r = R * 0.805f, core = R * 0.062f;
            const float a0 = degreesToRadians (-135.0f);
            auto stroke = [&] (float to, float width, Colour col)
            {
                Path p; p.addCentredArc (c.x, c.y, r, r, 0.0f, a0, to, true);
                g.setColour (col);
                g.strokePath (p, PathStrokeType (width, PathStrokeType::curved, PathStrokeType::rounded));
            };
            stroke (degreesToRadians (135.0f), core, Colour (0xff1c1c1f));
            if (norm < 0.0015f) return;
            const Colour mint (0xff00d9a1);
            const float a1 = angleOf (norm), gl = glow ? glow() : 1.0f;
            for (int q = 6; q > 0; --q) stroke (a1, core + (float) q * R * 0.035f, mint.withAlpha (0.0225f * gl));
            stroke (a1, core, mint);
        }

        const KnobArt* art;
        RangedAudioParameter* param = nullptr;
        std::unique_ptr<ParameterAttachment> att;
        Image stack, reflect, marker, frame;
        float scale = 1.0f, norm = 0.0f, lastAngle = 0.0f, wheelAcc = 0.0f;
        float drawnAngle = 1.0e9f, drawnGlow = -1.0f, dragStart = 0.0f;
        int settle = 1;
        bool dirty = true, dragging = false;
    };
}
