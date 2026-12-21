#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "Colours.h"

// Look im Stil von The One / Gain, Farben aus dem aktiven Theme
class ChopperLook : public juce::LookAndFeel_V4
{
public:
    ChopperLook();
    void setTheme (const ChopperColours::Theme* t);
    const ChopperColours::Theme& theme() const { return *th; }

    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float startAngle, float endAngle, juce::Slider&) override;
    void drawLinearSlider (juce::Graphics&, int x, int y, int w, int h, float pos, float minPos, float maxPos,
                           juce::Slider::SliderStyle, juce::Slider&) override;
    void drawComboBox (juce::Graphics&, int w, int h, bool, int, int, int, int, juce::ComboBox&) override;
    void positionComboBoxText (juce::ComboBox&, juce::Label&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override;
    juce::Font getPopupMenuFont() override;
    juce::Font getSliderPopupFont (juce::Slider&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool, bool) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool, bool) override;
    juce::Font F (float h, bool bold = true) const { return ChopperColours::font (*th, h, bold); }

private:
    const ChopperColours::Theme* th = nullptr;
};

void drawLed (juce::Graphics& g, juce::Rectangle<float> r, bool on, juce::Colour led, const ChopperColours::Theme& t);
