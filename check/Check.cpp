// ElementsCheck: runs the plugin layer and the panel without a host and without Logic. Adapted from CrossWeave's check.
//
//   1. The list of controls is exactly the one of 0.2.0 (same ids, order, versions, ranges, defaults, menu lists), so
//      saved projects and automation keep working.
//   2. Saved projects: a state saved by 0.2.0 loads with every control as saved (also into an open panel), a state from
//      before Pitch Snap existed loads, the zoom is saved and comes back, and this version's state comes back exactly.
//   3. The panel: opens at 780 x 552 (100%) and at every zoom; "CHLADNI" fits its title area (measured, and checked in the
//      drawn pixels at every zoom); every control of the plugin is on the panel and live; every text fits its place
//      (measured, and nothing is drawn outside the frames or cut off); clicks reach the controls; the value texts.
//   4. Drawing cost: the fixed artwork is a stored picture, and the 30-times-a-second update is much lighter than drawing
//      the whole panel every time.
//
// The build workflow runs it on every push and fails if any check fails.
// "--snapshot <folder>" writes pictures of the panel. "--write-golden" is not offered: the golden files come from 0.2.0.

#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "Golden.h"

#include <chrono>
#include <cmath>
#include <cstdio>
#include <memory>
#include <vector>

using namespace Golden;
using namespace AnmStyle;

static int checks = 0, failures = 0;

