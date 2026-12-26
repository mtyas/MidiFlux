#ifndef PRESET_BOX_H
#define PRESET_BOX_H // not "pragma once": some repositories hold several copies

#include <juce_audio_processors/juce_audio_processors.h>
#include <functional>
#include <vector>

/** A preset drop-down that opens a browser instead of a plain menu: categories on the left (with all presets, the favourites,
    the last ones used and your own), a search field above, and what the chosen preset is about below.
    It is filled and read like any ComboBox; section headings become the categories.
    A click or the up and down keys load a preset while the browser stays open, so presets can be tried one after the other;
    Return, a double-click, Escape or a click outside close it. */
class PresetBox : public juce::ComboBox
{
public:
    struct Entry
    {
        juce::String name, category;
        int id = 0;
        juce::String key() const { return category + "/" + name; }
    };

    /** plugin: names the files with the favourites and the last used presets, shared by all windows of the plugin */
    explicit PresetBox(const juce::String& plugin) : favouritesFile(defaultFolder().getChildFile(plugin + " favourites.txt")) {}
    ~PresetBox() override { browser.reset(); }

    /** For boxes that show a part of the presets only: everything that can be found, and how to load it */
    std::function<juce::Array<Entry>()> allEntries;
    std::function<void(int id)> choose;
    /** Which presets are the user's own, and what can be done with those */
    std::function<bool(int id)> isOwn;
    std::function<void(int id)> remove;
    std::function<void(int id, const juce::String& newName)> rename;
    /** A line about a preset, shown while it is chosen */
    std::function<juce::String(int id)> describe;

    void showPopup() override
    {
        auto* window = findParentComponentOfClass<juce::AudioProcessorEditor>() != nullptr
                           ? static_cast<juce::Component*>(findParentComponentOfClass<juce::AudioProcessorEditor>()) : getTopLevelComponent();
        if (window == this || window == nullptr)
        {
            juce::ComboBox::showPopup();
            return;
        }
        browser = std::make_unique<Browser>(*this);
        window->addAndMakeVisible(*browser);
        // Editors that scale their contents: the browser gets the same size
        const auto area = window->getLocalArea(this, getLocalBounds());
        const float scale = juce::jlimit(0.5f, 4.0f, static_cast<float>(area.getWidth()) / static_cast<float>(juce::jmax(1, getWidth())));
        browser->setTransform(juce::AffineTransform::scale(scale));
        browser->setBounds((window->getLocalBounds().toFloat() / scale).getSmallestIntegerContainer());
        browser->place((area.toFloat() / scale).toNearestInt());
        browser->toFront(false);
        browser->search.grabKeyboardFocus();
    }

    bool isBrowserOpen() const { return browser != nullptr; }

    /** The next or previous preset (by = 1 or -1) among those that the browser was last set to show, from one end to the other */
    void step(int by)
    {
        const auto shown = getShown({});
        if (shown.isEmpty())
            return;
        int at = -1;
        for (int i = 0; i < shown.size(); ++i)
            if (shown.getReference(i).id == getSelectedId())
                at = i;
        load(shown[at < 0 ? (by > 0 ? 0 : shown.size() - 1) : (at + by + shown.size()) % shown.size()]);
    }

    /** Any other preset among those that the browser shows */
    void loadRandom()
    {
        auto shown = getShown(browser != nullptr ? browser->search.getText() : juce::String());
        for (int i = shown.size(); --i >= 0;)
            if (shown.getReference(i).id == getSelectedId())
                shown.remove(i);
        if (! shown.isEmpty())
            load(shown[juce::Random::getSystemRandom().nextInt(shown.size())]);
    }

    juce::StringArray loadFavourites() const { return readLines(favouritesFile); }

    void setFavourite(const juce::String& key, bool shouldBe)
    {
        auto keys = loadFavourites(); // read again: another window may have changed them
        keys.removeString(key);
        keys.removeString("/" + key.fromLastOccurrenceOf("/", false, false)); // from before there were categories
        if (shouldBe)
            keys.add(key);
        writeLines(favouritesFile, keys);
    }

    /** Presets that a new version of the plugin has put in another category keep their star, and their place among the last used */
    static juce::StringArray followMoved(juce::StringArray keys, const juce::Array<Entry>& all)
    {
        for (auto& key : keys)
            if (key.containsChar('/') && std::none_of(all.begin(), all.end(), [&](const Entry& e) { return e.key() == key; }))
                for (const auto& e : all)
                    if (key.endsWith("/" + e.name))
                    {
                        key = e.key();
                        break;
                    }
        return keys;
    }

