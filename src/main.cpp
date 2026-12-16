#include <Geode/Geode.hpp>
#include <Geode/modify/PlayLayer.hpp>

#include <Windows.h>
#include <unordered_map>
#include <vector>

using namespace geode::prelude;

namespace {
	struct KeyInfo {
		WORD vk;
		bool extended;
	};

	std::optional<KeyInfo> lookupKey(std::string const& name) {
		static std::unordered_map<std::string, KeyInfo> const keys = [] {
			std::unordered_map<std::string, KeyInfo> m;
			for (int i = 1; i <= 24; i++) {
				m["F" + std::to_string(i)] = { static_cast<WORD>(VK_F1 + (i - 1)), false };
			}
			for (int i = 0; i <= 9; i++) {
				m["Numpad" + std::to_string(i)] = { static_cast<WORD>(VK_NUMPAD0 + i), false };
			}
			m["Insert"] = { VK_INSERT, true };
			m["Delete"] = { VK_DELETE, true };
			m["Home"] = { VK_HOME, true };
			m["End"] = { VK_END, true };
			m["PageUp"] = { VK_PRIOR, true };
			m["PageDown"] = { VK_NEXT, true };
			m["Pause"] = { VK_PAUSE, false };
			m["ScrollLock"] = { VK_SCROLL, false };
			return m;
		}();
		auto it = keys.find(name);
		if (it == keys.end()) return std::nullopt;
		return it->second;
	}

	INPUT makeInput(WORD vk, bool extended, bool up) {
		INPUT in{};
		in.type = INPUT_KEYBOARD;
		in.ki.wVk = vk;
		in.ki.wScan = static_cast<WORD>(MapVirtualKeyW(vk, MAPVK_VK_TO_VSC));
		in.ki.dwFlags = (up ? KEYEVENTF_KEYUP : 0) | (extended ? KEYEVENTF_EXTENDEDKEY : 0);
		return in;
	}

	// Presses the configured Discord deafen shortcut.
	void tapDeafenKey() {
		auto mod = Mod::get();
		auto key = lookupKey(mod->getSettingValue<std::string>("key"));
		if (!key) {
			log::warn("Unknown deafen key configured");
			return;
		}

		std::vector<WORD> mods;
		if (mod->getSettingValue<bool>("ctrl")) mods.push_back(VK_CONTROL);
		if (mod->getSettingValue<bool>("shift")) mods.push_back(VK_SHIFT);
		if (mod->getSettingValue<bool>("alt")) mods.push_back(VK_MENU);

		std::vector<INPUT> inputs;
		for (auto m : mods) inputs.push_back(makeInput(m, false, false));
		inputs.push_back(makeInput(key->vk, key->extended, false));
		inputs.push_back(makeInput(key->vk, key->extended, true));
		for (auto it = mods.rbegin(); it != mods.rend(); ++it) {
			inputs.push_back(makeInput(*it, false, true));
		}

		SendInput(static_cast<UINT>(inputs.size()), inputs.data(), sizeof(INPUT));
	}
}

class $modify(AutoDeafenPlayLayer, PlayLayer) {
	struct Fields {
		bool deafened = false;
	};

	bool shouldRun() {
		auto mod = Mod::get();
		if (!mod->getSettingValue<bool>("enabled")) return false;
		if (mod->getSettingValue<bool>("skip-practice") && (m_isPracticeMode || m_isTestMode)) return false;
		return true;
	}

	void undeafenIfNeeded() {
		if (!m_fields->deafened) return;
		m_fields->deafened = false;
		if (Mod::get()->getSettingValue<bool>("undeafen")) {
			tapDeafenKey();
		}
	}

	void postUpdate(float dt) {
		PlayLayer::postUpdate(dt);

		if (m_fields->deafened || !this->shouldRun()) return;
		if (!m_player1 || m_player1->m_isDead) return;

		auto threshold = Mod::get()->getSettingValue<int64_t>("percentage");
		if (this->getCurrentPercent() >= static_cast<float>(threshold)) {
			tapDeafenKey();
			m_fields->deafened = true;
		}
	}

	void resetLevel() {
		PlayLayer::resetLevel();

		// Only undeafen if we respawned before the threshold, so practice
		// checkpoints / startpos past the threshold don't spam the key.
		auto threshold = Mod::get()->getSettingValue<int64_t>("percentage");
		if (this->getCurrentPercent() < static_cast<float>(threshold)) {
			this->undeafenIfNeeded();
		}
	}

	void levelComplete() {
		PlayLayer::levelComplete();
		this->undeafenIfNeeded();
	}

	void onQuit() {
		this->undeafenIfNeeded();
		PlayLayer::onQuit();
	}
};
