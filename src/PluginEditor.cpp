#include "PluginEditor.h"

using namespace AnmStyle;
using Kind = AnmSegments::Kind;

namespace
{
    constexpr float kRing = 31.0f;                   // the gold range arc's radius

    // Knobs: centre (panel units), label. The order is the order of the value texts.
    constexpr ChKnobSpec kKnobs[ChladniPanel::kNumKnobs] = {
        { "bow_level",     "LEVEL",      54.5f, 110.0f }, { "bow_timbre",    "TIMBRE",   124.5f, 110.0f },
        { "contour",       "CONTOUR",   235.5f, 110.0f },
        { "blow_level",    "LEVEL",     346.5f, 110.0f }, { "blow_meta",     "META",     416.5f, 110.0f }, { "blow_timbre",   "TIMBRE",   486.5f, 110.0f },
        { "strike_level",  "LEVEL",     585.5f, 110.0f }, { "strike_meta",   "META",     655.5f, 110.0f }, { "strike_timbre", "TIMBRE",   725.5f, 110.0f },
        { "geometry",      "GEOMETRY",   60.0f, 280.0f }, { "brightness",    "BRIGHTNESS", 150.0f, 280.0f },
        { "damping",       "DAMPING",   234.0f, 280.0f }, { "position",      "POSITION", 312.0f, 280.0f },
        { "space",         "SPACE",     585.0f, 280.0f },
        { "transpose",     "TRANSPOSE", 268.5f, 450.0f }, { "fine",          "FINE",     338.5f, 450.0f },
        { "strength",      "STRENGTH",  553.0f, 450.0f } };

    // Section frames, each with its title set into the top line (at the left, 18 units in).
    struct Frame { float x, y, w, h; const char* title; };
    constexpr Frame kFrames[] = { { 14.5f,  56.5f, 150.0f, 144.0f, "BOW" },
                                  { 183.5f, 56.5f, 104.0f, 144.0f, "CONTOUR" },
                                  { 306.5f, 56.5f, 220.0f, 144.0f, "BLOW" },
                                  { 545.5f, 56.5f, 220.0f, 144.0f, "STRIKE" },
                                  { 14.5f, 226.5f, 505.0f, 144.0f, "RESONATOR" },
                                  { 538.5f, 226.5f, 227.0f, 144.0f, "SPACE" },
                                  { 14.5f, 396.5f, 184.0f, 144.0f, "INPUT" },
                                  { 217.5f, 396.5f, 268.0f, 144.0f, "PITCH" },
                                  { 504.5f, 396.5f, 261.0f, 144.0f, "STRENGTH" } };

    // Row titles (baseline y) and the room each has to the right
    struct RowSpec { const char* text; float x, y, room; };
    constexpr RowSpec kRows[] = { { "MODEL", 368.0f, 260.0f, 140.0f },
                                  { "AUDIO INPUT", 26.0f, 430.0f, 150.0f },
                                  { "PITCH SNAP", 380.0f, 430.0f, 100.0f } };

    const juce::Font& capsFont()  { static const juce::Font f = font (11.0f, false, 2.0f); return f; }
    const juce::Font& knobFont()  { static const juce::Font f = font (11.0f, false, 2.0f); return f; }
    const juce::Font& rowFont()   { static const juce::Font f = font (11.0f, false, 1.5f); return f; }
    const juce::Font& listFont()  { static const juce::Font f = font (11.0f, false, 1.2f); return f; }

    // The labels shown for a switch: the parameter's own choices in capitals (checked against the parameter).
    juce::StringArray labelsFor (const juce::String& id)
    {
        if (id == "model")        return { "MODAL RESONATOR", "STRING", "STRINGS (CHORDS)" };
        if (id == "audio_route")  return { "L = STRIKE, R = BLOW", "MONO TO STRIKE", "MONO TO BLOW" };
        if (id == "pitch_snap")   return { "OFF", "STEPS", "SEMITONES" };
        if (id == "ominous")      return { "OMINOUS VOICE" };
        if (id == "freeze")       return { "REVERB FREEZE" };
        if (id == "mono_out")     return { "MONO OUT" };
        if (id == "gate_btn")     return { "GATE" };
        if (id == "vel_strength") return { "VELOCITY > STRENGTH" };
        jassertfalse;
        return {};
    }

    struct SegSpec { const char* id; Kind kind; juce::Rectangle<int> r; };

