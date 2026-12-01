#include "Loops.h"
#include "AppFolders.h"

namespace hforge
{
namespace
{
    const char* const soundFiles = "*.wav;*.mp3;*.flac;*.ogg;*.aif;*.aiff";

    struct Library
    {
        std::vector<Loop> list;

        Library()
        {
            auto files = loopsFolder().findChildFiles (juce::File::findFiles, true, soundFiles);
            files.sort();

            for (auto& file : files)
            {
                const auto path = file.getRelativePathFrom (loopsFolder()).replaceCharacter ('\\', '/');
                const auto name = file.getFileNameWithoutExtension();
                const auto parent = file.getParentDirectory();
                list.push_back ({ path, name, parent == loopsFolder() ? "Loops" : parent.getFileName(),
                                  file, bpmInName (name) });
            }
        }
    };

    Library& library()
    {
        static Library l;
        return l;
    }

    struct Preview
    {
        juce::AudioFormatManager formats;
        juce::AudioTransportSource transport;
        juce::AudioSourcePlayer player;
        std::unique_ptr<juce::AudioFormatReaderSource> source;
        bool connected = false;

        Preview() { formats.registerBasicFormats(); player.setSource (&transport); }
    };

    // Never deleted: the audio device is torn down before static destructors run, and
    // taking the player off it then would touch a device manager that's already gone.
    Preview& preview()
    {
        static auto* p = new Preview();
        return *p;
    }
}

juce::File loopsFolder()
{
    return appFolder ("loops");
}

const std::vector<Loop>& loops()   { return library().list; }

const Loop& findLoop (const juce::String& id)
{
    for (auto& l : loops())
        if (l.id == id)
            return l;

    throw std::runtime_error (("No loop called " + id).toStdString());
}

double bpmInName (const juce::String& name)
{
    const auto lower = name.toLowerCase();
    const auto at = lower.indexOf ("bpm");

    if (at < 0)
        return 0;

    int end = at;

    while (end > 0 && lower[end - 1] == ' ')
        --end;

    int start = end;

    while (start > 0 && juce::CharacterFunctions::isDigit (lower[start - 1]))
        --start;

    return lower.substring (start, end).getDoubleValue();
}

void previewLoop (te::Engine& engine, const Loop& loop)
{
    auto& p = preview();
    stopLoopPreview();
    std::unique_ptr<juce::AudioFormatReader> reader (p.formats.createReaderFor (loop.file));

    if (reader == nullptr)
        throw std::runtime_error (("Can't read " + loop.file.getFileName()).toStdString());

    const auto rate = reader->sampleRate;
    p.source = std::make_unique<juce::AudioFormatReaderSource> (reader.release(), true);
    p.transport.setSource (p.source.get(), 0, nullptr, rate);

    if (! p.connected)
    {
        engine.getDeviceManager().deviceManager.addAudioCallback (&p.player);
        p.connected = true;
    }

    p.transport.setPosition (0);
    p.transport.start();
}

void stopLoopPreview()
{
    auto& p = preview();
    p.transport.stop();
    p.transport.setSource (nullptr);
    p.source.reset();
}
}
