#pragma once

#include "ToysBuildInfo.h"
#include "ToysCrashReports.h"
#include "ToysLookAndFeel.h"
#include "ToysPluginProcessor.h"
#include "ToysReportSender.h"

#include <juce_gui_basics/juce_gui_basics.h>

namespace toys::plugin {

/**
 * In-plugin bug and diagnostics report overlay styled in the TOYS hardware palette.
 * Collects an optional reply-to address and user description, pairs them with
 * live scrubbed diagnostics and breadcrumbs, and either POSTs to the configured
 * report relay or copies the full report to the clipboard.
 */
class ToysReportOverlay final : public juce::Component,
                                private juce::ChangeListener {
public:
    explicit ToysReportOverlay(ToysPluginProcessor& proc)
        : processor_(proc) {
        setInterceptsMouseClicks(true, true);
        setWantsKeyboardFocus(true);

        const auto ink = juce::Colour(0xFFECE6D8);
        const auto well = juce::Colour(0xFF121315);
        const auto brass = juce::Colour(0xFFD48C38);
        const auto muted = juce::Colour(0xFF8A8376);
        const auto border = juce::Colour(0xFF3E4248);

        titleLabel_.setText("REPORT A BUG OR ISSUE", juce::dontSendNotification);
        titleLabel_.setFont(juce::FontOptions(13.5f, juce::Font::bold));
        titleLabel_.setColour(juce::Label::textColourId, ink);
        titleLabel_.setJustificationType(juce::Justification::centredLeft);
        addAndMakeVisible(titleLabel_);

        buildLabel_.setText(toys::buildInfo::buildLine(), juce::dontSendNotification);
        buildLabel_.setFont(juce::FontOptions(juce::Font::getDefaultMonospacedFontName(), 9.5f, juce::Font::plain));
        buildLabel_.setColour(juce::Label::textColourId, muted);
        buildLabel_.setJustificationType(juce::Justification::centredRight);
        addAndMakeVisible(buildLabel_);

        descLabel_.setText("What happened?", juce::dontSendNotification);
        descLabel_.setFont(juce::FontOptions(11.0f, juce::Font::bold));
        descLabel_.setColour(juce::Label::textColourId, ink);
        addAndMakeVisible(descLabel_);

        descriptionEditor_.setMultiLine(true, true);
        descriptionEditor_.setReturnKeyStartsNewLine(true);
        descriptionEditor_.setTabKeyUsedAsCharacter(false);
        descriptionEditor_.setTextToShowWhenEmpty("Describe what you were doing and what went wrong...", muted);
        descriptionEditor_.setColour(juce::TextEditor::backgroundColourId, well);
        descriptionEditor_.setColour(juce::TextEditor::textColourId, ink);
        descriptionEditor_.setColour(juce::TextEditor::highlightColourId, brass.withAlpha(0.35f));
        descriptionEditor_.setColour(juce::TextEditor::highlightedTextColourId, ink);
        descriptionEditor_.setColour(juce::TextEditor::outlineColourId, border);
        descriptionEditor_.setColour(juce::TextEditor::focusedOutlineColourId, brass);
        descriptionEditor_.setFont(juce::FontOptions(12.0f));
        descriptionEditor_.onTextChange = [this] { clearValidationError(); };
        addAndMakeVisible(descriptionEditor_);

        replyLabel_.setText("Reply-To email (optional)", juce::dontSendNotification);
        replyLabel_.setFont(juce::FontOptions(11.0f, juce::Font::bold));
        replyLabel_.setColour(juce::Label::textColourId, ink);
        addAndMakeVisible(replyLabel_);

        replyToEditor_.setMultiLine(false);
        replyToEditor_.setReturnKeyStartsNewLine(false);
        replyToEditor_.setTextToShowWhenEmpty("name@example.com  (only if you'd like a reply)", muted);
        replyToEditor_.setColour(juce::TextEditor::backgroundColourId, well);
        replyToEditor_.setColour(juce::TextEditor::textColourId, ink);
        replyToEditor_.setColour(juce::TextEditor::highlightColourId, brass.withAlpha(0.35f));
        replyToEditor_.setColour(juce::TextEditor::highlightedTextColourId, ink);
        replyToEditor_.setColour(juce::TextEditor::outlineColourId, border);
        replyToEditor_.setColour(juce::TextEditor::focusedOutlineColourId, brass);
        replyToEditor_.setFont(juce::FontOptions(12.0f));
        replyToEditor_.onTextChange = [this] { clearValidationError(); };
        addAndMakeVisible(replyToEditor_);

        privacyLabel_.setText(
            "Automatically attaches setup diagnostics (plugin, host/DAW, OS, audio config, preset or rack state, and last 16 steps). "
            "Home folder paths are scrubbed to ~/. No audio is recorded or sent.",
            juce::dontSendNotification);
        privacyLabel_.setFont(juce::FontOptions(10.0f));
        privacyLabel_.setColour(juce::Label::textColourId, juce::Colour(0xFFB8B0A2));
        privacyLabel_.setJustificationType(juce::Justification::topLeft);
        addAndMakeVisible(privacyLabel_);

        statusLabel_.setFont(juce::FontOptions(10.5f));
        statusLabel_.setColour(juce::Label::textColourId, brass);
        statusLabel_.setJustificationType(juce::Justification::centredLeft);
        addAndMakeVisible(statusLabel_);

        closeBtn_.setColour(juce::TextButton::buttonColourId, juce::Colour(0xFF2B2E33));
        closeBtn_.setColour(juce::TextButton::textColourOffId, ink);
        closeBtn_.onClick = [this] { close(); };
        addAndMakeVisible(closeBtn_);

        copyBtn_.setColour(juce::TextButton::buttonColourId, juce::Colour(0xFF2B2E33));
        copyBtn_.setColour(juce::TextButton::textColourOffId, ink);
        copyBtn_.setTooltip("Copy full scrubbed diagnostics and description to the clipboard");
        copyBtn_.onClick = [this] { copyDiagnostics(); };
        addAndMakeVisible(copyBtn_);

        sendBtn_.setColour(juce::TextButton::buttonColourId, brass);
        sendBtn_.setColour(juce::TextButton::buttonOnColourId, brass.brighter(0.1f));
        sendBtn_.setColour(juce::TextButton::textColourOffId, well);
        sendBtn_.setColour(juce::TextButton::textColourOnId, well);
        sendBtn_.onClick = [this] { sendReport(); };
        addAndMakeVisible(sendBtn_);

        sender_.addChangeListener(this);
        applyServerAvailability();
    }

    ~ToysReportOverlay() override {
        sender_.removeChangeListener(this);
    }

    void open() {
        processor_.recordStep("Opened Report overlay");
        validationErrorActive_ = false;
        sender_.reset();
        applyServerAvailability();
        if (auto* parent = getParentComponent()) {
            setBounds(parent->getLocalBounds());
        }
        setVisible(true);
        toFront(true);
        descriptionEditor_.grabKeyboardFocus();
        repaint();
    }

    void close() {
        setVisible(false);
    }

    void paint(juce::Graphics& g) override {
        g.fillAll(juce::Colours::black.withAlpha(0.70f));

        const auto card = panelBounds_.toFloat();
        if (card.isEmpty()) return;

        // Subtle drop shadow
        g.setColour(juce::Colours::black.withAlpha(0.55f));
        g.fillRoundedRectangle(card.translated(0.0f, 6.0f).expanded(2.0f), 10.0f);

        // Card chassis (#212327 hardware faceplate)
        g.setColour(juce::Colour(0xFF212327));
        g.fillRoundedRectangle(card, 8.0f);

        // Subtle warm top highlight strip & signal brass border
        g.setColour(juce::Colour(0xFFD48C38).withAlpha(0.55f));
        g.fillRoundedRectangle(card.getX() + 18.0f, card.getY() + 1.5f,
                               juce::jmax(16.0f, card.getWidth() - 36.0f), 2.2f, 1.1f);
        g.setColour(juce::Colour(0xFFD48C38).withAlpha(0.45f));
        g.drawRoundedRectangle(card, 8.0f, 1.2f);

        // Inner dark header rule
        const float ruleY = card.getY() + 42.0f;
        g.setColour(juce::Colour(0xFF121315));
        g.drawHorizontalLine(static_cast<int>(ruleY), card.getX() + 16.0f, card.getRight() - 16.0f);
        g.setColour(juce::Colour(0xFFECE6D8).withAlpha(0.08f));
        g.drawHorizontalLine(static_cast<int>(ruleY + 1.0f), card.getX() + 16.0f, card.getRight() - 16.0f);

        ToysLookAndFeel::drawJewelLamp(g, {card.getX() + 18.0f, card.getY() + 20.0f, 14.0f, 14.0f},
                                       juce::Colour(0xFFD95D39), true, 0.95f);
    }

    void resized() override {
        const int cw = juce::jmin(540, juce::jmax(320, getWidth() - 36));
        const int ch = juce::jmin(410, juce::jmax(300, getHeight() - 32));
        panelBounds_ = getLocalBounds().withSizeKeepingCentre(cw, ch);

        auto r = panelBounds_.reduced(20, 14);
        auto header = r.removeFromTop(26);
        header.removeFromLeft(20); // jewel lamp space
        buildLabel_.setBounds(header.removeFromRight(180));
        titleLabel_.setBounds(header);

        r.removeFromTop(14);

        auto btnRow = r.removeFromBottom(30);
        sendBtn_.setBounds(btnRow.removeFromRight(84));
        btnRow.removeFromRight(8);
        copyBtn_.setBounds(btnRow.removeFromRight(136));
        closeBtn_.setBounds(btnRow.removeFromLeft(78));

        r.removeFromBottom(8);
        statusLabel_.setBounds(r.removeFromBottom(34));
        r.removeFromBottom(6);
        privacyLabel_.setBounds(r.removeFromBottom(42));
        r.removeFromBottom(10);

        replyToEditor_.setBounds(r.removeFromBottom(28));
        r.removeFromBottom(2);
        replyLabel_.setBounds(r.removeFromBottom(18));
        r.removeFromBottom(10);

        descLabel_.setBounds(r.removeFromTop(18));
        r.removeFromTop(2);
        descriptionEditor_.setBounds(r);
    }

    void mouseDown(const juce::MouseEvent& e) override {
        if (!panelBounds_.contains(e.getPosition()) && !sender_.isSending()) {
            close();
        }
    }

    bool keyPressed(const juce::KeyPress& key) override {
        if (key == juce::KeyPress::escapeKey) {
            if (!sender_.isSending())
                close();
            return true;
        }
        return Component::keyPressed(key);
    }

private:
    static bool isValidEmail(const juce::String& raw) {
        const auto s = raw.trim();
        if (s.isEmpty()) return true;
        if (s.length() > 254) return false;
        if (s.containsAnyOf(" \t\r\n<>,;:\"()[]\\")) return false;
        for (int i = 0; i < s.length(); ++i) {
            const auto ch = s[i];
            if (ch < 0x20 || ch == 0x7f) return false;
        }
        const int at = s.indexOfChar('@');
        if (at <= 0 || at != s.lastIndexOfChar('@') || at >= s.length() - 1) return false;
        const auto domain = s.substring(at + 1);
        const int lastDot = domain.lastIndexOfChar('.');
        if (lastDot <= 0 || lastDot >= domain.length() - 2) return false;
        if (domain.startsWithChar('.') || domain.contains("..")) return false;
        const auto tld = domain.substring(lastDot + 1);
        for (int i = 0; i < tld.length(); ++i) {
            const auto c = tld[i];
            if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z')))
                return false;
        }
        return true;
    }

    void clearValidationError() {
        if (!validationErrorActive_) return;
        validationErrorActive_ = false;
        applyServerAvailability();
    }

    void applyServerAvailability() {
        const bool hasServer = toys::ReportSender::server().isNotEmpty();
        const bool busy = sender_.isSending();
        sendBtn_.setEnabled(hasServer && !busy);
        if (!hasServer) {
            setStatus("No report server configured in this build. Use Copy Diagnostics to share a report.",
                      juce::Colour(0xFFD48C38));
        } else if (sender_.state() == "idle" && !validationErrorActive_) {
            setStatus({}, juce::Colour(0xFFB8B0A2));
        }
    }

    void setStatus(const juce::String& text, juce::Colour col) {
        statusLabel_.setColour(juce::Label::textColourId, col);
        statusLabel_.setText(text, juce::dontSendNotification);
    }

    void copyDiagnostics() {
        const auto details = processor_.buildDiagnosticDetails();
        const auto steps = toys::crashReports::recentSteps();
        const auto desc = descriptionEditor_.getText().trim();

        juce::String bundle = details;
        if (desc.isNotEmpty()) {
            bundle << "\n\nWhat happened:\n" << desc;
        }
        if (steps.isNotEmpty()) {
            bundle << "\n\nRecent steps:\n" << steps;
        }

        juce::SystemClipboard::copyTextToClipboard(bundle);
        validationErrorActive_ = false;
        setStatus("Copied diagnostics to clipboard.", juce::Colour(0xFFECE6D8));
    }

    void sendReport() {
        if (toys::ReportSender::server().isEmpty() || sender_.isSending()) {
            return;
        }

        const auto desc = descriptionEditor_.getText().trim();
        if (desc.isEmpty()) {
            validationErrorActive_ = true;
            setStatus("Please describe what happened before sending.", juce::Colour(0xFFD95D39));
            descriptionEditor_.grabKeyboardFocus();
            return;
        }

        const auto replyTo = replyToEditor_.getText().trim();
        if (!isValidEmail(replyTo)) {
            validationErrorActive_ = true;
            setStatus("Please enter a valid Reply-To email address, or leave it blank.", juce::Colour(0xFFD95D39));
            replyToEditor_.grabKeyboardFocus();
            return;
        }

        validationErrorActive_ = false;
        auto* obj = new juce::DynamicObject();
        obj->setProperty("kind", "bug");
        obj->setProperty("source", "native");
        obj->setProperty("description", desc);
        obj->setProperty("replyTo", replyTo);
        obj->setProperty("details", processor_.buildDiagnosticDetails());
        obj->setProperty("steps", toys::crashReports::recentSteps());

        sendBtn_.setEnabled(false);
        setStatus("Sending report...", juce::Colour(0xFFD48C38));

        juce::Component::SafePointer<ToysReportOverlay> safe(this);
        sender_.send(juce::var(obj), [safe](int httpStatus) {
            if (safe == nullptr) return;
            safe->applyServerAvailability();
            if (httpStatus == 200) {
                safe->descriptionEditor_.clear();
                safe->setStatus(safe->sender_.message(), juce::Colour(0xFFECE6D8));
            } else {
                safe->setStatus(safe->sender_.message(), juce::Colour(0xFFD95D39));
            }
        });
    }

    void changeListenerCallback(juce::ChangeBroadcaster*) override {
        const auto st = sender_.state();
        if (st == "sending") {
            sendBtn_.setEnabled(false);
            setStatus(sender_.message(), juce::Colour(0xFFD48C38));
        } else if (st == "sent") {
            applyServerAvailability();
            setStatus(sender_.message(), juce::Colour(0xFFECE6D8));
        } else if (st == "failed") {
            applyServerAvailability();
            setStatus(sender_.message(), juce::Colour(0xFFD95D39));
        }
    }

    ToysPluginProcessor& processor_;
    toys::ReportSender sender_;
    bool validationErrorActive_ = false;

    juce::Rectangle<int> panelBounds_;
    juce::Label titleLabel_;
    juce::Label buildLabel_;
    juce::Label descLabel_;
    juce::TextEditor descriptionEditor_;
    juce::Label replyLabel_;
    juce::TextEditor replyToEditor_;
    juce::Label privacyLabel_;
    juce::Label statusLabel_;
    juce::TextButton closeBtn_{"Close"};
    juce::TextButton copyBtn_{"Copy Diagnostics"};
    juce::TextButton sendBtn_{"Send"};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ToysReportOverlay)
};

} // namespace toys::plugin