    static bool isFavourite(const juce::StringArray& favourites, const Entry& e) { return favourites.contains(e.key()) || favourites.contains("/" + e.name); }

    juce::Array<Entry> getEntries()
    {
        if (allEntries)
            return allEntries();
        juce::Array<Entry> entries;
        juce::String category;
        for (juce::PopupMenu::MenuItemIterator it(*getRootMenu(), true); it.next();)
        {
            const auto& item = it.getItem();
            if (item.isSectionHeader)
                category = item.text;
            else if (item.itemID != 0)
                entries.add({ item.text, category, item.itemID });
        }
        return entries;
    }

    /** Asks for a name and a category (one of the list, or a new one), and once more before a preset is replaced.
        exists may be null. */
    static void askToSave(juce::Component& near, const juce::String& name, const juce::StringArray& categories, const juce::String& category,
                          std::function<bool(const juce::String& name, const juce::String& category)> exists,
                          std::function<void(const juce::String& name, const juce::String& category)> save)
    {
        const juce::Component::SafePointer<juce::Component> safe(&near);
        auto* window = new juce::AlertWindow("Save as a preset", {}, juce::MessageBoxIconType::NoIcon, &near);
        window->addTextEditor("name", name, "Name");
        if (! categories.isEmpty())
        {
            window->addComboBox("category", categories, "Category (choose one, or type a new one)");
            auto* box = window->getComboBoxComponent("category");
            box->setEditableText(true);
            box->setText(category.isNotEmpty() ? category : categories[0], juce::dontSendNotification);
        }
        window->addButton("Save", 1, juce::KeyPress(juce::KeyPress::returnKey));
        window->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));
        window->enterModalState(true, juce::ModalCallbackFunction::create([=](int result)
        {
            const auto chosen = juce::File::createLegalFileName(window->getTextEditorContents("name").trim());
            const auto* box = window->getComboBoxComponent("category");
            const auto where = box != nullptr ? juce::File::createLegalFileName(box->getText().trim()) : juce::String();
            if (result != 1 || safe == nullptr || chosen.isEmpty())
                return;
            if (exists == nullptr || ! exists(chosen, where))
            {
                save(chosen, where);
                return;
            }
            juce::AlertWindow::showAsync(juce::MessageBoxOptions().withIconType(juce::MessageBoxIconType::QuestionIcon).withTitle("Replace this preset?")
                                             .withMessage("There is already a preset named \"" + chosen + "\".").withButton("Replace").withButton("Cancel").withAssociatedComponent(safe),
                                         [=](int answer) { if (answer == 1 && safe != nullptr) save(chosen, where); });
        }), true);
        if (auto* editor = window->getTextEditor("name"))
            editor->grabKeyboardFocus();
    }

    juce::File favouritesFile;

