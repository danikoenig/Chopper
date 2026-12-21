#include "LoopBrowser.h"
#include "PluginEditor.h"

using namespace juce;

static const char* const audioTypes = "wav;aif;aiff;flac;mp3;ogg";

LoopBrowser::LoopBrowser (ChopperEditor& e) : ed (e)
{
    formats.registerBasicFormats();
    list.setRowHeight (26);
    list.getViewport()->setScrollBarThickness (7);
    list.setWantsKeyboardFocus (true);
    addAndMakeVisible (list);
    search.setTextToShowWhenEmpty ("Filter this folder", Colours::grey);
    search.setJustification (Justification::centredLeft);
    search.setIndents (8, 0);
    search.onTextChange = [this] { rebuild(); };
    addAndMakeVisible (search);
    addBtn.setTooltip ("Add a folder with loops. You can also drop a folder on the window");
    addBtn.onClick = [this]
    {
        chooser = std::make_unique<FileChooser> ("Add a loop folder");
        chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectDirectories,
                              [safe = Component::SafePointer<LoopBrowser> (this)] (const FileChooser& fc)
        { if (safe != nullptr && fc.getResult().isDirectory()) safe->addFolder (fc.getResult()); });
    };
    stopBtn.onClick = [this] { ed.proc.stopLoopPreview(); };
    backBtn.setTooltip ("Switch between the last two loops, markers included");
    backBtn.onClick = [this] { ed.proc.swapLastLoop(); ed.refreshAll(); list.repaint(); };
    for (auto* b : { &addBtn, &stopBtn, &backBtn }) addAndMakeVisible (b);
    loadRoots();
    if (roots.size() == 1) dir = roots[0];
    applyLook();
    rebuild();
    startTimerHz (20);
}

File LoopBrowser::settingsFile()
{
    auto d = File::getSpecialLocation (File::userApplicationDataDirectory).getChildFile ("Dani Koenig/CHOPPER");
    d.createDirectory();
    return d.getChildFile ("loop-folders.txt");
}
void LoopBrowser::loadRoots()
{
    StringArray l;
    settingsFile().readLines (l);
    for (auto& s : l) if (File::isAbsolutePath (s.trim())) roots.addIfNotAlreadyThere (File (s.trim()));
}
void LoopBrowser::saveRoots() const
{
    StringArray l;
    for (auto& f : roots) l.add (f.getFullPathName());
    settingsFile().replaceWithText (l.joinIntoString ("\n"));
}

void LoopBrowser::addFolder (const File& f)
{
    roots.addIfNotAlreadyThere (f);
    saveRoots();
    openDir (f);
}

void LoopBrowser::openDir (const File& f)
{
    dir = f;
    search.setText ({}, dontSendNotification);
    rebuild();
    list.scrollToEnsureRowIsOnscreen (0);
}

void LoopBrowser::rebuild()
{
    items.clear();
    const auto q = search.getText().trim().toLowerCase();
    if (dir == File())
        for (auto& r : roots) items.push_back ({ Item::folder, r, false, {} });
    else
    {
        items.push_back ({ Item::up, {}, false, {} });
        auto add = [&] (int what, Item::Type t)
        {
            auto l = dir.findChildFiles (what | File::ignoreHiddenFiles, false);
            std::sort (l.begin(), l.end(), [] (const File& a, const File& b) { return a.getFileName().compareNatural (b.getFileName()) < 0; });
            for (auto& f : l)
                if ((t == Item::folder || f.hasFileExtension (audioTypes)) && (q.isEmpty() || f.getFileName().toLowerCase().contains (q)))
                    items.push_back ({ t, f, false, {} });
        };
        add (File::findDirectories, Item::folder);
        add (File::findFiles, Item::loop);
    }
    nextInfo = 0;
    error = {};
    const ScopedValueSetter<bool> sv (quiet, true);
    list.deselectAllRows();
    list.updateContent();
    const int r = rowOf (ed.proc.loadedSource());
    if (r >= 0) list.selectRow (r);
    repaint();
}

