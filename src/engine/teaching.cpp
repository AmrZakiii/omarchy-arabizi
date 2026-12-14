#include "core/endings.h"
#include "engine/laren_engine.h"
#include "engine/laren_state.h"
#include "util/unicode.h"
#include <algorithm>
#include <charconv>
#include <clipboard_public.h>
#include <cstdlib>
#include <fcitx-utils/standardpaths.h>
#include <fcitx/inputpanel.h>
#include <filesystem>
#include <glib.h>
#include <sys/socket.h>
#include <unistd.h>

namespace laren::engine {
namespace {
class EditChoice final : public fcitx::CandidateWord {
  public:
    EditChoice(LarenState* state, size_t id, const std::string& word)
        : CandidateWord(fcitx::Text(word)), state_(state), id_(id) {}
    void select(fcitx::InputContext*) const override { state_->chooseDraft(id_); }

  private:
    LarenState* state_;
    size_t id_;
};
} // namespace

LarenState::~LarenState() {
    endEdit();
}

void LarenState::dismissEditor() {
    if (edit_)
        reset();
}
void LarenState::endEdit() {
    closePanel();
    edit_.reset();
}

void LarenState::beginEdit() {
    if (!canTeach() || choices_.empty() || !ic_->hasFocus() || edit_)
        return;
    // The compact row is deliberately short. Offer the broader list on request.
    const auto selected = choices_[cursor_];
    std::vector<std::string> options;
    auto add = [&](const std::string& text) {
        if (text != buffer_ && !text.empty() && options.size() < 8 &&
            std::find(options.begin(), options.end(), text) == options.end())
            options.push_back(text);
    };
    for (auto& choice : choices_)
        add(choice);
    for (auto& choice : engine_->suggest(buffer_))
        add(choice);
    auto forms = core::recipientForms(core::Transliterator::normalize(buffer_));
    if (!forms.empty()) {
        // Many people spell the initial alif of an imperative with a hamza.
        // Keep these alternatives available without filling the short row.
        for (auto form : forms) {
            if (form.starts_with(U'ا')) {
                form[0] = U'إ';
                add(util::utf32_to_utf8(form));
            }
        }
    } else if (buffer_.size() <= 24) {
        for (const auto& word : engine_->transliterator().transliterate(buffer_))
            if (word.exact_match)
                add(util::utf32_to_utf8(word.arabic));
    }
    options.push_back(buffer_);
    auto at = std::find(options.begin(), options.end(), selected) - options.begin();
    edit_ = std::make_unique<core::Spelling>(buffer_, std::move(options), at);
    openPanel();
    renderEdit();
}

void LarenState::chooseDraft(size_t index) {
    if (!edit_ || !canTeach() || !ic_->hasFocus())
        return;
    edit_->select(index);
    renderEdit();
}

void LarenState::acceptEdit(bool save) {
    if (!edit_ || !canTeach() || !ic_->hasFocus()) {
        reset();
        return;
    }
    auto word = edit_->value();
    if (word.empty()) {
        edit_->message = "Choose or spell a word first.";
        renderEdit();
        return;
    }
    if (save && !engine_->personal().set(buffer_, word)) {
        edit_->message = "Could not save. Insert once or check the personal file.";
        renderEdit();
        return;
    }
    if (word == "=")
        word = buffer_;
    endEdit();
    commitText(word, "");
}

void LarenState::forget() {
    if (!edit_ || !canTeach() || !ic_->hasFocus())
        return;
    if (engine_->personal().get(buffer_).empty())
        return;
    if (!engine_->personal().set(buffer_, "")) {
        edit_->message = "Could not remove the saved spelling.";
        renderEdit();
        return;
    }
    endEdit();
    updateCandidates();
    updateUI();
}

void LarenState::pasteArabic() {
    // Only on an explicit Paste or Ctrl+V inside this editor.
    auto* clipboard = engine_->instance()->addonManager().addon("clipboard");
    auto word = clipboard ? clipboard->call<fcitx::IClipboard::clipboard>(ic_) : std::string{};
    auto begin = word.find_first_not_of(" \r\n\t");
    if (begin != word.npos)
        word = word.substr(begin, word.find_last_not_of(" \r\n\t") - begin + 1);
    if (word == "=" || !core::PersonalWords::valid(word)) {
        edit_->message = "Copy an Arabic word or pick letters below.";
        return;
    }
    edit_->draft = util::utf8_to_utf32(word);
    edit_->selectAll();
}

bool LarenState::processEdit(fcitx::Key key) {
    using K = fcitx::KeyState;
    if (key.states().test(K::Super) || key.states().test(K::Alt) || key.states().test(K::Meta))
        return false;
    if (key.states().test(K::Ctrl)) {
        if (key.sym() == FcitxKey_a || key.sym() == FcitxKey_A)
            edit_->selectAll();
        else if (key.sym() == FcitxKey_v || key.sym() == FcitxKey_V)
            pasteArabic();
        else if (key.sym() == FcitxKey_Delete) {
            forget();
            return true;
        } else
            return false;
        renderEdit();
        return true;
    }
    switch (key.sym()) {
    case FcitxKey_Escape:
        endEdit();
        updateUI();
        return true;
    case FcitxKey_F2:
        return true;
    case FcitxKey_Return:
    case FcitxKey_KP_Enter:
        acceptEdit(!key.states().test(K::Shift));
        return true;
    case FcitxKey_Tab:
    case FcitxKey_ISO_Left_Tab:
        edit_->cycle(key.states().test(K::Shift) || key.sym() == FcitxKey_ISO_Left_Tab ? -1 : 1);
        break;
    case FcitxKey_Down:
        edit_->cycle(1);
        break;
    case FcitxKey_Up:
        edit_->cycle(-1);
        break;
    case FcitxKey_BackSpace:
        edit_->erase(true);
        break;
    case FcitxKey_Delete:
        edit_->erase(false);
        break;
    case FcitxKey_Home:
        edit_->home(false);
        break;
    case FcitxKey_End:
        edit_->home(true);
        break;
    case FcitxKey_Left:
        edit_->move(1);
        break;
    case FcitxKey_Right:
        edit_->move(-1);
        break;
    default:
        if (key.sym() >= 0x20 && key.sym() < 0x7f)
            edit_->type(static_cast<char>(key.sym()));
        else
            return false;
    }
    renderEdit();
    return true;
}

void LarenState::renderEdit() {
    if (!edit_)
        return;
    auto& panel = ic_->inputPanel();
    panel.reset();
    auto text = edit_->text();
    auto cursor =
        util::utf32_to_utf8(std::u32string_view(edit_->draft).substr(0, edit_->pos)).size();
    fcitx::Text preview;
    preview.append(text, fcitx::TextFormatFlag::Underline);
    preview.setCursor(static_cast<int>(cursor));
    const bool inApp =
        !terminalPanel() && ic_->capabilityFlags().test(fcitx::CapabilityFlag::Preedit);
    // The Arabic draft belongs to the editor. Keep the original Latin
    // spelling in the application's text field until Save or Insert once.
    if (inApp)
        panel.setClientPreedit(latinPreedit());

    bool saved = !engine_->personal().get(buffer_).empty();
    if (visible_) {
        // A private, anonymous packet socket. The panel only sees this one
        // explicitly requested spelling, never raw key events or app text.
        std::string packet = buffer_ + "\t" + text + "\t" + std::to_string(edit_->pos) + "\t" +
                             (edit_->replace ? "1" : "0") + "\t" + (saved ? "1" : "0") + "\t" +
                             edit_->message + "\t" + core::Spelling::alphabet();
        for (auto& guess : edit_->guesses)
            packet += "\t" + guess;
        if (send(fd_, packet.data(), packet.size(), MSG_DONTWAIT | MSG_NOSIGNAL) < 0)
            closePanel();
    }
    if (!visible_) {
        // X11 and clients without a layer-shell compositor can use the same
        // editor in the Fcitx panel without opening a focus-stealing dialog.
        panel.setPreedit(preview);
        panel.setAuxUp(fcitx::Text("Teach  " + buffer_ + "   ·   Tab  choices   ·   Esc  back"));
        auto hint = edit_->message;
        if (hint.empty())
            hint = "Enter  save    Shift+Enter  once    Ctrl+V  paste";
        if (saved)
            hint += "    Ctrl+Del  forget";
        panel.setAuxDown(fcitx::Text(hint));
        auto list = std::make_unique<fcitx::CommonCandidateList>();
        list->setLayoutHint(fcitx::CandidateLayoutHint::Horizontal);
        list->setPageSize(5);
        list->setLabels({"", "", "", "", ""});
        for (size_t i = 0; i < edit_->guesses.size(); ++i)
            list->append<EditChoice>(this, i, edit_->guesses[i]);
        list->setGlobalCursorIndex(edit_->replace && edit_->guesses[edit_->selected] == text
                                       ? static_cast<int>(edit_->selected)
                                       : -1);
        panel.setCandidateList(std::move(list));
    }
    ic_->updatePreedit();
    ic_->updateUserInterface(fcitx::UserInterfaceComponent::InputPanel);
}

void LarenState::openPanel() {
    if (!std::getenv("WAYLAND_DISPLAY"))
        return;
    auto path = fcitx::StandardPaths::global().locate(fcitx::StandardPathsType::PkgData,
                                                      "arabizi/editor.py");
    std::error_code error;
    if (!std::filesystem::is_regular_file(path, error))
        return;
    int pair[2];
    if (socketpair(AF_UNIX, SOCK_SEQPACKET | SOCK_CLOEXEC, 0, pair))
        return;
    std::string python = "/usr/bin/python3", isolated = "-I", file = path.string();
    char* argv[] = {python.data(), isolated.data(), file.data(), nullptr};
    bool started = g_spawn_async_with_fds(nullptr, argv, nullptr, G_SPAWN_DEFAULT, nullptr, nullptr,
                                          nullptr, pair[1], -1, -1, nullptr);
    close(pair[1]);
    if (!started) {
        close(pair[0]);
        return;
    }
    fd_ = pair[0];
    using F = fcitx::IOEventFlag;
    try {
        channel_ = engine_->instance()->eventLoop().addIOEvent(
            fd_, fcitx::IOEventFlags(F::In) | F::Hup | F::Err,
            [this](fcitx::EventSourceIO*, int fd, fcitx::IOEventFlags) {
                char command[128];
                auto n = recv(fd, command, sizeof(command), MSG_DONTWAIT);
                if (n <= 0) {
                    closePanel();
                    if (edit_)
                        renderEdit();
                } else if (!ic_->hasFocus() || !canTeach())
                    reset();
                else
                    panelCommand(std::string_view(command, n));
                return true;
            });
    } catch (const std::exception&) {
        closePanel();
    }
    if (!channel_)
        closePanel();
}

void LarenState::closePanel() {
    channel_.reset();
    if (fd_ >= 0) {
        close(fd_);
        fd_ = -1;
    }
    visible_ = false;
}

void LarenState::panelCommand(std::string_view command) {
    if (!edit_)
        return;
    if (command == "ready")
        visible_ = true;
    else if (command == "cancel") {
        endEdit();
        updateUI();
        return;
    } else if (command == "save" || command == "once") {
        acceptEdit(command == "save");
        return;
    } else if (command == "forget") {
        forget();
        return;
    } else if (command == "paste")
        pasteArabic();
    else if (command == "back")
        edit_->erase(true);
    else if (command == "space")
        edit_->insert(U' ');
    else if (command == "clear")
        edit_->clear();
    else if (command == "left")
        edit_->move(1);
    else if (command == "right")
        edit_->move(-1);
    else if (command.starts_with("cursor ")) {
        size_t i = 0;
        auto decoded = std::from_chars(command.data() + 7, command.data() + command.size(), i);
        if (decoded.ec == std::errc() && decoded.ptr == command.data() + command.size() &&
            i <= edit_->draft.size()) {
            edit_->home(false);
            if (!edit_->replace)
                edit_->pos = i;
        }
    } else if (command.starts_with("pick ")) {
        size_t i = 0;
        auto decoded = std::from_chars(command.data() + 5, command.data() + command.size(), i);
        if (decoded.ec == std::errc() && decoded.ptr == command.data() + command.size())
            edit_->select(i);
    } else if (command.starts_with("add ")) {
        auto letter = command.substr(4);
        if (letter != "=" && core::PersonalWords::valid(letter)) {
            auto decoded = util::utf8_to_utf32(letter);
            if (decoded.size() == 1)
                edit_->insert(decoded[0]);
        }
    }
    renderEdit();
}
} // namespace laren::engine
