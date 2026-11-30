#include "Samples.h"

namespace hforge
{
namespace
{
    constexpr int middleC = 60;
    const char* const soundFiles = "*.wav;*.mp3";

    // the same numbers the drum grid rows use
    const std::map<juce::String, int> drumNotes
    {
        { "kick", 36 }, { "rim", 37 }, { "snare", 38 }, { "clap", 39 }, { "closed hat", 42 }, { "low tom", 45 },
        { "open hat", 46 }, { "mid tom", 47 }, { "crash", 49 }, { "high tom", 50 }, { "ride", 51 },
    };

    struct Library
    {
        std::vector<Sample> list;
        juce::String problems;

        Library()
        {
            auto loose = samplesFolder().findChildFiles (juce::File::findFiles, false, soundFiles);
            auto folders = samplesFolder().findChildFiles (juce::File::findDirectories, false);
            loose.sort();
            folders.sort();

            for (auto& file : loose)
                list.push_back ({ "sample:" + file.getFileName(), file.getFileNameWithoutExtension(), false,
                                  { { file, middleC } } });

            for (auto& folder : folders)
                addKit (folder);
        }

        void addKit (const juce::File& folder)
        {
            Sample kit { "sample:" + folder.getFileName(), folder.getFileName(), true, {} };
            auto files = folder.findChildFiles (juce::File::findFiles, false, soundFiles);
            files.sort();

            for (auto& file : files)
            {
                const auto note = drumNotes.find (file.getFileNameWithoutExtension().toLowerCase());

                if (note == drumNotes.end())
                    problems << folder.getFileName() << "/" << file.getFileName()
                             << " isn't named after a drum (kick, snare, closed hat...). ";
                else
                    kit.sounds.push_back ({ file, note->second });
            }

            if (! kit.sounds.empty())
                list.push_back (std::move (kit));
        }
    };

    Library& library()
    {
        static Library l;
        return l;
    }
}

juce::File samplesFolder()
{
    return juce::File (juce::CharPointer_UTF8 (HFORGE_SAMPLES_DIR));
}

const std::vector<Sample>& samples()   { return library().list; }
juce::String sampleProblems()          { return library().problems; }
bool isSampleId (const juce::String& id)    { return id.startsWith ("sample:"); }

const Sample& findSample (const juce::String& id)
{
    for (auto& s : samples())
        if (s.id == id)
            return s;

    throw std::runtime_error (("No sample called " + id).toStdString());
}
}
