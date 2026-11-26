#pragma once
// Controls for screen-reader use (A137), taken from the user's HS2 Port (plugin/Source: ReviewText.h,
// KeyboardChoice.h, AccessibleToggle.h, PluginEditor's Section and PatchListBox), which follow OnjLouis's Sound
// Canvas Bridge (MIT licence). The rules: stock JUCE widgets, each with a title, a description and a place in the
// Tab order; visible labels hidden from accessibility, so nothing is read twice; information as text a screen reader
// reads in its normal way (a read-only text box), not painted.
#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>

namespace tsr {

// A read-only, multi-line text box a screen reader reviews line by line with the caret (status, file lists, paths).
// Tab moves on; Escape is left to the window (it closes the settings).
class ReviewText final : public juce::TextEditor {
    class TextAccess final : public juce::AccessibilityTextInterface {
    public:
        explicit TextAccess(ReviewText& view) : editor_(view) {}
        bool isDisplayingProtectedText() const override { return false; }
        bool isReadOnly() const override { return true; }
        int getTotalNumCharacters() const override { return editor_.getText().length(); }
        juce::Range<int> getSelection() const override { return editor_.getHighlightedRegion(); }
        void setSelection(juce::Range<int> range) override { editor_.setHighlightedRegion(range); }
        juce::String getText(juce::Range<int> range) const override { return editor_.getTextInRange(range); }
        void setText(const juce::String&) override {}
        int getTextInsertionOffset() const override { return editor_.getCaretPosition(); }
        juce::RectangleList<int> getTextBounds(juce::Range<int> range) const override {
            juce::RectangleList<int> result;
            for (const auto& r : editor_.getTextBounds(range)) result.add(editor_.localAreaToGlobal(r));
            return result;
        }
        int getOffsetAtPoint(juce::Point<int> point) const override {
            return editor_.getTextIndexAt(editor_.getLocalPoint(nullptr, point));
        }