private:
    static juce::File defaultFolder()
    {
        auto folder = juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory);
       #if JUCE_MAC
        folder = folder.getChildFile("Application Support");
       #endif
        return folder.getChildFile("mtyas");
    }

    static juce::StringArray readLines(const juce::File& file)
    {
        auto lines = juce::StringArray::fromLines(file.loadFileAsString().trim());
        lines.removeEmptyStrings();
        return lines;
    }

    static void writeLines(const juce::File& file, const juce::StringArray& lines)
    {
        file.getParentDirectory().createDirectory();
        file.replaceWithText(lines.joinIntoString("\n"));
    }

    juce::File recentFile() const { return favouritesFile.getSiblingFile(favouritesFile.getFileNameWithoutExtension().replace("favourites", "recent") + ".txt"); }

    void load(const Entry& e)
    {
        auto recent = readLines(recentFile());
        recent.removeString(e.key());
        recent.insert(0, e.key());
        recent.removeRange(20, recent.size());
        writeLines(recentFile(), recent);
        if (choose)
            choose(e.id);
        else
            setSelectedId(e.id, juce::sendNotificationSync);
    }

    // What the left column can be set to. Categories follow, by name
    static juce::String everything()   { return "All presets"; }
    static juce::String starred()      { return "Favourites"; }
    static juce::String lastUsed()     { return "Last used"; }
    static juce::String own()          { return "Your presets"; }

    /** The entries of the chosen section that match all words */
    juce::Array<Entry> getShown(const juce::String& searched) { return getShown(section, searched, getEntries()); }

    juce::Array<Entry> getShown(const juce::String& which, const juce::String& searched, const juce::Array<Entry>& all) const
    {
        juce::Array<Entry> shown;
        const auto words = juce::StringArray::fromTokens(searched, " ", "");
        const auto matches = [&](const Entry& e)
        {
            for (const auto& w : words)
                if (! (e.name.containsIgnoreCase(w) || e.category.containsIgnoreCase(w) || (describe && describe(e.id).containsIgnoreCase(w))))
                    return false;
            return true;
        };
        if (which == lastUsed())
        {
            for (const auto& key : followMoved(readLines(recentFile()), all))
                for (const auto& e : all)
                    if (e.key() == key && matches(e))
                        shown.add(e);
            return shown;
        }
        const auto favourites = which == starred() ? followMoved(loadFavourites(), all) : juce::StringArray();
        for (const auto& e : all)
            if ((which == everything() || (which == starred() ? isFavourite(favourites, e) : which == own() ? isOwn && isOwn(e.id) : e.category == which)) && matches(e))
                shown.add(e);
        return shown;
    }

    struct Browser : juce::Component, juce::ListBoxModel
    {
        explicit Browser(PresetBox& b) : box(b), all(b.getEntries()), favourites(followMoved(b.loadFavourites(), all))
        {
            setComponentID("presetBrowser");
            const auto back = getBack();
            const auto text = getText();
            search.setComponentID("presetSearch");
            search.setTextToShowWhenEmpty("Search presets", text.withMultipliedAlpha(0.5f));
            search.setColour(juce::TextEditor::backgroundColourId, back.contrasting(0.08f));
            search.setColour(juce::TextEditor::textColourId, text);
            search.setColour(juce::TextEditor::outlineColourId, text.withAlpha(0.25f));
            search.setColour(juce::TextEditor::focusedOutlineColourId, text.withAlpha(0.6f));
            search.setFont(font(14.0f));
            search.setIndents(8, 5);
            search.setTitle("Search presets");
            search.onTextChange = [this] { filter(); };
            search.onEscapeKey = [this] { close(); };
            search.onReturnKey = [this]
            {
                if (list.getSelectedRow() < 0 && ! shown.isEmpty())
                    list.selectRow(0);
                close();
            };
            search.addKeyListener(&keys);
            addAndMakeVisible(search);

            random.setComponentID("presetRandom");
            random.setButtonText("Random");
            random.setTooltip("Load any of the presets shown");
            random.setColour(juce::TextButton::buttonColourId, back.contrasting(0.08f));
            random.setColour(juce::TextButton::textColourOffId, text);
            random.onClick = [this] { box.loadRandom(); showSelected(); repaint(); };
            random.setWantsKeyboardFocus(false);
            addAndMakeVisible(random);

            for (const auto& name : { everything(), starred(), lastUsed(), own() })
                if (name != own() || (box.isOwn && std::any_of(all.begin(), all.end(), [&](const Entry& e) { return box.isOwn(e.id); })))
                    sections.names.add(name);
            sections.fixed = sections.names.size();
            for (const auto& e : all)
                if (e.category.isNotEmpty())
                    sections.names.addIfNotAlreadyThere(e.category);
            if (! sections.names.contains(box.section))
                box.section = everything();
            sectionList.setComponentID("presetSections");
            sectionList.setTitle("Categories");
            sectionList.setModel(&sections);
            sectionList.setRowHeight(22);
            list.setComponentID("presetList");
            list.setTitle("Presets");
            list.setModel(this);
            list.setRowHeight(24);
            for (auto* l : { &sectionList, &list })
            {
                l->setColour(juce::ListBox::backgroundColourId, juce::Colours::transparentBlack);
                addAndMakeVisible(l);
            }
            countSections();
            sectionList.selectRow(sections.names.indexOf(box.section));
            filter();
        }

        ~Browser() override
        {
            search.removeKeyListener(&keys);
            sectionList.setModel(nullptr);
            list.setModel(nullptr);
        }

        juce::Colour getBack() const { return box.findColour(juce::ComboBox::backgroundColourId).withAlpha(1.0f); }
        juce::Colour getText() const { return box.findColour(juce::ComboBox::textColourId); }
        juce::Font font(float height) const { return box.getLookAndFeel().getComboBoxFont(box).withHeight(height); }
        static juce::Colour starColour() { return juce::Colour(0xffffc53d); }
        static void fillStar(juce::Graphics& g, float x, float y, juce::Colour colour, bool filled)
        {
            juce::Path star;
            star.addStar({ x, y }, 5, 3.0f, 6.5f);
            g.setColour(colour);
            if (filled) g.fillPath(star);
            else        g.strokePath(star, juce::PathStrokeType(1.0f));
        }

        // `target` is the drop-down; the browser opens below it, or above where there is more room
        void place(juce::Rectangle<int> target)
        {
            const int width = juce::jmin(getWidth(), juce::jmax(480, target.getWidth()));
            const int below = getHeight() - target.getBottom() - 8, above = target.getY() - 8;
            const bool down = below >= juce::jmin(300, above);
            const int rows = juce::jmax(6, all.size(), (sections.names.size() * 22 + 23) / 24);
            const int height = juce::jmin(juce::jmax(below, above, 120), 82 + 24 * juce::jmin(rows, 17));
            panel = { juce::jlimit(0, juce::jmax(0, getWidth() - width), target.getCentreX() - width / 2),
                      down ? target.getBottom() + 3 : target.getY() - 3 - height, width, height };
            panel = panel.constrainedWithin(getLocalBounds());
            resized();
            showSelected();
        }

        void resized() override
        {
            auto r = panel.reduced(8);
            auto top = r.removeFromTop(28);
            random.setBounds(top.removeFromRight(72));
            top.removeFromRight(6);
            search.setBounds(top);
            r.removeFromTop(6);
            footer = r.removeFromBottom(20);
            r.removeFromBottom(2);
            sectionList.setBounds(r.removeFromLeft(juce::jmin(150, r.getWidth() / 3)));
            r.removeFromLeft(9);
            list.setBounds(r);
        }

        void paint(juce::Graphics& g) override
        {
            const auto text = getText();
            juce::DropShadow(juce::Colours::black.withAlpha(0.6f), 14, { 0, 4 }).drawForRectangle(g, panel);
            g.setColour(getBack());
            g.fillRoundedRectangle(panel.toFloat(), 6.0f);
            g.setColour(text.withAlpha(0.3f));
            g.drawRoundedRectangle(panel.toFloat().reduced(0.5f), 6.0f, 1.0f);
            g.setColour(text.withAlpha(0.14f));
            g.fillRect(sectionList.getRight() + 4, sectionList.getY(), 1, sectionList.getHeight());
            g.fillRect(panel.getX() + 8, footer.getY() - 1, panel.getWidth() - 16, 1);

            const int row = list.getSelectedRow();
            const auto count = juce::String(shown.size()) + (shown.size() == 1 ? " preset" : " presets");
            auto line = footer.withTrimmedTop(3);
            g.setFont(font(12.0f));
            g.setColour(text.withAlpha(0.5f));
            g.drawText(count, line.removeFromRight(80), juce::Justification::centredRight, false);
            g.setColour(text.withAlpha(0.75f));
            if (box.describe && juce::isPositiveAndBelow(row, shown.size()))
                g.drawText(box.describe(shown[row].id), line, juce::Justification::centredLeft, true);

            if (shown.isEmpty())
            {
                g.setColour(text.withAlpha(0.6f));
                g.setFont(font(13.0f));
                g.drawFittedText(search.isEmpty() && box.section == starred() ? "No favourites yet. Click a star to add one."
                                 : search.isEmpty() && box.section == lastUsed() ? "Presets that you load from here are listed here." : "Nothing found",
                                 list.getBounds().reduced(10), juce::Justification::centred, 2);
            }
        }

        void mouseDown(const juce::MouseEvent& e) override
        {
            if (! panel.contains(e.getPosition()))
                close();
        }

        void countSections()
        {
            sections.counts.clear();
            for (const auto& name : sections.names)
                sections.counts.add(box.getShown(name, search.getText(), all).size());
            sectionList.repaint();
        }

        void filter()
        {
            shown = box.getShown(box.section, search.getText(), all);
            countSections();
            list.updateContent();
            showSelected();
            list.repaint();
            repaint();
        }

        // Marks the preset that is loaded, without loading it again
        void showSelected()
        {
            const juce::ScopedValueSetter<bool> quiet(settingSelection, true);
            list.deselectAllRows();
            for (int i = 0; i < shown.size(); ++i)
                if (shown.getReference(i).id == box.getSelectedId())
                    list.selectRow(i);
        }

        void selectedRowsChanged(int row) override
        {
            repaint(footer.expanded(0, 2));
            if (! settingSelection && juce::isPositiveAndBelow(row, shown.size()))
                box.load(shown[row]);
        }

        int getNumRows() override { return shown.size(); }
        juce::String getNameForRow(int row) override { return juce::isPositiveAndBelow(row, shown.size()) ? shown[row].name : juce::String(); }
        juce::String getTooltipForRow(int row) override
        {
            return juce::isPositiveAndBelow(row, shown.size()) && isEditable(row) ? "Right-click to rename or delete it" : juce::String();
        }

        bool isEditable(int row) const { return box.isOwn && box.isOwn(shown[row].id) && (box.remove || box.rename); }

        void drawBar(juce::Graphics& g, int width, int height) const
        {
            g.setColour(getText().withAlpha(0.16f));
            g.fillRoundedRectangle(0.0f, 1.0f, static_cast<float>(width), static_cast<float>(height) - 2.0f, 4.0f);
        }

        void paintListBoxItem(int row, juce::Graphics& g, int width, int height, bool selected) override
        {
            if (! juce::isPositiveAndBelow(row, shown.size()))
                return;
            const auto& e = shown.getReference(row);
            const auto text = getText();
            if (selected)
                drawBar(g, width, height);
            const bool marked = isFavourite(favourites, e);
            fillStar(g, starWidth * 0.5f, static_cast<float>(height) * 0.5f, marked ? starColour() : text.withAlpha(0.35f), marked);

            auto r = juce::Rectangle<int>(0, 0, width, height).withTrimmedLeft(starWidth).withTrimmedRight(8);
            if (e.category.isNotEmpty() && box.section != e.category)
            {
                g.setColour(text.withAlpha(0.5f));
                g.setFont(font(11.0f));
                g.drawText(e.category, r.removeFromRight(width / 3), juce::Justification::centredRight, true);
            }
            g.setColour(text);
            g.setFont(font(13.5f));
            g.drawText(e.name, r, juce::Justification::centredLeft, true);
        }

        void listBoxItemClicked(int row, const juce::MouseEvent& e) override
        {
            if (! e.mods.isPopupMenu() || ! juce::isPositiveAndBelow(row, shown.size()) || ! isEditable(row))
                return;
            const juce::Component::SafePointer<Browser> safe(this);
            const auto entry = shown[row];
            juce::PopupMenu menu;
            if (box.rename)
                menu.addItem(juce::String::fromUTF8("Rename\xe2\x80\xa6"), [safe, entry] { if (safe != nullptr) safe->askForName(entry); });
            if (box.remove)
                menu.addItem("Delete", [safe, entry] { if (safe != nullptr) safe->askToDelete(entry); });
            menu.showMenuAsync(juce::PopupMenu::Options().withMousePosition().withParentComponent(getTopLevelComponent()));
        }

        void askForName(const Entry& entry)
        {
            const juce::Component::SafePointer<Browser> safe(this);
            auto* window = new juce::AlertWindow("Rename the preset", {}, juce::MessageBoxIconType::NoIcon, this);
            window->addTextEditor("name", entry.name);
            window->addButton("Rename", 1, juce::KeyPress(juce::KeyPress::returnKey));
            window->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));
            window->enterModalState(true, juce::ModalCallbackFunction::create([safe, entry, window](int result)
            {
                const auto name = juce::File::createLegalFileName(window->getTextEditorContents("name").trim());
                if (result != 1 || safe == nullptr || name.isEmpty() || name == entry.name)
                    return;
                const bool marked = isFavourite(safe->favourites, entry);
                safe->box.rename(entry.id, name);
                if (marked)
                {
                    safe->box.setFavourite(entry.key(), false);
                    safe->box.setFavourite(Entry { name, entry.category, 0 }.key(), true);
                }
                safe->reload();
            }), true);
        }

        void askToDelete(const Entry& entry)
        {
            const juce::Component::SafePointer<Browser> safe(this);
            juce::AlertWindow::showAsync(juce::MessageBoxOptions().withIconType(juce::MessageBoxIconType::QuestionIcon).withTitle("Delete this preset?")
                                             .withMessage("\"" + entry.name + "\" goes to the bin.").withButton("Delete").withButton("Cancel").withAssociatedComponent(this),
                                         [safe, entry](int result)
                                         {
                                             if (result != 1 || safe == nullptr)
                                                 return;
                                             safe->box.remove(entry.id);
                                             safe->box.setFavourite(entry.key(), false);
                                             safe->reload();
                                         });
        }

        void reload()
        {
            all = box.getEntries();
            favourites = box.loadFavourites();
            filter();
        }

        // The star must not load the preset, so it is caught before the row is selected
        struct Row : juce::Component
        {
            Row(Browser& b) : browser(b) { setInterceptsMouseClicks(true, false); }
            bool hitTest(int x, int) override { return x < starWidth; }
            void mouseUp(const juce::MouseEvent&) override { browser.toggleFavourite(row); }
            Browser& browser;
            int row = 0;
        };

        juce::Component* refreshComponentForRow(int row, bool, juce::Component* existing) override
        {
            auto* r = static_cast<Row*>(existing);
            if (r == nullptr)
                r = new Row(*this);
            r->row = row;
            return r;
        }

        void toggleFavourite(int row)
        {
            if (! juce::isPositiveAndBelow(row, shown.size()))
                return;
            const auto e = shown[row];
            box.setFavourite(e.key(), ! isFavourite(favourites, e));
            favourites = box.loadFavourites();
            if (box.section == starred())
                filter();
            countSections();
            list.repaint();
        }

        void listBoxItemDoubleClicked(int, const juce::MouseEvent&) override { close(); }

        void close()
        {
            juce::Component::SafePointer<PresetBox> safe(&box);
            setVisible(false);
            // Not from inside one of its own callbacks
            juce::MessageManager::callAsync([safe, me = juce::Component::SafePointer<Browser>(this)]
            {
                if (safe == nullptr || me == nullptr || safe->browser.get() != me.getComponent())
                    return;
                safe->browser.reset();
                safe->hidePopup(); // tells the drop-down that it is closed
            });
        }

        /** The column on the left */
        struct Sections : juce::ListBoxModel
        {
            explicit Sections(Browser& b) : browser(b) {}
            int getNumRows() override { return names.size(); }
            juce::String getNameForRow(int row) override { return names[row]; }
            void paintListBoxItem(int row, juce::Graphics& g, int width, int height, bool selected) override
            {
                if (! juce::isPositiveAndBelow(row, names.size()))
                    return;
                const auto text = browser.getText();
                if (selected)
                    browser.drawBar(g, width, height);
                if (row == fixed && fixed > 0)
                {
                    g.setColour(text.withAlpha(0.14f));
                    g.fillRect(4, 0, width - 8, 1);
                }
                const bool some = counts[row] > 0;
                auto r = juce::Rectangle<int>(width, height).withTrimmedLeft(8).withTrimmedRight(6);
                g.setFont(browser.font(11.0f));
                g.setColour(text.withAlpha(some ? 0.5f : 0.3f));
                g.drawText(juce::String(counts[row]), r.removeFromRight(26), juce::Justification::centredRight, false);
                g.setFont(browser.font(13.0f));
                g.setColour(text.withAlpha(some || selected ? 1.0f : 0.45f));
                g.drawText(names[row], r, juce::Justification::centredLeft, true);
            }
            void selectedRowsChanged(int row) override
            {
                if (! juce::isPositiveAndBelow(row, names.size()) || browser.box.section == names[row])
                    return;
                browser.box.section = names[row];
                browser.filter();
            }
            Browser& browser;
            juce::StringArray names;
            juce::Array<int> counts;
            int fixed = 0;
        };

        struct Keys : juce::KeyListener
        {
            explicit Keys(Browser& b) : browser(b) {}
            bool keyPressed(const juce::KeyPress& key, juce::Component*) override
            {
                const int step = key == juce::KeyPress::downKey ? 1 : key == juce::KeyPress::upKey ? -1 : 0;
                if (step == 0 || browser.shown.isEmpty())
                    return step != 0;
                const int row = browser.list.getSelectedRow();
                browser.list.selectRow(juce::jlimit(0, browser.shown.size() - 1, row < 0 ? (step > 0 ? 0 : browser.shown.size() - 1) : row + step));
                return true;
            }
            Browser& browser;
        };

        static constexpr int starWidth = 24;
        PresetBox& box;
        juce::Array<Entry> all, shown;
        juce::StringArray favourites;
        juce::TextEditor search;
        juce::TextButton random;
        Sections sections { *this };
        juce::ListBox sectionList, list;
        juce::Rectangle<int> panel, footer;
        Keys keys { *this };
        bool settingSelection = false;
    };

    std::unique_ptr<Browser> browser;
    juce::String section { everything() };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PresetBox)
};

#endif
