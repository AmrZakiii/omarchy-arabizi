// Modified for Omarchy Arabizi on 2026-12-14 from Laren 0.3.5.
// SPDX-License-Identifier: GPL-3.0-or-later

#include "engine/laren_state.h"
#include "core/digits.h"
#include "engine/laren_engine.h"
#include "util/unicode.h"

#include <fcitx-utils/key.h>
#include <fcitx/candidatelist.h>
#include <fcitx/inputpanel.h>

#include <algorithm>
#include <cctype>

namespace laren::engine {

// Candidate that commits Arabic text
class LarenCandidateWord : public fcitx::CandidateWord {
  public:
    LarenCandidateWord(LarenState* state, const std::string& text, size_t index)
        : state_(state), index_(index) {
        setText(fcitx::Text(text));
    }

    void select(fcitx::InputContext*) const override { state_->commitCandidate(index_); }

  private:
    LarenState* state_;
    size_t index_;
};

// Candidate that commits an emoji
class EmojiCandidateWord : public fcitx::CandidateWord {
  public:
    EmojiCandidateWord(LarenState* state, const std::string& emoji, const std::string& shortcode,
                       size_t index)
        : state_(state), index_(index) {
        setText(fcitx::Text(emoji + "  :" + shortcode + ":"));
    }

    void select(fcitx::InputContext* /*ic*/) const override { state_->commitEmoji(index_); }

  private:
    LarenState* state_;
    size_t index_;
};

// Candidate list with continuous numbering across pages
class LarenCandidateList : public fcitx::CommonCandidateList {
  public:
    const fcitx::Text& label(int idx) const override {
        int page = currentPage();
        int global = page * pageSize() + idx + 1; // 1-based
        auto it = label_cache_.find(global);
        if (it == label_cache_.end()) {
            it = label_cache_.emplace(global, fcitx::Text(std::to_string(global) + ". ")).first;
        }
        return it->second;
    }