int LoopBrowser::rowOf (const File& f) const
{
    for (int i = 0; i < (int) items.size(); ++i) if (items[(size_t) i].type == Item::loop && items[(size_t) i].file == f) return i;
    return -1;
}

void LoopBrowser::applyLook()
{
    const auto& T = ed.T();
    list.setColour (ListBox::backgroundColourId, T.inset);
    list.setColour (ListBox::outlineColourId, Colours::transparentBlack);
    search.setColour (TextEditor::backgroundColourId, T.inset);
    search.setColour (TextEditor::outlineColourId, T.cardBorder);
    search.setColour (TextEditor::focusedOutlineColourId, T.acc);
    search.setColour (TextEditor::textColourId, T.text);
    search.applyFontToAllText (ed.lnf.F (12.0f, false));
    search.applyColourToAllText (T.text);
    repaint();
}

void LoopBrowser::resized()
{
    auto r = getLocalBounds().reduced (12);
    r.removeFromTop (28);
    search.setBounds (r.removeFromTop (26));
    r.removeFromTop (8);
    auto b = r.removeFromBottom (28);
    const int w = (b.getWidth() - 12) / 3;
    addBtn.setBounds (b.removeFromLeft (w)); b.removeFromLeft (6);
    stopBtn.setBounds (b.removeFromLeft (w)); b.removeFromLeft (6);
    backBtn.setBounds (b);
    r.removeFromBottom (30);
    list.setBounds (r);
}

void LoopBrowser::paint (Graphics& g)
{
    const auto& T = ed.T();
    auto r = getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (T.card);
    g.fillRoundedRectangle (r, jmin (6.0f, T.radius));
    g.setColour (T.cardBorder);
    g.drawRoundedRectangle (r, jmin (6.0f, T.radius), 1.0f);
    g.setFont (ed.lnf.F (12.0f));
    g.setColour (T.text);
    g.drawText (dir == File() ? String ("LOOPS") : dir.getFileName(), 14, 12, getWidth() - 28, 18, Justification::centredLeft, true);
    const bool run = ed.proc.isRunning();
    g.setFont (ed.lnf.F (10.0f, false));
    g.setColour (error.isNotEmpty() ? T.acc : T.textDim);
    g.drawText (error.isNotEmpty() ? error : (run ? String ("Running: click swaps the loop in place") : String ("Click: listen.  Double-click: load")),
                14, list.getBottom() + 4, getWidth() - 28, 20, Justification::centredLeft, true);
    if (roots.isEmpty())
    {
        g.setFont (ed.lnf.F (12.0f, false));
        g.drawFittedText ("Add a folder with loops\nor drop one here", list.getBounds().reduced (20).withHeight (80), Justification::centred, 3);
    }
}

void LoopBrowser::paintListBoxItem (int row, Graphics& g, int w, int h, bool selected)
{
    if (! isPositiveAndBelow (row, (int) items.size())) return;
    const auto& T = ed.T();
    const auto& it = items[(size_t) row];
    const bool loaded = it.type == Item::loop && it.file == ed.proc.loadedSource();
    const bool playing = it.type == Item::loop && it.file == ed.proc.previewSource();
    if (selected) { g.setColour (T.acc.withAlpha (0.16f)); g.fillRect (0, 0, w, h); }
    if (loaded || playing) { g.setColour (loaded ? T.acc : T.blue); g.fillRect (0, 4, 3, h - 8); }
    g.setFont (ed.lnf.F (12.0f, it.type != Item::loop || loaded));
    g.setColour (it.type == Item::loop ? (loaded ? T.acc : (playing ? T.blue.brighter (0.4f) : T.text)) : T.textDim.brighter (0.4f));
    if (it.type == Item::up) { g.drawText ("<  Back", 10, 0, w - 20, h, Justification::centredLeft, false); return; }
    if (it.type == Item::folder)
    {
        g.drawText (it.file.getFileName(), 10, 0, w - 36, h, Justification::centredLeft, true);
        g.drawText (">", w - 22, 0, 14, h, Justification::centred, false);
        return;
    }
    g.drawText (it.file.getFileNameWithoutExtension(), 10, 0, w - 84, h, Justification::centredLeft, true);
    if (it.info.bars > 0)
    {
        g.setFont (ed.lnf.F (9.5f, false));
        g.setColour (T.textDim);
        g.drawText (String (it.info.bars) + (it.info.bars == 1 ? " bar  " : " bars  ") + String (roundToInt (it.info.bpm)), w - 78, 0, 70, h, Justification::centredRight, false);
    }
}

