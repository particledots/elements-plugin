// The control list and a saved state, written from the code of version 0.2.0 (before the restyle) and compared by ElementsCheck.
// Used by Check.cpp and by the one-off program that wrote the golden files from the unmodified 0.2.0 sources.
#pragma once

#include <cmath>
#include <cstdio>
#include <juce_audio_processors/juce_audio_processors.h>

namespace Golden
{
    template <typename Proc>
    std::vector<juce::RangedAudioParameter*> allParams (Proc& proc)
    {
        std::vector<juce::RangedAudioParameter*> v;
        for (auto* base : proc.getParameters())
            if (auto* p = dynamic_cast<juce::RangedAudioParameter*> (base))
                v.push_back (p);
        return v;
    }

    template <typename Proc>
    juce::RangedAudioParameter* param (Proc& proc, const char* id)
    {
        auto* p = dynamic_cast<juce::RangedAudioParameter*> (proc.apvts.getParameter (id));
        jassert (p != nullptr);
        return p;
    }

    inline float realValue (juce::RangedAudioParameter* p) { return p->convertFrom0to1 (p->getValue()); }
    inline void setReal (juce::RangedAudioParameter* p, float v) { p->setValueNotifyingHost (p->convertTo0to1 (v)); }

    template <typename Proc>
    juce::StringArray dumpLayout (Proc& proc)
    {
        juce::StringArray out;
        for (auto* p : allParams (proc))
        {
            const char* type = dynamic_cast<juce::AudioParameterChoice*> (p) ? "choice"
                             : dynamic_cast<juce::AudioParameterBool*> (p)   ? "bool"
                             : dynamic_cast<juce::AudioParameterInt*> (p)    ? "int" : "float";
            const auto range = p->getNormalisableRange();
            juce::String line;
            line << p->paramID << "|" << p->getName (100) << "|v" << p->getVersionHint() << "|" << type
                 << "|" << juce::String::formatted ("%.6g %.6g %.6g %.6g", range.start + 0.0f, range.end + 0.0f, range.interval + 0.0f, range.skew + 0.0f)
                 << "|default " << juce::String::formatted ("%.6g", std::round (p->convertFrom0to1 (p->getDefaultValue()) * 1.0e4f) / 1.0e4f + 0.0f);
            if (auto* c = dynamic_cast<juce::AudioParameterChoice*> (p))
                line << "|" << c->choices.joinIntoString (";");
            out.add (line);
        }
        return out;
    }

    // Every control set away from its default (so loading the state shows every control)
    template <typename Proc>
    void setEverything (Proc& p)
    {
        const char* ids[17] = { "contour", "bow_level", "bow_timbre", "blow_level", "blow_meta", "blow_timbre", "strike_level", "strike_meta",
                                "strike_timbre", "geometry", "brightness", "damping", "position", "space", "strength", "transpose", "fine" };
        const float v[17] = { 0.45f, 0.31f, 0.62f, 0.27f, 0.83f, 0.14f, 0.66f, 0.38f, 0.91f, 0.57f, 0.72f, 0.33f, 0.48f, 0.86f, 0.64f, 7.0f, -0.75f };
        for (int i = 0; i < 17; ++i) setReal (param (p, ids[i]), v[i]);
        setReal (param (p, "pitch_snap"), 2.0f);  setReal (param (p, "model"), 2.0f);   setReal (param (p, "audio_route"), 1.0f);
        setReal (param (p, "vel_strength"), 0.0f); setReal (param (p, "gate_btn"), 1.0f); setReal (param (p, "freeze"), 1.0f);
        setReal (param (p, "ominous"), 1.0f);      setReal (param (p, "mono_out"), 1.0f);
    }

    template <typename Proc>
    void writeGoldenFiles (const juce::File& dir)
    {
        dir.createDirectory();
        Proc proc;
        dir.getChildFile ("layout-0.2.0.txt").replaceWithText (dumpLayout (proc).joinIntoString ("\n") + "\n");
        setEverything (proc);
        juce::MemoryBlock mb;
        proc.getStateInformation (mb);
        if (auto xml = proc.getXmlFromBinary (mb.getData(), (int) mb.getSize()))
            dir.getChildFile ("state-0.2.0.xml").replaceWithText (xml->toString());
        std::printf ("golden files written to %s\n", dir.getFullPathName().toRawUTF8());
    }
}