    std::vector<SegSpec> segSpecs()
    {
        auto nat = [] (const char* id, Kind k) { return juce::roundToInt (AnmSegments::naturalWidth (labelsFor (id)[0], k)); };
        return { { "model",        Kind::List,   { 368, 263, 139, 51 } },
                 { "ominous",      Kind::Option, { 368, 322, nat ("ominous", Kind::Option), 26 } },
                 { "freeze",       Kind::Option, { 630, 255, nat ("freeze", Kind::Option), 26 } },
                 { "mono_out",     Kind::Option, { 630, 283, nat ("mono_out", Kind::Option), 26 } },
                 { "audio_route",  Kind::List,   { 26, 433, 160, 51 } },
                 { "gate_btn",     Kind::Round,  { 26, 492, nat ("gate_btn", Kind::Round), 34 } },
                 { "pitch_snap",   Kind::List,   { 380, 433, 96, 51 } },
                 { "vel_strength", Kind::Option, { 596, 437, nat ("vel_strength", Kind::Option), 26 } } };
    }

    // A path with softly rounded corners through the given points.
    juce::Path run (std::initializer_list<juce::Point<float>> pts)
    {
        juce::Path p;
        std::vector<juce::Point<float>> v (pts);
        p.startNewSubPath (v[0]);
        for (size_t i = 1; i < v.size(); ++i) p.lineTo (v[i]);
        return p.createPathWithRoundedCorners (4.0f);
    }

    void stroke (juce::Graphics& g, const juce::Path& p, bool dotted = false)
    {
        g.setColour (gold());
        if (! dotted)
        {
            g.strokePath (p, juce::PathStrokeType (0.9f));
            return;
        }
        juce::Path d;
        const float dash[2] = { 2.0f, 2.5f };
        juce::PathStrokeType (0.9f).createDashedStroke (d, p, dash, 2);
        g.fillPath (d);
    }

    void node (juce::Graphics& g, float x, float y)
    {
        g.setColour (panel());
        g.fillEllipse (x - 2.6f, y - 2.6f, 5.2f, 5.2f);
        g.setColour (gold());
        g.drawEllipse (x - 2.6f, y - 2.6f, 5.2f, 5.2f, 0.9f);
    }

    const Frame& frameOf (float x, float y)
    {
        for (const auto& f : kFrames)
            if (x >= f.x && x <= f.x + f.w && y >= f.y && y <= f.y + f.h) return f;
        return kFrames[0];
    }

    constexpr float kNodeR = 2.6f;
}


const ChKnobSpec& ChladniPanel::knobSpec (int i) { return kKnobs[i]; }

// ================================================================================================ panel

ChladniPanel::ChladniPanel (ElementsAudioProcessor& p) : proc (p)
{
    setLookAndFeel (&lnf);

    // The fixed artwork, drawn once into a stored picture
    backdrop.setBounds (0, 0, panelW, panelH);
    backdrop.setInterceptsMouseClicks (false, false);
    backdrop.setBufferedToImage (true);
    addAndMakeVisible (backdrop);

    // Header: Zoom
    for (int i = 0; i < ElementsAudioProcessor::kNumZooms; ++i)
        zoomMenu.addItem ("ZOOM " + juce::String (juce::roundToInt (ElementsAudioProcessor::kZooms[i] * 100.0f)) + "%", i + 1);
    zoomMenu.setSelectedId (proc.getZoom() + 1, juce::dontSendNotification);
    zoomMenu.setBounds (panelW - 20 - 108, 14, 108, 22);   // roomy: the text must not touch the arrow
    zoomMenu.setName ("Zoom");
    zoomMenu.onChange = [this]
    {
        const int z = zoomMenu.getSelectedId() - 1;
        if (z >= 0 && onZoomChosen) onZoomChosen (z);
    };
    addAndMakeVisible (zoomMenu);

    for (int i = 0; i < kNumKnobs; ++i)
    {
        knobs.push_back (std::make_unique<AnmKnob> (proc.apvts, kKnobs[i].id));
        auto& k = *knobs.back();
        k.setBounds (juce::roundToInt (kKnobs[i].x - kRing), juce::roundToInt (kKnobs[i].y - kRing), 62, 62);
        k.setComponentID (kKnobs[i].id);
        k.textFromValueFunction = [this, i] (double v) { return valueTextFor (i, v); };   // also the drag bubble
        addAndMakeVisible (k);
    }

    for (const auto& s : segSpecs())
    {
        auto* prm = dynamic_cast<juce::RangedAudioParameter*> (proc.apvts.getParameter (s.id));
        jassert (prm != nullptr);
        segments.push_back (std::make_unique<AnmSegments> (*prm, labelsFor (s.id), s.kind, 1.2f));
        auto& sg = *segments.back();
        sg.setBounds (s.r);
        sg.setComponentID (s.id);
        addAndMakeVisible (sg);
    }

    updateTexts();
    startTimerHz (30);
}

ChladniPanel::~ChladniPanel()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