    private:
        ReviewText& editor_;
    };

public:
    ReviewText() {
        setMultiLine(true, true);
        setReadOnly(true);
        setCaretVisible(true);  // so a screen reader can review it
        setScrollbarsShown(true);
        setTabKeyUsedAsCharacter(false);
        setWantsKeyboardFocus(true);
    }
    // New text, keeping the caret where it was (a screen reader reading it is not thrown back to the start).
    void refreshText(const juce::String& text) {
        if (getText() == text) return;
        const auto at = getCaretPosition();
        setText(text, false);
        setCaretPosition(juce::jmin(at, getTotalNumChars()));
    }
    bool keyPressed(const juce::KeyPress& key) override {
        if (key.isKeyCode(juce::KeyPress::escapeKey)) return false;
        const auto mods = key.getModifiers();
        if (mods.isCtrlDown()) return TextEditor::keyPressed(key);
        const bool sel = mods.isShiftDown();
        const auto code = key.getKeyCode();
        if (code == juce::KeyPress::upKey) return mods.isCommandDown() ? moveCaretToTop(sel) : moveCaretUp(sel);
        if (code == juce::KeyPress::downKey) return mods.isCommandDown() ? moveCaretToEnd(sel) : moveCaretDown(sel);
        if (code == juce::KeyPress::leftKey)
            return mods.isCommandDown() ? moveCaretToStartOfLine(sel) : moveCaretLeft(mods.isAltDown(), sel);
        if (code == juce::KeyPress::rightKey)
            return mods.isCommandDown() ? moveCaretToEndOfLine(sel) : moveCaretRight(mods.isAltDown(), sel);
        if (code == juce::KeyPress::homeKey) return moveCaretToTop(sel);
        if (code == juce::KeyPress::endKey) return moveCaretToEnd(sel);
        if (code == juce::KeyPress::pageUpKey) return pageUp(sel);
        if (code == juce::KeyPress::pageDownKey) return pageDown(sel);
        return TextEditor::keyPressed(key);
    }
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override {
        return std::make_unique<juce::AccessibilityHandler>(
            *this, juce::AccessibilityRole::editableText, juce::AccessibilityActions{},
            juce::AccessibilityHandler::Interfaces{std::make_unique<TextAccess>(*this)});
    }
};

// A combo box whose arrow keys, Page Up / Down, Home and End change the choice at once (JUCE's opens nothing and
// moves nothing a screen reader follows); Enter opens the list.
class KeyboardChoice : public juce::ComboBox {
public:
    bool keyPressed(const juce::KeyPress& key) override {
        using Key = juce::KeyPress;
        if (!isEnabled() || key.getModifiers().isAnyModifierKeyDown()) return false;
        const int code = key.getKeyCode();
        int next = getSelectedItemIndex();
        if (code == Key::upKey || code == Key::leftKey) --next;
        else if (code == Key::downKey || code == Key::rightKey) ++next;
        else if (code == Key::pageUpKey) next -= 10;
        else if (code == Key::pageDownKey) next += 10;
        else if (code == Key::homeKey) next = 0;
        else if (code == Key::endKey) next = getNumItems() - 1;
        else if (code == Key::returnKey) {
            showPopup();
            return true;
        } else {
            return ComboBox::keyPressed(key);
        }
        if (getNumItems() > 0) {
            const auto before = getText();
            setSelectedItemIndex(juce::jlimit(0, getNumItems() - 1, next), juce::sendNotificationSync);
            if (before != getText())
                if (auto* handler = getAccessibilityHandler())
                    handler->notifyAccessibilityEvent(juce::AccessibilityEvent::valueChanged);
        }
        return true;
    }
};

// A toggle that Windows screen readers read as a check box with its state, and toggle with Space.
class AccessibleToggle : public juce::ToggleButton {
public:
    using juce::ToggleButton::ToggleButton;
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override {
#if JUCE_WINDOWS
        class Handler final : public juce::AccessibilityHandler {
        public:
            explicit Handler(AccessibleToggle& b)
                : AccessibilityHandler(b, juce::AccessibilityRole::toggleButton,
                                       juce::AccessibilityActions()
                                           .addAction(juce::AccessibilityActionType::press,
                                                      [&b] {
                                                          if (b.isEnabled()) b.triggerClick();
                                                      })
                                           .addAction(juce::AccessibilityActionType::toggle,
                                                      [&b] {
                                                          if (b.isEnabled())
                                                              b.setToggleState(!b.getToggleState(),
                                                                               juce::sendNotification);
                                                      })),
                  button_(b) {}
            juce::AccessibleState getCurrentState() const override {
                auto s = AccessibilityHandler::getCurrentState().withCheckable();
                return button_.getToggleState() ? s.withChecked() : s;
            }
            juce::String getTitle() const override {
                const auto t = AccessibilityHandler::getTitle();
                return t.isNotEmpty() ? t : button_.getButtonText();
            }

        private:
            AccessibleToggle& button_;
        };
        return std::make_unique<Handler>(*this);
#else
        return juce::ToggleButton::createAccessibilityHandler();
#endif
    }
};

// A titled group of controls (accessibility role "group"), its title drawn at the top.
class Section : public juce::Component {
public:
    Section(const juce::String& title, juce::Colour heading) : heading_(heading) {
        setTitle(title);
        setFocusContainerType(FocusContainerType::focusContainer);
        setWantsKeyboardFocus(false);
    }
    static constexpr int kTop = 30;  // the title's height; the controls go below it
    void paint(juce::Graphics& g) override {
        g.setColour(heading_);
        g.setFont(juce::FontOptions(13.0f, juce::Font::bold).withKerningFactor(0.08f));
        g.drawText(getTitle().toUpperCase(), getLocalBounds().removeFromTop(20), juce::Justification::centredLeft);
    }

private:
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override {
        return std::make_unique<juce::AccessibilityHandler>(*this, juce::AccessibilityRole::group);
    }
    juce::Colour heading_;
};

// A list box for screen readers: on Windows JUCE gives the keyboard focus to the list itself, so NVDA may say only
// the list's name; this hands the accessibility focus to the selected row (a named item) when the list gets the focus
// and when the selection moves. Typed letters jump to the next row whose name starts with them.
class AccessibleList : public juce::ListBox {
public:
    using juce::ListBox::ListBox;
    void focusSelectedRow() {
#if JUCE_WINDOWS
        if (auto* handler = getAccessibilityHandler())
            if (auto* table = handler->getTableInterface())
                if (const auto* row = table->getRowHandler(getSelectedRow()))
                    const_cast<juce::AccessibilityHandler*>(row)->grabFocus();
#endif
    }
    void focusGained(FocusChangeType cause) override {
        juce::ListBox::focusGained(cause);
        juce::Component::SafePointer<AccessibleList> safe(this);
        juce::MessageManager::callAsync([safe] {
            if (safe != nullptr && safe->hasKeyboardFocus(true)) safe->focusSelectedRow();
        });
    }
    bool keyPressed(const juce::KeyPress& key) override {
        const auto mods = key.getModifiers();
        const auto c = key.getTextCharacter();
        auto* rows = getListBoxModel();
        if (c > ' ' && !mods.isCommandDown() && !mods.isAltDown() && !mods.isCtrlDown() && rows != nullptr) {
            const auto now = juce::Time::getMillisecondCounter();
            if (now - lastKey_ > 1000) prefix_.clear();
            lastKey_ = now;
            prefix_ += juce::String::charToString(c);
            const int count = rows->getNumRows(), sel = juce::jmax(0, getSelectedRow());
            const int from = prefix_.length() == 1 ? 1 : 0;  // one letter moves on; a longer prefix may stay
            for (int i = 0; i < count; ++i) {
                const int r = (sel + from + i) % count;
                if (rows->getNameForRow(r).startsWithIgnoreCase(prefix_)) {
                    selectRow(r);
                    scrollToEnsureRowIsOnscreen(r);
                    break;
                }
            }
            return true;
        }
        return juce::ListBox::keyPressed(key);
    }

private:
    juce::String prefix_;
    juce::uint32 lastKey_ = 0;
};

// A visible label that a screen reader skips: the control it names carries the same text as its title.
inline void hiddenLabel(juce::Label& l, const juce::String& text) {
    l.setText(text, juce::dontSendNotification);
    l.setAccessible(false);
    l.setInterceptsMouseClicks(false, false);
}

// The title a screen reader says, the description it adds, and the place in the Tab order.
inline void titled(juce::Component& c, const juce::String& title, const juce::String& description, int order) {
    c.setTitle(title);
    c.setDescription(description);
    c.setHelpText(description);
    c.setWantsKeyboardFocus(true);
    c.setExplicitFocusOrder(order);
}

}  // namespace tsr
