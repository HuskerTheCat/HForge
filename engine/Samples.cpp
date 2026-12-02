#include "Samples.h"
#include "AppFolders.h"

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

    std::unique_ptr<Library> loaded;

    Library& library()
    {
        if (loaded == nullptr)
            loaded = std::make_unique<Library>();

        return *loaded;
    }
}

juce::File samplesFolder()
{
    return appFolder ("samples");
}

// Your own sound goes in the samples folder, then the folder gets looked at again.
// No row: it's a loose file that plays across the keyboard. A row ("kick", "snare"...) puts it in "My Kit".
void addSample (const juce::File& source, const juce::String& row)
{
    if (! source.existsAsFile())
        throw std::runtime_error (("Can't find " + source.getFullPathName()).toStdString());

    if (row.isEmpty())
    {
        samplesFolder().createDirectory();
        if (! source.copyFileTo (samplesFolder().getChildFile (source.getFileName())))
            throw std::runtime_error (("Couldn't copy " + source.getFileName()).toStdString());
    }
    else
    {
        if (drumNotes.find (row) == drumNotes.end())
            throw std::runtime_error (("No drum called " + row).toStdString());

        const auto kit = samplesFolder().getChildFile ("My Kit");
        kit.createDirectory();

        // one sound per row, so the old one goes
        for (auto& old : kit.findChildFiles (juce::File::findFiles, false, row + ".*"))
            old.deleteFile();

        if (! source.copyFileTo (kit.getChildFile (row + source.getFileExtension().toLowerCase())))
            throw std::runtime_error (("Couldn't copy " + source.getFileName()).toStdString());
    }

    loaded.reset();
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
