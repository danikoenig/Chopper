#pragma once
#include <juce_graphics/juce_graphics.h>
#include <array>

// Themes wie bei Gain: Init, Light Gray, Dark, Colorblind
namespace ChopperColours
{
    struct Theme
    {
        const char* name = "Init";
        const char* fontName = "";   // leer = JUCE-Standardschrift
        juce::Colour bgTop, bgBottom, card, cardBorder, inset, text, textDim, knobTrack, knobBody;
        juce::Colour acc;            // LEDs, Marker, Slice-Nummern
        juce::Colour blue;           // Display-Rahmen, Querbalken der Fader
        juce::Colour wave;           // Wellenform
        juce::Colour frame;          // Rahmen ums Fenster
        juce::Colour btn, btnHover, btnText;
        float radius = 6.0f;
        float glowScale = 1.0f;
        float titleKerning = 0.16f;
        bool ticks = true;
    };

    inline const Theme& themeFor (int index)
    {
        static const std::array<Theme, 4> all = []
        {
            std::array<Theme, 4> a;
            auto C = [] (juce::uint32 v) { return juce::Colour (v); };
            {
                auto& t = a[0];
                t.name = "Init";
                t.bgTop = C (0xff17181c);   t.bgBottom = C (0xff0d0e11);
                t.card = C (0xff1d1f24);    t.cardBorder = C (0xff2b2e35);
                t.inset = C (0xff121317);   t.text = C (0xffeceef2);
                t.textDim = C (0xff7d828c); t.knobTrack = C (0xff2c2f36);
                t.knobBody = C (0xff26282e);
                t.acc = C (0xffff9a4d);     t.blue = C (0xff4d8dff);
                t.wave = C (0xffc9ccd3);    t.frame = C (0xffff7a2f);
                t.btn = C (0xff26282e);     t.btnHover = C (0xff2c2f36); t.btnText = t.text;
            }
            {
                auto& t = a[1];
                t.name = "Light Gray";
                t.fontName = "Avenir Next";
                t.bgTop = C (0xff535353);   t.bgBottom = C (0xff494949);
                t.card = C (0xff5c5c5c);    t.cardBorder = C (0xff2a2a2a);
                t.inset = C (0xff1f1f1f);   t.text = C (0xffeeeeee);
                t.textDim = C (0xffb4b4b4); t.knobTrack = C (0xff3b3b3b);
                t.knobBody = C (0xff676767);
                t.acc = C (0xffff9a4d);     t.blue = C (0xff55a9e6);
                t.wave = C (0xffd6d6d6);    t.frame = C (0xff151515);
                t.btn = C (0xff717171);     t.btnHover = C (0xff808080); t.btnText = C (0xff101010);
                t.radius = 2.0f; t.glowScale = 0.3f; t.titleKerning = 0.12f; t.ticks = false;
            }
            {
                auto& t = a[2];
                t.name = "Dark";
                t.fontName = "Helvetica Neue";
                t.bgTop = C (0xff0a0a0b);   t.bgBottom = C (0xff030304);
                t.card = C (0xff111214);    t.cardBorder = C (0xff373b40);
                t.inset = C (0xff050506);   t.text = C (0xffeef1f4);
                t.textDim = C (0xff868d95); t.knobTrack = C (0xff24272b);
                t.knobBody = C (0xff141518);
                t.acc = C (0xffcf7a1a);     t.blue = C (0xff2c5fa8);
                t.wave = C (0xffaeb4bb);    t.frame = C (0xff6d747c);
                t.btn = C (0xff111214);     t.btnHover = C (0xff1a1c1f); t.btnText = t.text;
                t.radius = 1.5f; t.glowScale = 0.35f; t.titleKerning = 0.22f;
            }
            {
                auto& t = a[3];
                t.name = "Colorblind";
                t.bgTop = C (0xff17181c);   t.bgBottom = C (0xff0d0e11);
                t.card = C (0xff1d1f24);    t.cardBorder = C (0xff3a3e46);
                t.inset = C (0xff121317);   t.text = C (0xfff4f4f4);
                t.textDim = C (0xff8d929c); t.knobTrack = C (0xff2c2f36);
                t.knobBody = C (0xff26282e);
                t.acc = C (0xffe69f00);     t.blue = C (0xff3a7bd5);
                t.wave = C (0xffd0d3d9);    t.frame = C (0xffe69f00);
                t.btn = C (0xff26282e);     t.btnHover = C (0xff2c2f36); t.btnText = t.text;
            }
            return a;
        }();
        return all[(size_t) juce::jlimit (0, (int) all.size() - 1, index)];
    }

    inline juce::StringArray themeNames()
    {
        juce::StringArray n;
        for (int i = 0; i < 4; ++i) n.add (themeFor (i).name);
        return n;
    }

    inline juce::Font font (const Theme& t, float size, bool bold = true)
    {
        juce::FontOptions f (size, bold ? juce::Font::bold : juce::Font::plain);
        juce::ignoreUnused (t);
       #if JUCE_MAC
        if (t.fontName[0] != 0) f = f.withName (t.fontName);
       #endif
        return juce::Font (f);
    }
}
