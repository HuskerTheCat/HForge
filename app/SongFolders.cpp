#include "SongFolders.h"

SongFolders::SongFolders (const juce::File& songsFolder) : root (songsFolder), list (songsFolder.getChildFile ("folders.json"))
{
    if (! list.existsAsFile())
        return;

    const auto data = juce::JSON::parse (list);

    if (! data.isObject())
        throw std::runtime_error (("Can't read " + list.getFullPathName() + ", fix or delete it").toStdString());

    const auto* names = data["folders"].getArray();

    if (names == nullptr)
        throw std::runtime_error (("Can't read " + list.getFullPathName() + ", fix or delete it").toStdString());

    for (const auto& name : *names)
        folders.add (name.toString());

    if (auto* songs = data["songs"].getDynamicObject())
        for (const auto& entry : songs->getProperties())
            placed.set (entry.name.toString(), entry.value.toString());
}

juce::String SongFolders::folderOf (const juce::File& song) const
{
    return placed[key (song)];
}

void SongFolders::add (const juce::String& name)
{
    const auto trimmed = name.trim();

    if (trimmed.isEmpty())
        throw std::runtime_error ("A folder needs a name.");

    if (folders.contains (trimmed))
        throw std::runtime_error (("There's already a folder called " + trimmed + ".").toStdString());

    folders.add (trimmed);
    save();
}

void SongFolders::rename (const juce::String& from, const juce::String& to)
{
    requireFolder (from);
    const auto trimmed = to.trim();

    if (trimmed.isEmpty())
        throw std::runtime_error ("A folder needs a name.");

    if (trimmed != from && folders.contains (trimmed))
        throw std::runtime_error (("There's already a folder called " + trimmed + ".").toStdString());

    folders.set (folders.indexOf (from), trimmed);

    for (const auto& song : juce::StringArray (placed.getAllKeys()))
        if (placed[song] == from)
            placed.set (song, trimmed);

    save();
}

void SongFolders::remove (const juce::String& name)
{
    requireFolder (name);
    folders.removeString (name);

    for (const auto& song : juce::StringArray (placed.getAllKeys()))
        if (placed[song] == name)
            placed.remove (juce::StringRef (song));

    save();
}

void SongFolders::move (const juce::File& song, const juce::String& folder)
{
    if (folder.isEmpty())
    {
        placed.remove (juce::StringRef (key (song)));
    }
    else
    {
        requireFolder (folder);
        placed.set (key (song), folder);
    }

    save();
}

juce::String SongFolders::key (const juce::File& song) const
{
    return song.getRelativePathFrom (root).replaceCharacter ('\\', '/');
}

void SongFolders::requireFolder (const juce::String& name) const
{
    if (! folders.contains (name))
        throw std::runtime_error (("There's no folder called " + name + ".").toStdString());
}

void SongFolders::save() const
{
    juce::Array<juce::var> names;
    for (const auto& name : folders)
        names.add (name);

    auto songs = new juce::DynamicObject();
    for (const auto& song : placed.getAllKeys())
        songs->setProperty (song, placed[song]);

    auto data = new juce::DynamicObject();
    data->setProperty ("folders", names);
    data->setProperty ("songs", juce::var (songs));

    root.createDirectory();

    if (! list.replaceWithText (juce::JSON::toString (juce::var (data))))
        throw std::runtime_error (("Couldn't save " + list.getFullPathName()).toStdString());
}