void LoopBrowser::selectedRowsChanged (int row) { if (! quiet && isPositiveAndBelow (row, (int) items.size()) && items[(size_t) row].type == Item::loop) clickRow (row); }

void LoopBrowser::listBoxItemClicked (int row, const MouseEvent& e)
{
    if (! isPositiveAndBelow (row, (int) items.size())) return;
    const auto it = items[(size_t) row];
    if (it.type == Item::folder && e.mods.isPopupMenu() && dir == File())
    {
        PopupMenu m;
        m.setLookAndFeel (&ed.lnf);
        m.addItem (1, "Remove from list (files stay)");
        m.showMenuAsync (PopupMenu::Options().withMousePosition(), [safe = Component::SafePointer<LoopBrowser> (this), f = it.file] (int r)
        { if (safe != nullptr && r == 1) { safe->roots.removeFirstMatchingValue (f); safe->saveRoots(); safe->rebuild(); } });
        return;
    }
    if (it.type == Item::folder) openDir (it.file);
    else if (it.type == Item::up) openDir (isRoot (dir) ? File() : dir.getParentDirectory());
}

void LoopBrowser::returnKeyPressed (int row)
{
    if (! isPositiveAndBelow (row, (int) items.size())) return;
    const auto it = items[(size_t) row];
    if (it.type == Item::loop) loadRow (row);
    else if (it.type == Item::folder) openDir (it.file);
    else openDir (isRoot (dir) ? File() : dir.getParentDirectory());
}

void LoopBrowser::clickRow (int row)
{
    const auto f = items[(size_t) row].file;
    if (ed.proc.isRunning())
    {
        if (f != ed.proc.loadedSource()) loadRow (row);   // im laufenden Pattern tauschen
        return;
    }
    error = ed.proc.previewLoop (f) ? String() : "Cannot read " + f.getFileName();
    repaint(); list.repaint();
}

void LoopBrowser::loadRow (int row)
{
    if (! isPositiveAndBelow (row, (int) items.size()) || items[(size_t) row].type != Item::loop) return;
    const auto f = items[(size_t) row].file;
    ed.proc.stopLoopPreview();
    if (f != ed.proc.loadedSource())
    {
        error = ed.proc.loadFile (f, true) ? String() : "Cannot read " + f.getFileName();
        ed.refreshAll();
    }
    repaint(); list.repaint();
}

void LoopBrowser::timerCallback()
{
    if (! isVisible()) return;
    // Takte und Tempo nach und nach lesen, damit grosse Ordner sofort aufgehen
    const auto until = Time::getMillisecondCounter() + 8;
    bool changed = false;
    while (nextInfo < (int) items.size() && Time::getMillisecondCounter() < until)
    {
        auto& it = items[(size_t) nextInfo++];
        if (it.type != Item::loop) continue;
        if (std::unique_ptr<AudioFormatReader> r { formats.createReaderFor (it.file) })
            if (r->sampleRate > 0) it.info = LoopInfo::detect ((double) r->lengthInSamples / r->sampleRate, it.file.getFileNameWithoutExtension(), ed.proc.hasHostTempo() ? ed.proc.getHostBpm() : 0.0);
        changed = true;
    }
    if (changed) list.repaint();
    const bool pv = ed.proc.previewSource() != File();
    if (stopBtn.isEnabled() != pv) { stopBtn.setEnabled (pv); list.repaint(); }
    if (backBtn.isEnabled() != ed.proc.canSwapLoop()) backBtn.setEnabled (ed.proc.canSwapLoop());
    static const Identifier runId ("run");
    const bool run = ed.proc.isRunning();
    if ((bool) getProperties().getWithDefault (runId, false) != run) { getProperties().set (runId, run); repaint(); }
}