  private:
    mutable std::unordered_map<int, fcitx::Text> label_cache_;
};

LarenState::LarenState(LarenEngine* engine, fcitx::InputContext* ic) : engine_(engine), ic_(ic) {
}

namespace {
bool bypass(fcitx::CapabilityFlags flags) {
    using C = fcitx::CapabilityFlag;
    return flags.testAny(C::PasswordOrSensitive) || flags.test(C::Disable) ||
           flags.test(C::Number) || flags.test(C::Digit) || flags.test(C::Dialable) ||
           flags.test(C::Email) || flags.test(C::Url);
}

} // namespace

bool LarenState::terminalPanel() const {
    // Some Wayland terminals reposition the IME cursor on every draft update.
    // Keep the preview in our one-row panel so a simultaneous cursor change
    // cannot invalidate the terminal's input serial when a word is committed.
    return ic_->capabilityFlags().test(fcitx::CapabilityFlag::Terminal) &&
           std::string_view(ic_->frontend()).starts_with("wayland");
}

bool LarenState::canTeach() const {
    return !emoji_mode_ && !bypass(ic_->capabilityFlags()) &&
           !core::PersonalWords::key(buffer_).empty() &&
           (!core::looksLikeIdentifier(buffer_) || !engine_->personal().get(buffer_).empty() ||
            !engine_->preferred(core::Transliterator::normalize(buffer_)).empty());
}

void LarenState::finishSwitch() {
    if (edit_) {
        reset();
        return;
    }
    if (!buffer_.empty() && !emoji_mode_ && ic_->hasFocus() && !bypass(ic_->capabilityFlags()))
        commitSelected("");
    else
        reset();
}

bool LarenState::processKey(fcitx::KeyEvent& event) {
    auto key = event.key();

    // Only handle key press, not release
    if (event.isRelease()) {
        return false;
    }

    using K = fcitx::KeyState;
    if (bypass(ic_->capabilityFlags())) {
        if (!buffer_.empty() || emoji_mode_)
            reset();
        return false;
    }
    // Only printable keypad keys have a Unicode symbol. Normalized NumLock
    // digits participate in the same composition, including the editor.
    // Leave navigation, Enter, application shortcuts and sensitive fields alone.
    if (key.isKeyPad() && !key.states()) {
        auto ch = fcitx::Key::keySymToUnicode(key.sym());
        if (ch >= '0' && ch <= '9')
            key = fcitx::Key(static_cast<fcitx::KeySym>(ch));
        else if (!buffer_.empty() && !edit_ && !emoji_mode_ && ch >= 0x21 && ch <= 0x7e) {
            commitSelected(std::string(1, static_cast<char>(ch)));
            return true;
        }
    }
    if (edit_)
        return processEdit(key);
    if (key.states().test(K::Ctrl) || key.states().test(K::Alt) || key.states().test(K::Super) ||
        key.states().test(K::Meta)) {
        return false;
    }

    if (key.sym() == FcitxKey_F2 && !key.states().test(K::Shift) && canTeach()) {
        beginEdit();
        return true;
    }

    // Colon toggles emoji mode
    if ((buffer_.empty() || emoji_mode_) && key.isSimple() && key.sym() == FcitxKey_colon) {
        if (emoji_mode_) {
            // Second colon: if we have an exact match, commit it
            if (!emoji_candidates_.empty()) {
                commitEmoji(0);
                return true;
            }
            // No match — exit emoji mode, commit the raw text with colons
            std::string raw = ":" + buffer_;
            reset();
            ic_->commitString(raw + ":");
            return true;
        }
        // Enter emoji mode (only if buffer is empty — no mixing with Arabizi)
        if (buffer_.empty()) {
            emoji_mode_ = true;
            buffer_.clear();
            emoji_candidates_.clear();
            cursor_ = 0;
            updateEmojiUI();
            return true;
        }
        return false;
    }

    // === Emoji mode input handling ===
    if (emoji_mode_) {
        if (key.isSimple()) {
            auto ch = key.sym();
            // Accept letters, digits, underscore, hyphen, plus for shortcodes,
            // and classic emoticon chars: ( ) / \ * | @ $ # '
            bool valid =
                (ch >= FcitxKey_a && ch <= FcitxKey_z) || (ch >= FcitxKey_A && ch <= FcitxKey_Z) ||
                (ch >= FcitxKey_0 && ch <= FcitxKey_9) || ch == FcitxKey_underscore ||
                ch == FcitxKey_minus || ch == FcitxKey_plus || ch == FcitxKey_parenleft ||
                ch == FcitxKey_parenright || ch == FcitxKey_slash || ch == FcitxKey_backslash ||
                ch == FcitxKey_asterisk || ch == FcitxKey_bar || ch == FcitxKey_at ||
                ch == FcitxKey_dollar || ch == FcitxKey_numbersign || ch == FcitxKey_apostrophe;
            if (valid) {
                buffer_ += static_cast<char>(tolower(static_cast<int>(ch)));
                cursor_ = 0;
                emoji_candidates_ = engine_->emojiMap().find_by_prefix(buffer_, 50);
                updateEmojiUI();
                return true;
            }
        }

        // Space or Enter: commit selected emoji
        if (key.sym() == FcitxKey_space || key.sym() == FcitxKey_Return) {
            if (!emoji_candidates_.empty()) {
                size_t idx = static_cast<size_t>(cursor_);
                if (idx < emoji_candidates_.size()) {
                    commitEmoji(idx);
                } else {
                    commitEmoji(0);
                }
            } else {
                // No matches — commit raw text
                std::string raw = ":" + buffer_;
                reset();
                ic_->commitString(raw + " ");
            }
            return true;
        }

        // Number keys 1-9: select specific emoji
        if (key.sym() >= FcitxKey_1 && key.sym() <= FcitxKey_9) {
            size_t idx = key.sym() - FcitxKey_1;
            if (idx < emoji_candidates_.size()) {
                commitEmoji(idx);
            }
            return true;
        }

        // Arrow navigation
        if (key.sym() == FcitxKey_Down && !emoji_candidates_.empty()) {
            cursor_ = (cursor_ + 1) % static_cast<int>(emoji_candidates_.size());
            updateEmojiUI();
            syncPageToCursor();
            return true;
        }
        if (key.sym() == FcitxKey_Up && !emoji_candidates_.empty()) {
            int n = static_cast<int>(emoji_candidates_.size());
            cursor_ = (cursor_ - 1 + n) % n;
            updateEmojiUI();
            syncPageToCursor();
            return true;
        }

        // Page navigation
        if (key.sym() == FcitxKey_Page_Down || key.sym() == FcitxKey_Next) {
            auto cl = ic_->inputPanel().candidateList();
            if (cl) {
                auto* pageable = cl->toPageable();
                if (pageable && pageable->hasNext()) {
                    pageable->next();
                    ic_->updateUserInterface(fcitx::UserInterfaceComponent::InputPanel);
                }
            }
            return true;
        }
        if (key.sym() == FcitxKey_Page_Up || key.sym() == FcitxKey_Prior) {
            auto cl = ic_->inputPanel().candidateList();
            if (cl) {
                auto* pageable = cl->toPageable();
                if (pageable && pageable->hasPrev()) {
                    pageable->prev();
                    ic_->updateUserInterface(fcitx::UserInterfaceComponent::InputPanel);
                }
            }
            return true;
        }

        // Left/Right: consume
        if (key.sym() == FcitxKey_Left || key.sym() == FcitxKey_Right) {
            return true;
        }

        // Backspace
        if (key.sym() == FcitxKey_BackSpace) {
            if (buffer_.empty()) {
                reset(); // exit emoji mode
            } else {
                buffer_.pop_back();
                cursor_ = 0;
                emoji_candidates_ = engine_->emojiMap().find_by_prefix(buffer_, 50);
                updateEmojiUI();
            }
            return true;
        }

        // Escape: cancel emoji mode
        if (key.sym() == FcitxKey_Escape) {
            reset();
            return true;
        }

        return true; // consume all other keys in emoji mode
    }

    // === Normal Arabizi mode ===

    // Handle letter, digit, and apostrophe input
    if (key.isSimple()) {
        auto ch = key.sym();

        bool is_valid_input = false;

        // Letters a-z, A-Z
        if ((ch >= FcitxKey_a && ch <= FcitxKey_z) || (ch >= FcitxKey_A && ch <= FcitxKey_Z)) {
            is_valid_input = true;
        }
        // All digits belong to the word or number. Space accepts the choice.
        else if (ch >= FcitxKey_0 && ch <= FcitxKey_9) {
            is_valid_input = true;
        } else if (ch == FcitxKey_apostrophe && !buffer_.empty()) {
            is_valid_input = true;
        }

        if (is_valid_input) {
            if (buffer_.size() >= 64)
                commitSelected("");
            buffer_ += static_cast<char>(ch);
            cursor_ = 0;
            updateCandidates();
            updateUI();
            return true;
        }
    }

    // Commit word and punctuation together to preserve ordering and spacing.
    if (key.isSimple() && std::ispunct(static_cast<unsigned char>(key.sym()))) {
        std::string mark(1, static_cast<char>(key.sym()));
        if (key.sym() == FcitxKey_question)
            mark = "؟";
        if (key.sym() == FcitxKey_comma)
            mark = "،";
        if (key.sym() == FcitxKey_semicolon)
            mark = "؛";
        if (!buffer_.empty()) {
            commitSelected(mark);
        } else if (mark.size() > 1) {
            ic_->commitString(mark);
        } else {
            return false;
        }
        return true;
    }

    // Only process special keys if we have content in the buffer
    if (buffer_.empty()) {
        return false;
    }

    int total_items = static_cast<int>(choices_.size());

    // Only navigate our own active conversion. Leave Tab and arrows to the app
    // when there are no alternatives, e.g. for a standalone number.
    bool tab = key.sym() == FcitxKey_Tab || key.sym() == FcitxKey_ISO_Left_Tab;
    bool previous = key.sym() == FcitxKey_Left || key.sym() == FcitxKey_Up ||
                    (tab && (key.states().test(K::Shift) || key.sym() == FcitxKey_ISO_Left_Tab));
    bool next = key.sym() == FcitxKey_Right || key.sym() == FcitxKey_Down || tab;
    if (previous || next) {
        if (total_items < 2) {
            commitSelected("");
            return false;
        }
        cursor_ = (cursor_ + (previous ? total_items - 1 : 1)) % total_items;
        updateUI();
        return true;
    }

    if (key.sym() == FcitxKey_space) {
        if (key.states().test(K::Shift))
            commitRaw();
        else
            commitSelected();
        return true;
    }
    if (key.sym() == FcitxKey_Return || key.sym() == FcitxKey_KP_Enter) {
        commitSelected("");
        return true;
    }

    // Backspace: remove last character
    if (key.sym() == FcitxKey_BackSpace) {
        buffer_.pop_back();
        if (buffer_.empty()) {
            reset();
        } else {
            cursor_ = 0;
            updateCandidates();
            updateUI();
        }
        return true;
    }

    // Escape: clear buffer
    if (key.sym() == FcitxKey_Escape) {
        reset();
        return true;
    }

    return false;
}

void LarenState::updateCandidates() {
    choices_.clear();
    cursor_ = 0;
    if (buffer_.find_first_not_of("0123456789") == std::string::npos ||
        (core::looksLikeIdentifier(buffer_) && !canTeach())) {
        choices_.push_back(buffer_);
        return;
    }

    auto first = engine_->personal().get(buffer_);
    if (!first.empty())
        choices_.push_back(first == "=" ? buffer_ : std::move(first));
    for (auto& s : engine_->suggest(buffer_)) {
        if (!s.empty() && std::find(choices_.begin(), choices_.end(), s) == choices_.end()) {
            choices_.push_back(std::move(s));
        }
        if (choices_.size() == 3)
            break;
    }
    if (std::find(choices_.begin(), choices_.end(), buffer_) == choices_.end()) {
        choices_.push_back(buffer_);
    }
}

// Keep the exact keystrokes under the caret. Selection changes affect only
// the suggestion row until the user commits the highlighted candidate.
fcitx::Text LarenState::latinPreedit() const {
    fcitx::Text draft(buffer_, fcitx::TextFormatFlag::Underline);
    draft.setCursor(static_cast<int>(buffer_.size()));
    return draft;
}

void LarenState::updateUI() {
    auto& panel = ic_->inputPanel();
    panel.reset();
    if (!choices_.empty()) {
        // The literal spelling is selectable too. Keep one horizontal row,
        // with no duplicate header or numeric labels that collide with Arabizi.
        const bool terminal = terminalPanel();
        const bool inlineText =
            !terminal && ic_->capabilityFlags().test(fcitx::CapabilityFlag::Preedit);
        if (inlineText)
            panel.setClientPreedit(latinPreedit());
        else if (!terminal)
            panel.setPreedit(latinPreedit());

        const bool teach = canTeach();
        // Even a single letter may commit an Arabic word. Keep that choice
        // visible while leaving simple numbers free of a suggestion popup.
        if (terminal || choices_.size() > 1 || (teach && buffer_.size() > 1)) {
            auto list = std::make_unique<fcitx::CommonCandidateList>();
            list->setPageSize(5);
            list->setLabels({"", "", "", "", ""});
            list->setLayoutHint(fcitx::CandidateLayoutHint::Horizontal);
            for (size_t i = 0; i < choices_.size(); ++i)
                list->append<LarenCandidateWord>(this, choices_[i], i);
            // Mouse-only action. Arrows and Tab still cycle through just the words.
            if (teach)
                list->append<LarenCandidateWord>(this, "+", choices_.size());
            list->setGlobalCursorIndex(cursor_);
            panel.setCandidateList(std::move(list));
        }
    }
    ic_->updatePreedit();
    ic_->updateUserInterface(fcitx::UserInterfaceComponent::InputPanel);
}

void LarenState::syncPageToCursor() {
    auto cl = ic_->inputPanel().candidateList();
    if (!cl)
        return;
    auto* pageable = cl->toPageable();
    if (!pageable)
        return;

    int page_size = cl->size();
    if (page_size <= 0)
        return;

    int target_page = cursor_ / page_size;
    int current_page = pageable->currentPage();

    while (current_page < target_page && pageable->hasNext()) {
        pageable->next();
        current_page++;
    }
    while (current_page > target_page && pageable->hasPrev()) {
        pageable->prev();
        current_page--;
    }

    ic_->updateUserInterface(fcitx::UserInterfaceComponent::InputPanel);
}

void LarenState::commitSelected(std::string suffix) {
    commitText(choices_.empty() ? buffer_ : choices_[cursor_], std::move(suffix));
}

void LarenState::commitCandidate(size_t index) {
    if (edit_ || !ic_->hasFocus() || bypass(ic_->capabilityFlags()))
        return;
    if (index == choices_.size() && canTeach())
        beginEdit();
    else if (index < choices_.size())
        commitText(choices_[index]);
}

void LarenState::commitRaw() {
    commitText(buffer_);
}

void LarenState::commitEmoji(size_t index) {
    if (index < emoji_candidates_.size()) {
        auto& emoji = emoji_candidates_[index]->emoji;
        emoji_mode_ = false;
        emoji_candidates_.clear();
        buffer_.clear();
        cursor_ = 0;
        auto& panel = ic_->inputPanel();
        panel.reset();
        ic_->commitString(emoji + " ");
        ic_->updatePreedit();
        ic_->updateUserInterface(fcitx::UserInterfaceComponent::InputPanel);
    }
}

void LarenState::updateEmojiUI() {
    auto& panel = ic_->inputPanel();
    panel.reset();

    // Show ":shortcode" as preedit
    std::string preedit_str = ":" + buffer_;
    fcitx::Text preedit;
    preedit.append(preedit_str, fcitx::TextFormatFlag::Underline);
    if (ic_->capabilityFlags().test(fcitx::CapabilityFlag::Preedit)) {
        panel.setClientPreedit(preedit);
    } else {
        panel.setPreedit(preedit);
    }

    panel.setAuxUp(fcitx::Text(preedit_str));

    if (!emoji_candidates_.empty()) {
        auto candidateList = std::make_unique<LarenCandidateList>();
        candidateList->setPageSize(9);
        candidateList->setLayoutHint(fcitx::CandidateLayoutHint::Vertical);

        for (size_t i = 0; i < emoji_candidates_.size(); ++i) {
            candidateList->append<EmojiCandidateWord>(this, emoji_candidates_[i]->emoji,
                                                      emoji_candidates_[i]->shortcode, i);
        }

        candidateList->setSelectionKey(fcitx::Key::keyListFromString("1 2 3 4 5 6 7 8 9"));
        candidateList->setGlobalCursorIndex(cursor_);
        panel.setCandidateList(std::move(candidateList));
    }

    ic_->updatePreedit();
    ic_->updateUserInterface(fcitx::UserInterfaceComponent::InputPanel);
}

void LarenState::commitText(const std::string& text, std::string suffix) {
    // Join short particles when typed separately, e.g. "el 5eir" -> "الخير".
    if (suffix == " " && (text == "ال" || text == "و" || text == "في ال" || text == "بال" ||
                          text == "وال" || text == "عال" || text == "لل")) {
        suffix.clear();
    }
    ic_->commitString(text + suffix);
    buffer_.clear();
    choices_.clear();
    cursor_ = 0;
    auto& panel = ic_->inputPanel();
    panel.reset();
    ic_->updatePreedit();
    ic_->updateUserInterface(fcitx::UserInterfaceComponent::InputPanel);
}

void LarenState::reset() {
    endEdit();
    buffer_.clear();
    choices_.clear();
    emoji_mode_ = false;
    emoji_candidates_.clear();
    cursor_ = 0;
    auto& panel = ic_->inputPanel();
    panel.reset();
    ic_->updatePreedit();
    ic_->updateUserInterface(fcitx::UserInterfaceComponent::InputPanel);
}

} // namespace laren::engine