// What each knob's value text says. The Transpose readout shows what plays: with Pitch Snap on, Transpose + Fine settled on a step.
juce::String ChladniPanel::valueTextFor (int i, double v) const
{
    const juce::String id (kKnobs[i].id);
    if (std::abs (v) < 0.005) v = 0.0;                    // never show "-0.00"
    if (id == "transpose")
    {
        const int mode = (int) proc.apvts.getRawParameterValue ("pitch_snap")->load();
        if (mode == ElementsEngine::SnapOff) return juce::String ((int) std::lround (v));
        const float total = (float) std::lround (v) + proc.apvts.getRawParameterValue ("fine")->load();
        const int st = (int) std::lround (ElementsEngine::snapPitch (total, mode));
        return st > 0 ? "+" + juce::String (st) : juce::String (st);
    }
    return juce::String (v, 2);
}

juce::Array<juce::Rectangle<int>> ChladniPanel::liveAreas()
{
    juce::Array<juce::Rectangle<int>> a;
    for (const auto& k : kKnobs)
        a.add ({ juce::roundToInt (k.x) - 40, juce::roundToInt (k.y) + 55, 80, 17 });   // the value under each knob
    return a;
}

void ChladniPanel::updateTexts()
{
    const auto areas = liveAreas();
    for (int i = 0; i < kNumKnobs; ++i)
    {
        const auto s = valueTextFor (i, (double) proc.apvts.getRawParameterValue (kKnobs[i].id)->load());
        if (s != values[(size_t) i])
        {
            values[(size_t) i] = s;
            repaint (areas[i]);
        }
    }
}

void ChladniPanel::timerCallback()
{
    updateTexts();
}

std::vector<ChFitItem> ChladniPanel::fitItems()
{
    std::vector<ChFitItem> v;
    for (const auto& f : kFrames)
        v.push_back ({ juce::String ("frame title ") + f.title, f.title, capsFont(), f.x + 18.0f, f.x + f.w - 18.0f });
    for (const auto& k : kKnobs)
    {
        const auto& f = frameOf (k.x, k.y);
        v.push_back ({ juce::String ("knob label ") + k.label, k.label, knobFont(), juce::jmax (f.x + 8.0f, k.x - 45.0f), juce::jmin (f.x + f.w - 8.0f, k.x + 45.0f) });
        v.push_back ({ juce::String ("value room ") + k.id, "-0.00", font (11.0f), k.x - 40.0f, k.x + 40.0f });
    }
    for (const auto& r : kRows)
        v.push_back ({ juce::String ("row title ") + r.text, r.text, rowFont(), r.x, r.x + r.room });
    for (const auto& s : segSpecs())
    {
        const auto labels = labelsFor (s.id);
        const float x = (float) s.r.getX(), w = (float) s.r.getWidth();
        if (s.kind == Kind::List)
        {
            const auto& f = frameOf (x + 1.0f, (float) s.r.getY() + 1.0f);
            for (const auto& l : labels)
                v.push_back ({ juce::String ("list ") + s.id + ": " + l, l, listFont(), x + 18.0f, juce::jmin (x + w, f.x + f.w - 8.0f) });
        }
        else if (s.kind == Kind::Round)
            v.push_back ({ juce::String ("round ") + s.id, labels[0], font (AnmDraw::labelSize, false, AnmDraw::labelSpacing),
                           x + 20.0f + AnmDraw::roundR + AnmDraw::roundTextGap, x + w });
        else
            v.push_back ({ juce::String ("option ") + s.id, labels[0], font (AnmDraw::labelSize, false, 1.3f), x + 17.0f, x + w });
    }
    return v;
}

// ------------------------------------------------------------------------------------------------ fixed artwork

