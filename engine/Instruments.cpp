#include "Instruments.h"
#include <tsf.h>

namespace hforge
{
namespace
{
    struct Library
    {
        std::map<juce::String, tsf*> fonts;
        std::vector<Instrument> list;
        juce::String problems;

        Library()
        {
            auto files = instrumentsFolder().findChildFiles (juce::File::findFiles, false, "*.sf2");
            files.sort();

            for (auto& file : files)
                add (file);

            if (list.empty() && problems.isEmpty())
                problems = "No .sf2 instruments in " + instrumentsFolder().getFullPathName();
        }

        void add (const juce::File& file)
        {
            // read it ourselves so folders with odd characters still work
            juce::MemoryBlock data;
            auto font = file.loadFileAsData (data) ? tsf_load_memory (data.getData(), (int) data.getSize()) : nullptr;

            if (font == nullptr)
            {
                problems << "Couldn't load " << file.getFileName() << ". ";
                return;
            }

            const auto fontName = file.getFileName();
            fonts[fontName] = font;
            std::vector<Instrument> found;

            // tsf lists presets sorted by bank then number, drum kits live in bank 128
            for (int bank = 0; bank <= 128; ++bank)
                for (int number = 0; number < 128; ++number)
                    if (tsf_get_presetindex (font, bank, number) >= 0)
                        found.push_back ({ fontName + ":" + juce::String (bank) + ":" + juce::String (number),
                                           juce::String::fromUTF8 (tsf_bank_get_presetname (font, bank, number)),
                                           fontName, bank, number });

            list.insert (list.end(), found.begin(), found.end());
        }
    };

    Library& library()
    {
        static Library l;
        return l;
    }
}

juce::File instrumentsFolder()
{
    return juce::File (juce::CharPointer_UTF8 (HFORGE_INSTRUMENTS_DIR));
}

const std::vector<Instrument>& instruments()   { return library().list; }
juce::String instrumentProblems()              { return library().problems; }

const Instrument& findInstrument (const juce::String& id)
{
    for (auto& i : instruments())
        if (i.id == id)
            return i;

    throw std::runtime_error (("No instrument called " + id).toStdString());
}

tsf* createPlayer (const Instrument& i)
{
    auto font = library().fonts.at (i.font);
    auto player = tsf_copy (font);

    if (player == nullptr || ! tsf_set_max_voices (player, 128))
        throw std::runtime_error ("Out of memory loading an instrument");

    tsf_channel_set_presetindex (player, 0, tsf_get_presetindex (player, i.bank, i.number));
    return player;
}
}
