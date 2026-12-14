// Modified for Omarchy Arabizi on 2026-12-14 from Laren 0.3.5.
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <fcitx/addonfactory.h>
#include <fcitx/addonmanager.h>
#include <fcitx/inputcontextproperty.h>
#include <fcitx/inputmethodengine.h>
#include <fcitx/instance.h>

#include "core/emoji_map.h"
#include "core/personal.h"
#include "core/transliterator.h"
#include "dict/dictionary.h"
#include "engine/laren_state.h"
#include "engine/predictor.h"
#include <unordered_map>

#include <memory>
#include <string>

namespace laren::engine {

class LarenEngine : public fcitx::InputMethodEngineV2 {
  public:
    LarenEngine(fcitx::Instance* instance);
    core::PersonalWords& personal() { return personal_; }
    void reloadConfig() override { loadSpellings(); }

    void keyEvent(const fcitx::InputMethodEntry& entry, fcitx::KeyEvent& keyEvent) override;

    void activate(const fcitx::InputMethodEntry& entry, fcitx::InputContextEvent& event) override;

    void deactivate(const fcitx::InputMethodEntry& entry, fcitx::InputContextEvent& event) override;

    void reset(const fcitx::InputMethodEntry& entry, fcitx::InputContextEvent& event) override;

    const core::Transliterator& transliterator() const { return transliterator_; }
    const core::EmojiMap& emojiMap() const { return emoji_map_; }
    fcitx::Instance* instance() const { return instance_; }

    auto* stateFactory() { return &factory_; }

    std::vector<std::string> suggest(const std::string& input) const;
    std::u32string preferred(const std::string& input) const;

  private:
    fcitx::Instance* instance_;
    core::PersonalWords personal_;
    mutable Predictor predictor_;
    fcitx::FactoryFor<LarenState> factory_;
    std::shared_ptr<dict::Dictionary> dictionary_;
    core::Transliterator transliterator_;
    core::EmojiMap emoji_map_;

    std::unique_ptr<fcitx::HandlerTableEntry<fcitx::EventHandler>> focusOut_, flagsChanged_;
    void loadDictionary();
    void loadEmoji();
    void loadSpellings();
    std::unordered_map<std::string, std::u32string> spellings_, variants_;
};

class LarenEngineFactory : public fcitx::AddonFactory {
    fcitx::AddonInstance* create(fcitx::AddonManager* manager) override {
        return new LarenEngine(manager->instance());
    }
};

} // namespace laren::engine
