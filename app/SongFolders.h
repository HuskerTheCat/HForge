#pragma once
#include <juce_core/juce_core.h>

// Which home screen folder each song is in. The songs stay where they are on disk, this is just
// a list kept in the songs folder (folders.json). Load it, change it, and it saves itself.
class SongFolders
{
public:
    explicit SongFolders (const juce::File& songsFolder);

    const juce::StringArray& names() const  { return folders; }
    juce::String folderOf (const juce::File& song) const;   // empty when the song isn't in one

    void add (const juce::String& name);
    void rename (const juce::String& from, const juce::String& to);
    void remove (const juce::String& name);                 // its songs go back out, none are deleted
    void move (const juce::File& song, const juce::String& folder);     // empty folder takes it out

private:
    juce::String key (const juce::File& song) const;
    void requireFolder (const juce::String& name) const;
    void save() const;

    juce::File root, list;
    juce::StringArray folders;
    juce::StringPairArray placed;       // song path inside the songs folder, then its folder
};