#define CHECK(cond, ...)                                                   \
    do {                                                                   \
        ++checks;                                                          \
        if (! (cond)) {                                                    \
            std::printf ("FAIL line %d: %s   ", __LINE__, #cond);          \
            std::printf (__VA_ARGS__);                                     \
            std::printf ("\n");                                            \
            ++failures;                                                    \
        }                                                                  \
    } while (0)

static constexpr int kNumControls = 25;

static juce::File goldenLayoutFile (const juce::File& dir) { return dir.getChildFile ("layout-0.2.0.txt"); }
static juce::File goldenStateFile (const juce::File& dir)  { return dir.getChildFile ("state-0.2.0.xml"); }

// ------------------------------------------------------------------------------------------------ 1. the control list

static void testControlList (const juce::File& goldenDir)
{
    ElementsAudioProcessor proc;
    const auto now = dumpLayout (proc);
    juce::StringArray golden;
    golden.addLines (goldenLayoutFile (goldenDir).loadFileAsString());
    golden.removeEmptyStrings();
    CHECK (golden.size() == kNumControls, "the golden control list has %d controls (%d expected)", golden.size(), kNumControls);
    CHECK (now.size() == golden.size(), "the plugin has %d controls, the 0.2.0 list has %d", now.size(), golden.size());
    int same = 0;
    for (int i = 0; i < juce::jmin (now.size(), golden.size()); ++i)
    {
        if (now[i] == golden[i]) ++same;
        else { std::printf ("  control %d differs:\n    now:    %s\n    golden: %s\n", i, now[i].toRawUTF8(), golden[i].toRawUTF8());
               CHECK (false, "control %d now [%s] golden [%s]", i, now[i].toRawUTF8(), golden[i].toRawUTF8()); }
    }
    CHECK (same == golden.size(), "every control is exactly as in 0.2.0 (same id, order, version, range, default, menu); %d of %d", same, golden.size());
    std::printf ("control list: %d of %d controls identical to 0.2.0\n", same, golden.size());
}

// ------------------------------------------------------------------------------------------------ 2. saved projects

static void loadXml (ElementsAudioProcessor& proc, const juce::XmlElement& xml)
{
    juce::MemoryBlock mb;
    juce::AudioProcessor::copyXmlToBinary (xml, mb);
    proc.setStateInformation (mb.getData(), (int) mb.getSize());
}

static void testSavedProjects (const juce::File& goldenDir)
{
    auto xml = juce::XmlDocument::parse (goldenStateFile (goldenDir));
    CHECK (xml != nullptr, "the golden 0.2.0 state can be read");
    if (xml == nullptr) return;
    {
        ElementsAudioProcessor proc;
        loadXml (proc, *xml);
        int n = 0, ok = 0;
        for (auto* c : xml->getChildIterator())
        {
            if (! c->hasTagName ("PARAM")) continue;
            ++n;
            const auto id = c->getStringAttribute ("id");
            const float expect = (float) c->getDoubleAttribute ("value");
            const float got = proc.apvts.getRawParameterValue (id)->load();
            if (std::fabs (got - expect) < 1e-4f) ++ok;
            else std::printf ("  %s: saved %.5f, loaded %.5f\n", id.toRawUTF8(), expect, got);
        }
        CHECK (n == kNumControls && ok == n, "a project saved by 0.2.0 loads with every control as saved (%d of %d)", ok, n);
        std::printf ("saved project 0.2.0: %d of %d controls loaded as saved\n", ok, n);
        CHECK (proc.getZoom() == ElementsAudioProcessor::kDefaultZoom, "... and opens at the default zoom (100%%), as it has no zoom saved");
    }
    {
        // a project from before Pitch Snap existed: no pitch_snap entry; everything else loads, Pitch Snap is Off
        auto old = std::make_unique<juce::XmlElement> (*xml);
        for (auto* c : old->getChildIterator())
            if (c->getStringAttribute ("id") == "pitch_snap") { old->removeChildElement (c, true); break; }
        ElementsAudioProcessor proc;
        loadXml (proc, *old);
        CHECK (proc.apvts.getRawParameterValue ("pitch_snap")->load() == 0.0f, "a project from before Pitch Snap loads with Pitch Snap Off");
        CHECK (std::fabs (proc.apvts.getRawParameterValue ("contour")->load() - 0.45f) < 1e-3f, "... and its other controls as saved");
    }
    {
        // this version's own state round trip, with the zoom
        ElementsAudioProcessor a, b;
        setEverything (a);
        a.setZoom (3);
        juce::MemoryBlock mb;
        a.getStateInformation (mb);
        b.setStateInformation (mb.getData(), (int) mb.getSize());
        int same = 0;
        for (auto* p : allParams (a)) if (std::fabs (realValue (p) - realValue (param (b, p->paramID.toRawUTF8()))) < 1e-4f) ++same;
        CHECK (same == kNumControls, "this version's saved state comes back exactly (%d of %d)", same, kNumControls);
        CHECK (b.getZoom() == 3, "the zoom is saved with the project and comes back (%d)", b.getZoom());
        // and this version's state still reads as the same kind of state as 0.2.0's (same tag, same PARAM entries)
        auto x = juce::AudioProcessor::getXmlFromBinary (mb.getData(), (int) mb.getSize());
        int params = 0;
        for (auto* c : x->getChildIterator()) if (c->hasTagName ("PARAM")) ++params;
        CHECK (x->hasTagName ("STATE") && params == kNumControls, "the saved state is a STATE with %d PARAM entries (%d)", kNumControls, params);
    }
}

// ------------------------------------------------------------------------------------------------ 3. the panel

static juce::Component* findById (juce::Component& c, const juce::String& id)
{
    if (c.getComponentID() == id) return &c;
    for (auto* child : c.getChildren())
        if (auto* f = findById (*child, id)) return f;
    return nullptr;
}

static void click (juce::Component& c, float x, float y)
{
    const juce::Point<float> p (x, y);
    const juce::MouseEvent e (juce::Desktop::getInstance().getMainMouseSource(), p, juce::ModifierKeys(), 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
                              &c, &c, juce::Time::getCurrentTime(), p, juce::Time::getCurrentTime(), 1, false);
    c.mouseDown (e);
    c.mouseUp (e);
}

static float brightnessAt (const juce::Image& img, float s, float x, float y)
{
    return img.getPixelAt (juce::jlimit (0, img.getWidth() - 1, (int) (x * s)), juce::jlimit (0, img.getHeight() - 1, (int) (y * s))).getBrightness();
}

// The text a choice may show is the parameter's own choice without its bracket (the brackets are grey notes on the panel).
static bool labelMatchesChoice (const juce::String&, int, const juce::String& label, const juce::String& choice)
{
    return label.equalsIgnoreCase (choice);
}

static void testPanel (const juce::File& goldenDir)
{
    using namespace AnmStyle;
    const float w = titleWidth();
    CHECK (w > 60.0f && w <= titleRight - titleLeft, "title width %.1f fits the title area (%.0f)", w, titleRight - titleLeft);
    std::printf ("title \"%s\": %.1f of %.0f panel units\n", titleString(), w, titleRight - titleLeft);

    {
        ElementsAudioProcessor proc;
        std::unique_ptr<juce::AudioProcessorEditor> edBase (proc.createEditor());
        auto* ed = dynamic_cast<ElementsEditor*> (edBase.get());
        CHECK (ed != nullptr && ed->getWidth() == panelW && ed->getHeight() == panelH, "the window is %d x %d at 100%%", ed ? ed->getWidth() : 0, ed ? ed->getHeight() : 0);
        if (ed == nullptr) return;
        auto& panel = ed->getPanel();

        // every control of the plugin is on the panel, live, and its labels are the parameter's own choices
        int found = 0;
        for (auto* p : allParams (proc))
        {
            auto* c = findById (panel, p->paramID);
            const bool ok = c != nullptr && c->isEnabled() && c->isVisible();
            CHECK (ok, "control %s is on the panel and live", p->paramID.toRawUTF8());
            if (ok) ++found;
            if (auto* seg = dynamic_cast<AnmSegments*> (c))
                if (auto* ch = dynamic_cast<juce::AudioParameterChoice*> (p))
                {
                    bool same = seg->getLabels().size() == ch->choices.size();
                    for (int i = 0; same && i < ch->choices.size(); ++i)
                        same = labelMatchesChoice (p->paramID, i, seg->getLabels()[i], ch->choices[i]);
                    CHECK (same, "%s: the switch shows the parameter's own choices", p->paramID.toRawUTF8());
                }
        }
        std::printf ("panel controls: %d of %d parameters on the panel\n", found, (int) allParams (proc).size());
        CHECK (panel.getBackdrop().getCachedComponentImage() != nullptr, "the panel's fixed artwork is stored as a picture");
        CHECK (juce::String (titleString()) == "CHLADNI", "the title reads CHLADNI");
        CHECK (panel.getZoomMenu().getNumItems() == ElementsAudioProcessor::kNumZooms, "the Zoom menu has %d sizes", panel.getZoomMenu().getNumItems());

        // clicks reach the controls
        auto list = [&] (const char* id, int rows, int row)
        {
            auto* c = findById (panel, id);
            click (*c, 20.0f, (float) c->getHeight() / (float) rows * ((float) row + 0.5f));
            CHECK ((int) realValue (param (proc, id)) == row, "clicking row %d of %s sets it", row, id);
        };
        for (int r = 0; r < 3; ++r) list ("model", 3, r);
        for (int r = 0; r < 3; ++r) list ("audio_route", 3, r);
        for (int r = 0; r < 3; ++r) list ("pitch_snap", 3, r);
        for (const char* id : { "vel_strength", "gate_btn", "freeze", "ominous", "mono_out" })
        {
            auto* c = findById (panel, id);
            const float before = realValue (param (proc, id));
            click (*c, 20.0f, (float) c->getHeight() * 0.5f);
            CHECK (realValue (param (proc, id)) == 1.0f - before, "a click flips %s", id);
            click (*c, 20.0f, (float) c->getHeight() * 0.5f);
            CHECK (realValue (param (proc, id)) == before, "a second click flips %s back", id);
        }
        setReal (param (proc, "model"), 0.0f);  setReal (param (proc, "audio_route"), 0.0f);
        setReal (param (proc, "pitch_snap"), 0.0f);

        // the value texts (as before: with Pitch Snap on, the Transpose readout shows the offset that plays)
        auto signedText = [] (int st) { return st > 0 ? "+" + juce::String (st) : juce::String (st); };
        panel.refreshTexts();
        CHECK (panel.getValueText (0) == "0.00" && panel.getValueText (2) == "1.00" && panel.getValueText (6) == "0.80" &&
               panel.getValueText (14) == "0" && panel.getValueText (15) == "0.00" && panel.getValueText (16) == "0.50",
               "default value texts: %s %s %s %s %s %s", panel.getValueText (0).toRawUTF8(), panel.getValueText (2).toRawUTF8(),
               panel.getValueText (6).toRawUTF8(), panel.getValueText (14).toRawUTF8(), panel.getValueText (15).toRawUTF8(), panel.getValueText (16).toRawUTF8());
        setReal (param (proc, "transpose"), 5.0f);
        setReal (param (proc, "fine"), 0.5f);
        setReal (param (proc, "pitch_snap"), 1.0f);
        panel.refreshTexts();
        const int expectSteps = (int) std::lround (ElementsEngine::snapPitch (5.5f, 1));
        CHECK (panel.getValueText (14) == signedText (expectSteps) && panel.getValueText (15) == "0.50",
               "Steps: Transpose shows the snapped offset, Fine stays plain (%s, %s; expected %s)", panel.getValueText (14).toRawUTF8(),
               panel.getValueText (15).toRawUTF8(), signedText (expectSteps).toRawUTF8());
        setReal (param (proc, "pitch_snap"), 2.0f);
        panel.refreshTexts();
        const int expectSemis = (int) std::lround (ElementsEngine::snapPitch (5.5f, 2));
        CHECK (panel.getValueText (14) == signedText (expectSemis), "Semitones: Transpose shows %s (%s)", signedText (expectSemis).toRawUTF8(), panel.getValueText (14).toRawUTF8());
        setReal (param (proc, "pitch_snap"), 0.0f);
        panel.refreshTexts();
        CHECK (panel.getValueText (14) == "5" && panel.getValueText (15) == "0.50", "Pitch Snap Off: plain values (%s, %s)",
               panel.getValueText (14).toRawUTF8(), panel.getValueText (15).toRawUTF8());
        auto* k = dynamic_cast<AnmKnob*> (findById (panel, "fine"));
        CHECK (k != nullptr && k->getTextFromValue (-1.25) == "-1.25", "the drag bubble shows the same kind of text as the panel (%s)",
               k ? k->getTextFromValue (-1.25).toRawUTF8() : "no knob");

        // zoom: choosing a size resizes the window and is kept
        for (int z = 0; z < ElementsAudioProcessor::kNumZooms; ++z)
        {
            panel.getZoomMenu().setSelectedId (z + 1, juce::sendNotificationSync);
            const int ew = juce::roundToInt ((float) panelW * ElementsAudioProcessor::kZooms[z]), eh = juce::roundToInt ((float) panelH * ElementsAudioProcessor::kZooms[z]);
            CHECK (ed->getWidth() == ew && ed->getHeight() == eh && proc.getZoom() == z, "Zoom %d%%: the window is %d x %d (%d x %d)",
                   juce::roundToInt (ElementsAudioProcessor::kZooms[z] * 100.0f), ed->getWidth(), ed->getHeight(), ew, eh);
        }
    }

    // a project saved by 0.2.0 loaded while the panel is open: the panel follows
    {
        ElementsAudioProcessor proc;
        std::unique_ptr<juce::AudioProcessorEditor> edBase (proc.createEditor());
        auto& panel = dynamic_cast<ElementsEditor*> (edBase.get())->getPanel();
        auto xml = juce::XmlDocument::parse (goldenStateFile (goldenDir));
        loadXml (proc, *xml);
        panel.refreshTexts();
        const int expectLoaded = (int) std::lround (ElementsEngine::snapPitch (7.0f - 0.75f, 2));
        CHECK (panel.getValueText (0) == "0.31" && panel.getValueText (2) == "0.45" && panel.getValueText (13) == "0.86" && panel.getValueText (16) == "0.64" &&
               panel.getValueText (15) == "-0.75" && panel.getValueText (14) == (expectLoaded > 0 ? "+" + juce::String (expectLoaded) : juce::String (expectLoaded)),
               "loading a saved project shows its knob values (%s, %s, %s, %s, %s, %s)", panel.getValueText (0).toRawUTF8(), panel.getValueText (2).toRawUTF8(),
               panel.getValueText (13).toRawUTF8(), panel.getValueText (16).toRawUTF8(), panel.getValueText (15).toRawUTF8(), panel.getValueText (14).toRawUTF8());
        auto seg = [&] (const char* id) { return dynamic_cast<AnmSegments*> (findById (panel, id)); };
        CHECK (seg ("model") && seg ("model")->selectedIndex() == 2, "... and its Resonator Model (Strings)");
        CHECK (seg ("audio_route") && seg ("audio_route")->selectedIndex() == 1, "... and its Audio Input (Mono to Strike)");
        CHECK (seg ("pitch_snap") && seg ("pitch_snap")->selectedIndex() == 2, "... and its Pitch Snap (Semitones)");
        CHECK (seg ("vel_strength") && seg ("vel_strength")->selectedIndex() == 0 && seg ("gate_btn") && seg ("gate_btn")->selectedIndex() == 1,
               "... and its switches (Velocity > Strength off, Gate on)");
    }

    // every text fits its place (measured)
    {
        float worst = 1.0e9f; juce::String worstWhat;
        const auto items = ChladniPanel::fitItems();
        for (const auto& it : items)
        {
            const float tw = widthOf (it.text, it.font), room = it.x1 - it.x0;
            CHECK (tw <= room, "text fits: %s needs %.1f of %.1f units", it.what.toRawUTF8(), tw, room);
            if (room - tw < worst) { worst = room - tw; worstWhat = it.what; }
        }
        std::printf ("texts: %d measured, tightest: %s with %.1f units to spare\n", (int) items.size(), worstWhat.toRawUTF8(), worst);

        // neighbouring knob labels in a row do not touch (6 units apart at least)
        float tightest = 1.0e9f;
        for (int i = 0; i < ChladniPanel::kNumKnobs; ++i)
            for (int j = i + 1; j < ChladniPanel::kNumKnobs; ++j)
            {
                const auto &a = ChladniPanel::knobSpec (i), &b = ChladniPanel::knobSpec (j);
                if (std::abs (a.y - b.y) > 1.0f) continue;
                const float fa = widthOf (a.label, font (11.0f, false, 2.0f)), fb = widthOf (b.label, font (11.0f, false, 2.0f));
                const float gap = std::abs (b.x - a.x) - (fa + fb) * 0.5f;
                CHECK (gap >= 6.0f, "labels %s and %s are %.1f units apart", a.label, b.label, gap);
                tightest = juce::jmin (tightest, gap);
            }
        std::printf ("knob labels: closest neighbours are %.1f units apart\n", tightest);
    }

    // in the drawn pixels, at every zoom
    for (int z = 0; z < ElementsAudioProcessor::kNumZooms; ++z)
    {
        const float s = ElementsAudioProcessor::kZooms[z];
        ElementsAudioProcessor proc;
        setEverything (proc);
        proc.setZoom (z);
        std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
        auto& panel = dynamic_cast<ElementsEditor*> (ed.get())->getPanel();
        panel.refreshTexts();
        const auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
        CHECK (img.isValid() && img.getWidth() == juce::roundToInt (panelW * s), "zoom %.0f%%: the panel draws (%d wide)", s * 100.0f, img.getWidth());
        // the title's gold stays inside its area, and nothing bright sits in the gaps between the title area and the ornament lines
        int spill = 0, inside = 0;
        for (int y = (int) (10 * s); y < (int) (40 * s); ++y)
        {
            for (int x = (int) std::ceil (titleLeft * s); x < (int) (titleRight * s); ++x)
                if (img.getPixelAt (x, y).getBrightness() > 0.6f) ++inside;
            for (int x = (int) std::ceil ((ornamentLeftEnd + 1.5f) * s); x < (int) ((titleLeft - 0.5f) * s); ++x)
                if (img.getPixelAt (x, y).getBrightness() > 0.6f) ++spill;
            for (int x = (int) std::ceil ((titleRight + 0.5f) * s); x < (int) ((ornamentRightStart - 1.5f) * s); ++x)
                if (img.getPixelAt (x, y).getBrightness() > 0.6f) ++spill;
        }
        CHECK (inside > 60 && spill == 0, "zoom %.0f%%: title drawn inside its area (%d lit pixels inside, %d outside)", s * 100.0f, inside, spill);
        // nothing is drawn outside the frames (left and right of them)
        int outside = 0;
        for (int y = (int) (48 * s); y < (int) (546 * s); ++y)
        {
            for (int x = 0; x < (int) (12.0f * s); ++x)          if (img.getPixelAt (x, y).getBrightness() > 0.35f) ++outside;
            for (int x = (int) ((float) (panelW - 12) * s); x < img.getWidth(); ++x) if (img.getPixelAt (x, y).getBrightness() > 0.35f) ++outside;
        }
        CHECK (outside == 0, "zoom %.0f%%: nothing drawn outside the frames (%d lit pixels)", s * 100.0f, outside);
        // no text is cut off at the edge of its switch
        int cut = 0;
        for (auto* c : panel.getChildren())
        {
            auto* sg = dynamic_cast<AnmSegments*> (c);
            if (sg == nullptr || sg->getKind() == AnmSegments::Kind::Pill || ! c->isVisible()) continue;
            const auto b = c->getBounds();
            for (int y = b.getY(); y < b.getBottom(); ++y)
                for (int dx = 1; dx <= 2; ++dx)
                    if (brightnessAt (img, s, (float) b.getRight() - (float) dx * 0.5f, (float) y) > 0.35f) ++cut;
        }
        CHECK (cut == 0, "zoom %.0f%%: no switch text is cut off at its edge (%d lit pixels)", s * 100.0f, cut);
    }
}

// ------------------------------------------------------------------------------------------------ 4. drawing cost

static void testDrawingCost()
{
    for (int z : { 1, 4 })
    {
        const float s = ElementsAudioProcessor::kZooms[z];
        ElementsAudioProcessor proc;
        proc.setZoom (z);
        std::unique_ptr<juce::AudioProcessorEditor> edBase (proc.createEditor());
        auto* ed = dynamic_cast<ElementsEditor*> (edBase.get());
        if (ed == nullptr) { CHECK (false, "the panel opens"); return; }
        juce::Image img (juce::Image::ARGB, ed->getWidth(), ed->getHeight(), true);
        juce::RectangleList<int> live;
        for (const auto& a : ChladniPanel::liveAreas())
            live.add (a.toFloat().transformedBy (juce::AffineTransform::scale (s)).getSmallestIntegerContainer());
        auto timeIt = [&] (bool liveOnly, int n)
        {
            const auto t0 = std::chrono::steady_clock::now();
            for (int i = 0; i < n; ++i)
            {
                juce::Graphics g (img);
                if (liveOnly) g.reduceClipRegion (live);
                ed->paintEntireComponent (g, true);
            }
            return std::chrono::duration<double, std::milli> (std::chrono::steady_clock::now() - t0).count() / n;
        };
        auto& backdrop = ed->getPanel().getBackdrop();
        backdrop.setBufferedToImage (false);
        timeIt (false, 3);
        const double whole = timeIt (false, 20);
        backdrop.setBufferedToImage (true);
        timeIt (true, 3);
        const double tick = timeIt (true, 60);
        std::printf ("drawing at %.0f%%: live update %.2f ms, whole panel every time %.2f ms\n", s * 100.0f, tick, whole);
        CHECK (tick < 0.6 * whole, "zoom %.0f%%: the live update (%.2f ms) is much lighter than drawing the whole panel (%.2f ms)", s * 100.0f, tick, whole);
        CHECK (tick < 6.0, "zoom %.0f%%: the live update takes %.2f ms (limit 6 ms; 30 updates a second)", s * 100.0f, tick);
    }
}

// ------------------------------------------------------------------------------------------------ pictures of the panel

static void writeSnapshots (const juce::File& dir)
{
    dir.createDirectory();
    auto shoot = [&] (juce::AudioProcessorEditor& editor, const char* name)
    {
        if (auto* e = dynamic_cast<ElementsEditor*> (&editor)) e->getPanel().refreshTexts();
        const auto image = editor.createComponentSnapshot (editor.getLocalBounds(), true, 1.0f);
        juce::PNGImageFormat png;
        juce::FileOutputStream out (dir.getChildFile (name));
        out.setPosition (0);
        out.truncate();
        png.writeImageToStream (image, out);
    };
    { ElementsAudioProcessor p; std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor()); shoot (*ed, "panel-first-load-100.png"); }
    {
        ElementsAudioProcessor p; setEverything (p);          // every setting away from its default: Pitch Snap Semitones, Strings, Mono to Strike, all switches changed ...
        std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor());
        shoot (*ed, "panel-everything-set-100.png");
        dynamic_cast<ElementsEditor*> (ed.get())->applyZoom (4);
        shoot (*ed, "panel-everything-set-200.png");
    }
    {
        ElementsAudioProcessor p;
        setReal (param (p, "transpose"), 7.0f);  setReal (param (p, "pitch_snap"), 1.0f);
        setReal (param (p, "model"), 1.0f);      setReal (param (p, "strike_level"), 0.95f);  setReal (param (p, "freeze"), 1.0f);
        p.setZoom (0);
        std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor());
        shoot (*ed, "panel-internal-1-steps-75.png");
    }
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;

    juce::File goldenDir (ELEMENTS_GOLDEN_DIR);
    for (int i = 1; i < argc; ++i)
        if (juce::String (argv[i]) == "--snapshot" && i + 1 < argc) { writeSnapshots (juce::File (argv[i + 1])); return 0; }

    testControlList (goldenDir);
    testSavedProjects (goldenDir);
    testPanel (goldenDir);
    testDrawingCost();

    std::printf ("plugin checks: %d checks, %d failed\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
