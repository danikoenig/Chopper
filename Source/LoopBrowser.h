#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include "LoopInfo.h"

class ChopperEditor;

// Aufklappbare Seitenleiste: eigene Loop-Ordner, Klick zum Vorhoeren.
// Laeuft der Sequencer, tauscht ein Klick den Loop im laufenden Pattern.
class LoopBrowser : public juce::Component, private juce::ListBoxModel, private juce::Timer
{
public:
    explicit LoopBrowser (ChopperEditor& e);
    void paint (juce::Graphics&) override;
    void resized() override;
    void applyLook();
    void addFolder (const juce::File& dir);
    void openDir (const juce::File& dir);
    void rebuild();
    void clickRow (int row);
    void loadRow (int row);
    int rowOf (const juce::File& f) const;
    static juce::File settingsFile();

private:
    struct Item { enum Type { up, folder, loop } type; juce::File file; bool known = false; LoopInfo info; };
    int getNumRows() override { return (int) items.size(); }
    void paintListBoxItem (int row, juce::Graphics&, int w, int h, bool selected) override;
    void selectedRowsChanged (int row) override;
    void listBoxItemClicked (int row, const juce::MouseEvent&) override;
    void listBoxItemDoubleClicked (int row, const juce::MouseEvent&) override { loadRow (row); }
    void returnKeyPressed (int row) override;
    void timerCallback() override;
    void loadRoots();
    void saveRoots() const;
    bool isRoot (const juce::File& f) const { return roots.contains (f); }

    ChopperEditor& ed;
    juce::Array<juce::File> roots;
    juce::File dir;                     // leer = Liste der eigenen Ordner
    std::vector<Item> items;
    juce::ListBox list { "Loops", this };
    juce::TextEditor search;
    juce::TextButton addBtn { "+ FOLDER" }, stopBtn { "STOP" }, backBtn { "A / B" };
    std::unique_ptr<juce::FileChooser> chooser;
    juce::AudioFormatManager formats;
    juce::String error;
    bool quiet = false;
    int nextInfo = 0;
};
