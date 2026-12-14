// Modified for Omarchy Arabizi on 2026-12-14 from Laren 0.3.5.
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "core/candidate.h"
#include "core/emoji_map.h"
#include "core/spelling.h"
#include <fcitx-utils/event.h>
#include <fcitx/candidatelist.h>
#include <fcitx/inputcontext.h>
#include <fcitx/inputcontextproperty.h>
#include <memory>
#include <string>
#include <vector>

namespace laren::engine {

class LarenEngine;

class LarenState : public fcitx::InputContextProperty {
  public:
    LarenState(LarenEngine* engine, fcitx::InputContext* ic);

    ~LarenState() override;
    bool processKey(fcitx::KeyEvent& event);
    void reset();
    void dismissEditor();
    void chooseDraft(size_t index);

    // Public for LarenCandidateWord access
    void commitCandidate(size_t index);
    void commitRaw();
    void finishSwitch();
    void commitEmoji(size_t index);

  private:
    LarenEngine* engine_;
    fcitx::InputContext* ic_;
    std::string buffer_;
    std::vector<std::string> choices_;
    int cursor_ = 0; // Currently highlighted candidate index

    // Private, in-focus correction mode. The temporary UI has no input focus.
    std::unique_ptr<core::Spelling> edit_;
    std::unique_ptr<fcitx::EventSourceIO> channel_;
    int fd_ = -1;
    bool visible_ = false;
    bool canTeach() const;
    bool terminalPanel() const;
    void beginEdit();
    void endEdit();
    void renderEdit();
    void acceptEdit(bool save);
    void forget();
    void openPanel();
    void closePanel();
    void panelCommand(std::string_view command);
    bool processEdit(fcitx::Key key);
    void pasteArabic();

    // Emoji mode
    bool emoji_mode_ = false;
    std::vector<const core::EmojiEntry*> emoji_candidates_;

    void updateCandidates();
    fcitx::Text latinPreedit() const;
    void updateUI();
    void updateEmojiUI();
    void commitSelected(std::string suffix = " ");
    void commitText(const std::string& text, std::string suffix = " ");
    void syncPageToCursor();
};

} // namespace laren::engine