void ChladniPanel::paintBackdrop (juce::Graphics& g)
{
    g.setColour (panel());
    g.fillRoundedRectangle (getLocalBounds().toFloat(), 12.0f);

    // Header: the title between two ornament lines
    textIn (g, titleString(), titleFont(), panelW * 0.5f, titleBaseline, goldText(), juce::Justification::centred);
    g.setColour (gold());
    g.fillRect (182.0f, 24.6f, ornamentLeftEnd - 182.0f, 0.8f);
    g.fillRect (ornamentRightStart, 24.6f, 598.0f - ornamentRightStart, 0.8f);
    g.fillEllipse (180.2f, 23.2f, 3.6f, 3.6f);
    g.fillEllipse (596.2f, 23.2f, 3.6f, 3.6f);
    textAt (g, "PARTICLEDOTS", 22.0f, 29.0f, muted(), 11.0f, juce::Justification::centredLeft, false, 2.5f);

    // Section frames
    g.setColour (gold());
    for (const auto& f : kFrames)
        g.drawRoundedRectangle (f.x, f.y, f.w, f.h, 10.0f, 0.9f);

    // The flow lines (each one true, from the firmware code: see the README). Where a line meets a section it ends in a node on
    // the section's frame.
    //  - Contour's envelope shapes the bow and the blow exciters (not the strike)
    stroke (g, run ({ { 164.5f, 110.0f }, { 183.5f, 110.0f } }));
    stroke (g, run ({ { 287.5f, 110.0f }, { 306.5f, 110.0f } }));
    //  - the three exciters are summed into the resonator
    stroke (g, run ({ { 89.5f, 200.5f }, { 89.5f, 213.5f }, { 416.5f, 213.5f } }));
    stroke (g, run ({ { 655.5f, 200.5f }, { 655.5f, 213.5f }, { 416.5f, 213.5f } }));
    stroke (g, run ({ { 416.5f, 200.5f }, { 416.5f, 226.5f } }));
    //  - the resonator goes into Space (stereo spread, then reverb)
    stroke (g, run ({ { 519.5f, 280.0f }, { 538.5f, 280.0f } }));
    //  - Pitch (Transpose + Fine, snapped) sets the resonator's frequency
    stroke (g, run ({ { 351.5f, 396.5f }, { 351.5f, 370.5f } }));
    for (auto pt : { juce::Point<float> (164.5f, 110.0f), { 183.5f, 110.0f }, { 287.5f, 110.0f }, { 306.5f, 110.0f },
                     { 89.5f, 200.5f }, { 416.5f, 200.5f }, { 655.5f, 200.5f }, { 416.5f, 226.5f },
                     { 519.5f, 280.0f }, { 538.5f, 280.0f }, { 351.5f, 396.5f }, { 351.5f, 370.5f } })
        node (g, pt.x, pt.y);
    g.setColour (gold());
    g.fillEllipse (414.5f, 211.5f, 4.0f, 4.0f);                     // where the three exciters join

    // Frame titles set into the top lines
    for (const auto& f : kFrames)
    {
        const juce::String t (f.title);
        const float tw = widthOf (t, capsFont());
        const float tx = f.x + 18.0f;
        g.setColour (panel());
        g.fillRect (tx - 6.0f, f.y - 5.0f, tw + 12.0f, 10.0f);
        textIn (g, t, capsFont(), tx, f.y + 4.0f, goldText(), juce::Justification::centredLeft);
    }

    // The knobs' range arcs (7:30 round to 4:30) with a dot at each end, and their labels
    for (const auto& k : kKnobs)
    {
        juce::Path arc;
        arc.addCentredArc (k.x, k.y, kRing, kRing, 0.0f, juce::degreesToRadians (-135.0f), juce::degreesToRadians (135.0f), true);
        g.setColour (gold());
        g.strokePath (arc, juce::PathStrokeType (0.9f));
        const float d = kRing * 0.70710678f;
        g.fillEllipse (k.x - d - 1.8f, k.y + d - 1.8f, 3.6f, 3.6f);
        g.fillEllipse (k.x + d - 1.8f, k.y + d - 1.8f, 3.6f, 3.6f);
        textIn (g, k.label, knobFont(), k.x, k.y + 52.0f, text(), juce::Justification::centred);
    }

    // Row titles
    for (const auto& r : kRows)
        textIn (g, r.text, rowFont(), r.x, r.y, goldText(), juce::Justification::centredLeft);
}

// ------------------------------------------------------------------------------------------------ live drawing

void ChladniPanel::paintOverChildren (juce::Graphics& g)
{
    for (int i = 0; i < kNumKnobs; ++i)
        textAt (g, values[(size_t) i], kKnobs[i].x, kKnobs[i].y + 67.0f, muted(), 11.0f);
}

// ================================================================================================ editor

ElementsEditor::ElementsEditor (ElementsAudioProcessor& p) : juce::AudioProcessorEditor (p), proc (p), panel (p)
{
    addAndMakeVisible (panel);
    panel.setBounds (0, 0, panelW, panelH);
    panel.onZoomChosen = [this] (int z) { applyZoom (z); };
    setResizable (false, false);
    applyZoom (proc.getZoom());
}

void ElementsEditor::applyZoom (int z)
{
    proc.setZoom (z);
    panel.getZoomMenu().setSelectedId (proc.getZoom() + 1, juce::dontSendNotification);
    const float s = ElementsAudioProcessor::kZooms[proc.getZoom()];
    setSize (juce::roundToInt ((float) panelW * s), juce::roundToInt ((float) panelH * s));
}

void ElementsEditor::paint (juce::Graphics& g)
{
    g.fillAll (window());
}

void ElementsEditor::resized()
{
    const float s = (float) getWidth() / (float) panelW;
    panel.setTransform (juce::AffineTransform::scale (s));
}
