#ifndef PRESET_BOX_H
#define PRESET_BOX_H // not "pragma once": some repositories hold several copies

#include <juce_audio_processors/juce_audio_processors.h>
#include <functional>

/** A preset drop-down that opens a list to search in, with favourites, instead of a plain menu.
    It is filled and read like any ComboBox; section headings become the categories.
    A click or the up and down keys load a preset while the list stays open, so presets can be tried one after the other;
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

    /** plugin: names the file with the favourites, shared by all windows of the plugin */
    explicit PresetBox(const juce::String& plugin) : favouritesFile(defaultFolder().getChildFile(plugin + " favourites.txt")) {}
    ~PresetBox() override { browser.reset(); }

    /** For boxes that show a part of the presets only: everything that can be found, and how to load it */
    std::function<juce::Array<Entry>()> allEntries;
    std::function<void(int id)> choose;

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
        // Editors that scale their contents: the list gets the same size
        const auto area = window->getLocalArea(this, getLocalBounds());
        const float scale = juce::jlimit(0.5f, 4.0f, static_cast<float>(area.getWidth()) / static_cast<float>(juce::jmax(1, getWidth())));
        browser->setTransform(juce::AffineTransform::scale(scale));
        browser->setBounds((window->getLocalBounds().toFloat() / scale).getSmallestIntegerContainer());
        browser->place((area.toFloat() / scale).toNearestInt());
        browser->toFront(false);
        browser->search.grabKeyboardFocus();
    }

    bool isBrowserOpen() const { return browser != nullptr; }
    juce::StringArray loadFavourites() const { return juce::StringArray::fromLines(favouritesFile.loadFileAsString().trim()); }

    void setFavourite(const juce::String& key, bool shouldBe)
    {
        auto keys = loadFavourites(); // read again: another window may have changed them
        keys.removeEmptyStrings();
        keys.removeString(key);
        if (shouldBe)
            keys.add(key);
        favouritesFile.getParentDirectory().createDirectory();
        favouritesFile.replaceWithText(keys.joinIntoString("\n"));
    }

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

    struct Browser : juce::Component, juce::ListBoxModel
    {
        explicit Browser(PresetBox& b) : box(b), all(b.getEntries()), favourites(b.loadFavourites())
        {
            setComponentID("presetBrowser");
            const auto back = box.findColour(juce::ComboBox::backgroundColourId).withAlpha(1.0f);
            const auto text = box.findColour(juce::ComboBox::textColourId);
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

            onlyFavourites.setButtonText("Favourites");
            onlyFavourites.setClickingTogglesState(true);
            onlyFavourites.setToggleState(box.showFavourites, juce::dontSendNotification);
            onlyFavourites.setTooltip("Show only the presets marked with a star");
            onlyFavourites.setColour(juce::TextButton::buttonColourId, back.contrasting(0.08f));
            onlyFavourites.setColour(juce::TextButton::buttonOnColourId, starColour());
            onlyFavourites.setColour(juce::TextButton::textColourOffId, text);
            onlyFavourites.setColour(juce::TextButton::textColourOnId, juce::Colours::black);
            onlyFavourites.onClick = [this] { box.showFavourites = onlyFavourites.getToggleState(); filter(); };
            addAndMakeVisible(onlyFavourites);

            list.setModel(this);
            list.setRowHeight(24);
            list.setTitle("Presets");
            list.setColour(juce::ListBox::backgroundColourId, juce::Colours::transparentBlack);
            addAndMakeVisible(list);
            filter();
        }

        ~Browser() override { search.removeKeyListener(&keys); }

        juce::Font font(float height) const { return box.getLookAndFeel().getComboBoxFont(box).withHeight(height); }
        static juce::Colour starColour() { return juce::Colour(0xffffc53d); }

        // `target` is the drop-down; the list opens below it, or above where there is more room
        void place(juce::Rectangle<int> target)
        {
            const int width = juce::jlimit(juce::jmin(240, getWidth()), juce::jmax(240, getWidth()), juce::jmax(320, target.getWidth()));
            const int below = getHeight() - target.getBottom() - 8, above = target.getY() - 8;
            const bool down = below >= juce::jmin(260, above);
            const int height = juce::jmin(juce::jmax(below, above, 120), 60 + 24 * juce::jlimit(6, 16, all.size()));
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
            onlyFavourites.setBounds(top.removeFromRight(84));
            top.removeFromRight(6);
            search.setBounds(top);
            r.removeFromTop(6);
            list.setBounds(r);
        }

        void paint(juce::Graphics& g) override
        {
            const auto back = box.findColour(juce::ComboBox::backgroundColourId).withAlpha(1.0f);
            juce::DropShadow(juce::Colours::black.withAlpha(0.6f), 14, { 0, 4 }).drawForRectangle(g, panel);
            g.setColour(back);
            g.fillRoundedRectangle(panel.toFloat(), 6.0f);
            g.setColour(box.findColour(juce::ComboBox::textColourId).withAlpha(0.3f));
            g.drawRoundedRectangle(panel.toFloat().reduced(0.5f), 6.0f, 1.0f);
            if (shown.isEmpty())
            {
                g.setColour(box.findColour(juce::ComboBox::textColourId).withAlpha(0.6f));
                g.setFont(font(13.0f));
                g.drawFittedText(onlyFavourites.getToggleState() && search.isEmpty() ? "No favourites yet. Click a star to add one." : "Nothing found",
                                 list.getBounds().reduced(10), juce::Justification::centred, 2);
            }
        }

        void mouseDown(const juce::MouseEvent& e) override
        {
            if (! panel.contains(e.getPosition()))
                close();
        }

        void filter()
        {
            shown.clear();
            const auto words = juce::StringArray::fromTokens(search.getText(), " ", "");
            for (const auto& e : all)
            {
                bool match = ! onlyFavourites.getToggleState() || favourites.contains(e.key());
                for (const auto& w : words)
                    match = match && (e.name.containsIgnoreCase(w) || e.category.containsIgnoreCase(w));
                if (match)
                    shown.add(e);
            }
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
            if (settingSelection || ! juce::isPositiveAndBelow(row, shown.size()))
                return;
            const int id = shown[row].id;
            if (box.choose)
                box.choose(id);
            else
                box.setSelectedId(id, juce::sendNotificationSync);
        }

        int getNumRows() override { return shown.size(); }
        juce::String getNameForRow(int row) override { return juce::isPositiveAndBelow(row, shown.size()) ? shown[row].name : juce::String(); }

        void paintListBoxItem(int row, juce::Graphics& g, int width, int height, bool selected) override
        {
            if (! juce::isPositiveAndBelow(row, shown.size()))
                return;
            const auto& e = shown.getReference(row);
            const auto text = box.findColour(juce::ComboBox::textColourId);
            if (selected)
            {
                g.setColour(text.withAlpha(0.16f));
                g.fillRoundedRectangle(0.0f, 1.0f, static_cast<float>(width), static_cast<float>(height) - 2.0f, 4.0f);
            }
            juce::Path star;
            star.addStar({ starWidth * 0.5f, static_cast<float>(height) * 0.5f }, 5, 3.0f, 6.5f);
            const bool marked = favourites.contains(e.key());
            g.setColour(marked ? starColour() : text.withAlpha(0.35f));
            if (marked) g.fillPath(star);
            else        g.strokePath(star, juce::PathStrokeType(1.0f));

            auto r = juce::Rectangle<int>(0, 0, width, height).withTrimmedLeft(starWidth).withTrimmedRight(8);
            if (e.category.isNotEmpty())
            {
                g.setColour(text.withAlpha(0.5f));
                g.setFont(font(11.0f));
                g.drawText(e.category, r.removeFromRight(width / 3), juce::Justification::centredRight, true);
            }
            g.setColour(text);
            g.setFont(font(13.5f));
            g.drawText(e.name, r, juce::Justification::centredLeft, true);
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
            const auto key = shown[row].key();
            box.setFavourite(key, ! favourites.contains(key));
            favourites = box.loadFavourites();
            if (onlyFavourites.getToggleState())
                filter();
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
        juce::TextButton onlyFavourites;
        juce::ListBox list;
        juce::Rectangle<int> panel;
        Keys keys { *this };
        bool settingSelection = false;
    };

    std::unique_ptr<Browser> browser;
    bool showFavourites = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PresetBox)
};

#endif
