// The Chladni panel (the plug-in was called Unofficial Elements until version 0.3.0). Laid out at 780 x 552 units in the "gold
// sections" look of the Anamnesis plugin and scaled to the window by the Zoom menu (75% to 200%). Only the look changed in
// 0.3.0: the controls are the same parameters as before, in the same order.
//
// Drawing is split in two so the panel stays light to draw:
//   - the fixed artwork (frames, titles, labels, knob arcs, flow lines) is a child component drawn once into a stored
//     picture (redrawn only when the window opens or the zoom changes);
//   - 30 times a second only the value texts under the knobs are redrawn, and only the ones that changed.

#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <array>
#include <functional>
#include <vector>
#include "PluginProcessor.h"
#include "Controls.h"

// A text on the panel and the room it has (panel units, x only), for the check program.
struct ChFitItem
{
    juce::String what, text;
    juce::Font font;
    float x0, x1;
};

// Where a knob sits (panel units) and what it is, for the panel and the check program.
struct ChKnobSpec { const char* id; const char* label; float x, y; };

class ChladniPanel : public juce::Component, private juce::Timer
{
public:
    explicit ChladniPanel (ElementsAudioProcessor&);
    ~ChladniPanel() override;

    void paintOverChildren (juce::Graphics&) override;

    std::function<void (int)> onZoomChosen;

    // ---- for the check program ----
    juce::Component& getBackdrop() { return backdrop; }
    juce::ComboBox& getZoomMenu() { return zoomMenu; }
    static juce::Array<juce::Rectangle<int>> liveAreas();      // the areas redrawn 30 times a second (panel units)
    static std::vector<ChFitItem> fitItems();                   // every text and the room it has
    static constexpr int kNumKnobs = 17;
    static const ChKnobSpec& knobSpec (int i);
    const juce::String& getValueText (int i) const { return values[(size_t) i]; }
    void refreshTexts() { updateTexts(); }                      // what the 30-times-a-second timer does

private:
    struct Backdrop : public juce::Component
    {
        explicit Backdrop (ChladniPanel& p) : owner (p) {}
        void paint (juce::Graphics& g) override { owner.paintBackdrop (g); }
        ChladniPanel& owner;
    };

    void timerCallback() override;
    juce::String valueTextFor (int i, double v) const;
    void updateTexts();
    void paintBackdrop (juce::Graphics&);

    ElementsAudioProcessor& proc;
    AnmLookAndFeel lnf;
    Backdrop backdrop { *this };
    std::vector<std::unique_ptr<AnmKnob>> knobs;
    std::vector<std::unique_ptr<AnmSegments>> segments;
    juce::ComboBox zoomMenu;
    std::array<juce::String, (size_t) kNumKnobs> values;
};

class ElementsEditor : public juce::AudioProcessorEditor
{
public:
    explicit ElementsEditor (ElementsAudioProcessor&);
    void paint (juce::Graphics&) override;
    void resized() override;
    ChladniPanel& getPanel() { return panel; }
    void applyZoom (int zoomIndex);

private:
    ElementsAudioProcessor& proc;
    ChladniPanel panel;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ElementsEditor)
};
