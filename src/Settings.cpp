// Waifu Cards - collectible card packs for Fallout 4
// Copyright (C) 2026 evodube
//
// This program is free software: you can redistribute it and/or modify it under the terms of the GNU General Public
// License as published by the Free Software Foundation, either version 3 of the License, or (at your option) any later
// version. It is distributed WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR
// A PARTICULAR PURPOSE. See LICENSE.txt. Additional permissions: the Modding Exception and the GPL-3.0 Linking
// Exception from CommonLibF4 apply (EXCEPTIONS.txt).

#include "Settings.h"

#include "F4SEMenuFramework.h"
#include "Lang.h"

namespace Settings
{
	namespace
	{
		using wc::T;

		Data             g_data;
		std::string      g_ini;
		std::atomic<int> g_version{ 1 };
		std::mutex       g_saveMtx;

		std::string ToUtf8(const std::wstring& a_s)
		{
			if (a_s.empty()) {
				return {};
			}
			const int   n = ::WideCharToMultiByte(CP_UTF8, 0, a_s.c_str(), static_cast<int>(a_s.size()), nullptr, 0, nullptr, nullptr);
			std::string out(static_cast<std::size_t>(n), '\0');
			::WideCharToMultiByte(CP_UTF8, 0, a_s.c_str(), static_cast<int>(a_s.size()), out.data(), n, nullptr, nullptr);
			return out;
		}

		int ReadInt(const char* a_sec, const char* a_key, int a_def, int a_min, int a_max)
		{
			return std::clamp(static_cast<int>(::GetPrivateProfileIntA(a_sec, a_key, a_def, g_ini.c_str())), a_min, a_max);
		}
		bool ReadBool(const char* a_sec, const char* a_key, bool a_def) { return ::GetPrivateProfileIntA(a_sec, a_key, a_def ? 1 : 0, g_ini.c_str()) != 0; }
		float ReadFloat(const char* a_sec, const char* a_key, float a_def, float a_min, float a_max)
		{
			char buf[64]{};
			::GetPrivateProfileStringA(a_sec, a_key, std::format("{}", a_def).c_str(), buf, sizeof buf, g_ini.c_str());
			const float v = static_cast<float>(std::atof(buf));
			return std::isfinite(v) ? std::clamp(v, a_min, a_max) : a_def;
		}

		constexpr const char* kOddsKey[wc::kRarities] = { "fC", "fR", "fS", "fSR", "fSSR", "fUR", "fLR" };

		void Save(const Data& a_d)
		{
			std::lock_guard lk(g_saveMtx);
			const auto w = [](const char* a_sec, const char* a_key, const std::string& a_v) { ::WritePrivateProfileStringA(a_sec, a_key, a_v.c_str(), g_ini.c_str()); };
			const auto b = [](bool a_v) { return std::string(a_v ? "1" : "0"); };
			const auto n = [](int a_v) { return std::to_string(a_v); };
			const auto f = [](float a_v) { return std::format("{:.2f}", a_v); };
			for (int i = 0; i < wc::kRarities; ++i) {
				w("Rates", kOddsKey[i], f(a_d.odds[i]));
			}
			w("Rates", "iGuaranteed", n(a_d.best));
			w("Packs", "iPrice", n(a_d.price));
			w("Packs", "bFixedPrice", b(a_d.fixedPrice));
			w("Packs", "iShopStock", n(a_d.shopStock));
			w("Packs", "iOftenChance", n(a_d.often));
			w("Packs", "iSeldomChance", n(a_d.seldom));
			w("Packs", "iLyingAroundChance", n(a_d.lying));
			w("Opening", "bAutoOpen", b(a_d.look.autoOpen));
			w("Opening", "bAutoReveal", b(a_d.look.autoReveal));
			w("Opening", "iBackgroundDim", n(static_cast<int>(a_d.look.dimPct)));
			w("Opening", "bVideoSound", b(a_d.look.videoSound));
			w("Opening", "iVideoVolume", n(static_cast<int>(std::lround(a_d.videoVolume * 100))));
			w("Opening", "iSoundVolume", n(static_cast<int>(std::lround(a_d.soundVolume * 100))));
			w("Collection", "iKey", n(a_d.key));
			w("Collection", "iWindowSize", n(static_cast<int>(a_d.look.windowPct)));
			w("Collection", "iTextSize", n(static_cast<int>(a_d.look.textPct)));
			w("Collection", "iAccent", n(a_d.look.accent));
			w("Collection", "bHideNames", b(a_d.look.hideNames));
			w("General", "bAllowInCombat", b(a_d.allowInCombat));
			w("General", "bController", b(a_d.controller));
			w("General", "fMouseSpeed", f(a_d.mouseSpeed));
		}

		// ---------------------------------------------------------------- the F4SE Menu Framework page
		using namespace ImGuiMCP;

		bool g_binding = false;
		bool g_armed = false;

		void Tip(const char* a_text)
		{
			if (IsItemHovered()) {
				SetTooltip("%s", a_text);
			}
		}

		float Room()
		{
			ImVec2 v{};
			GetContentRegionAvail(&v);
			return v.x;
		}

		std::string Label(const char* a_key) { return std::string(T(a_key)) + "##" + a_key; }

		bool Slider(const char* a_key, int* a_v, int a_min, int a_max, const char* a_fmt, const char* a_tip = nullptr)
		{
			SetNextItemWidth(Room() * 0.45f);
			SliderInt(Label(a_key).c_str(), a_v, a_min, a_max, a_fmt);
			if (a_tip) {
				Tip(T(a_tip));
			}
			*a_v = std::clamp(*a_v, a_min, a_max);
			return IsItemDeactivatedAfterEdit();
		}

		bool Percent(const char* a_key, float* a_v, int a_min, int a_max, float a_scale = 1.0f, const char* a_tip = nullptr)
		{
			int        v = static_cast<int>(std::lround(*a_v * a_scale));
			const bool done = Slider(a_key, &v, a_min, a_max, "%d%%", a_tip);
			*a_v = v / a_scale;
			return done;
		}

		bool Box(const char* a_key, bool* a_v, const char* a_tip = nullptr)
		{
			const bool c = Checkbox(Label(a_key).c_str(), a_v);
			if (a_tip) {
				Tip(T(a_tip));
			}
			return c;
		}

		void __stdcall RenderPage()
		{
			auto& d = g_data;
			bool  changed = false;
			const Data before = d;

			SeparatorText(T("menu.rates"));
			TextWrapped("%s", T("menu.rates.intro"));
			float sum = 0;
			for (int i = 0; i < wc::kRarities; ++i) {
				const auto  r = static_cast<wc::Rarity>(i);
				static constexpr const char* names[wc::kRarities] = { "rarity.c", "rarity.r", "rarity.s", "rarity.sr", "rarity.ssr", "rarity.ur", "rarity.lr" };
				SetNextItemWidth(Room() * 0.45f);
				SliderFloat(std::format("{} ({})##rate{}", wc::Code(r), T(names[i]), i).c_str(), &d.odds[i], 0.0f, 100.0f, "%.2f%%");
				Tip(T("menu.rates.tip"));
				d.odds[i] = std::isfinite(d.odds[i]) ? std::clamp(d.odds[i], 0.0f, 100.0f) : 0.0f;
				changed |= IsItemDeactivatedAfterEdit();
				sum += d.odds[i];
			}
			TextUnformatted(wc::F("menu.rates.total", { { "total", std::format("{:.2f}", sum) } }).c_str());
			if (std::fabs(sum - 100.0f) > 0.005f && sum > 0.0f) {
				SameLine();
				if (Button(Label("menu.rates.even").c_str())) {
					for (auto& v : d.odds) {
						v = v * 100.0f / sum;
					}
					changed = true;
				}
				Tip(T("menu.rates.even.tip"));
			}
			{
				const char* items[] = { T("menu.best.none"), T("rarity.r"), T("rarity.s"), T("rarity.sr"), T("rarity.ssr"), T("rarity.ur"), T("rarity.lr") };
				SetNextItemWidth(Room() * 0.45f);
				changed |= Combo(Label("menu.best").c_str(), &d.best, items, wc::kRarities);
				Tip(T("menu.best.tip"));
				d.best = std::clamp(d.best, 0, wc::kRarities - 1);
			}
			if (Button(Label("menu.rates.reset").c_str())) {
				d.odds = Data{}.odds;
				d.best = Data{}.best;
				changed = true;
			}

			SeparatorText(T("menu.packs"));
			changed |= Slider("menu.price", &d.price, 1, 1000, "%d");
			changed |= Box("menu.fixed", &d.fixedPrice, "menu.fixed.tip");
			changed |= Slider("menu.stock", &d.shopStock, 0, 20, "%d", "menu.stock.tip");
			changed |= Slider("menu.often", &d.often, 0, 100, "%d%%", "menu.often.tip");
			changed |= Slider("menu.seldom", &d.seldom, 0, 100, "%d%%", "menu.seldom.tip");
			changed |= Slider("menu.lying", &d.lying, 0, 100, "%d%%", "menu.lying.tip");

			SeparatorText(T("menu.opening"));
			changed |= Box("menu.autoopen", &d.look.autoOpen);
			changed |= Box("menu.autoreveal", &d.look.autoReveal);
			changed |= Percent("menu.dim", &d.look.dimPct, 0, 100);
			changed |= Box("menu.videosound", &d.look.videoSound);
			changed |= Percent("menu.videovolume", &d.videoVolume, 0, 100, 100.0f);
			changed |= Percent("menu.soundvolume", &d.soundVolume, 0, 100, 100.0f);

			SeparatorText(T("menu.collection"));
			{
				TextUnformatted(T("menu.key"));
				SameLine();
				const std::string label = (g_binding ? std::string(T("menu.key.press")) : Settings::KeyName(d.key)) + "##key";
				if (Button(label.c_str())) {
					g_binding = !g_binding;
					g_armed = false;
				}
				SameLine();
				if (Button(Label("menu.key.clear").c_str())) {
					d.key = 0;
					g_binding = false;
					changed = true;
				}
				if (g_binding) {
					int down = 0;
					for (int k = VK_BACK; k < 0xFF && !down; ++k) {
						const bool sided = k == VK_SHIFT || k == VK_CONTROL || k == VK_MENU;
						down = !sided && (::GetAsyncKeyState(k) & 0x8000) ? k : 0;
					}
					if (!down) {
						g_armed = true;  // the click that started this is let go first
					} else if (g_armed) {
						if (down != VK_ESCAPE) {
							d.key = down;
							changed = true;
						}
						g_binding = false;
					}
				}
			}
			changed |= Percent("menu.size", &d.look.windowPct, 50, 100);
			changed |= Percent("menu.text", &d.look.textPct, 60, 140);
			{
				const char* items[] = { T("menu.accent.green"), T("menu.accent.amber"), T("menu.accent.cyan"), T("menu.accent.pink") };
				SetNextItemWidth(Room() * 0.45f);
				changed |= Combo(Label("menu.accent").c_str(), &d.look.accent, items, 4);
				d.look.accent = std::clamp(d.look.accent, 0, 3);
			}
			changed |= Box("menu.hidenames", &d.look.hideNames);

			SeparatorText(T("menu.controls"));
			changed |= Box("menu.combat", &d.allowInCombat);
			changed |= Box("menu.controller", &d.controller);
			SetNextItemWidth(Room() * 0.45f);
			SliderFloat(Label("menu.mouse").c_str(), &d.mouseSpeed, 0.3f, 3.0f, "%.1fx");
			d.mouseSpeed = std::clamp(d.mouseSpeed, 0.3f, 3.0f);
			changed |= IsItemDeactivatedAfterEdit();

			Spacing();
			if (Button(Label("menu.reset").c_str())) {
				const auto keepLanguage = d.language;
				d = Data{};
				d.language = keepLanguage;
				d.hookPresent = before.hookPresent;
				d.blockInput = before.blockInput;
				d.logInput = before.logInput;
				d.lowLevelHooks = before.lowLevelHooks;
				changed = true;
			}
			if (changed) {
				Changed();
			}
		}
	}

	std::string KeyName(int a_vk)
	{
		if (a_vk <= 0) {
			return wc::T("menu.key.none");
		}
		UINT sc = ::MapVirtualKeyW(static_cast<UINT>(a_vk), MAPVK_VK_TO_VSC_EX);
		switch (a_vk) {
		case VK_PRIOR:
		case VK_NEXT:
		case VK_END:
		case VK_HOME:
		case VK_INSERT:
		case VK_DELETE:
		case VK_LEFT:
		case VK_RIGHT:
		case VK_UP:
		case VK_DOWN:
			sc |= 0xE000;
			break;
		default:
			break;
		}
		wchar_t    name[64]{};
		const LONG lparam = static_cast<LONG>(((sc & 0xFF) << 16) | ((sc & 0xFF00) ? (1 << 24) : 0));
		if (sc && ::GetKeyNameTextW(lparam, name, 64) > 0) {
			return ToUtf8(name);
		}
		return std::format("Key {}", a_vk);
	}

	void Load()
	{
		std::error_code ec;
		g_ini = ToUtf8(std::filesystem::absolute(std::filesystem::path(L"Data\\F4SE\\Plugins\\WaifuCards.ini"), ec).wstring());
		auto& d = g_data;
		for (int i = 0; i < wc::kRarities; ++i) {
			d.odds[i] = ReadFloat("Rates", kOddsKey[i], d.odds[i], 0.0f, 100.0f);
		}
		d.best = ReadInt("Rates", "iGuaranteed", d.best, 0, wc::kRarities - 1);
		d.price = ReadInt("Packs", "iPrice", d.price, 1, 100000);
		d.fixedPrice = ReadBool("Packs", "bFixedPrice", d.fixedPrice);
		d.shopStock = ReadInt("Packs", "iShopStock", d.shopStock, 0, 20);
		d.often = ReadInt("Packs", "iOftenChance", d.often, 0, 100);
		d.seldom = ReadInt("Packs", "iSeldomChance", d.seldom, 0, 100);
		d.lying = ReadInt("Packs", "iLyingAroundChance", d.lying, 0, 100);
		d.look.autoOpen = ReadBool("Opening", "bAutoOpen", d.look.autoOpen);
		d.look.autoReveal = ReadBool("Opening", "bAutoReveal", d.look.autoReveal);
		d.look.dimPct = static_cast<float>(ReadInt("Opening", "iBackgroundDim", static_cast<int>(d.look.dimPct), 0, 100));
		d.look.videoSound = ReadBool("Opening", "bVideoSound", d.look.videoSound);
		d.videoVolume = ReadInt("Opening", "iVideoVolume", 70, 0, 100) / 100.0f;
		d.soundVolume = ReadInt("Opening", "iSoundVolume", 70, 0, 100) / 100.0f;
		d.key = ReadInt("Collection", "iKey", d.key, 0, 255);
		d.look.windowPct = static_cast<float>(ReadInt("Collection", "iWindowSize", static_cast<int>(d.look.windowPct), 50, 100));
		d.look.textPct = static_cast<float>(ReadInt("Collection", "iTextSize", static_cast<int>(d.look.textPct), 60, 140));
		d.look.accent = ReadInt("Collection", "iAccent", 0, 0, 3);
		d.look.hideNames = ReadBool("Collection", "bHideNames", false);
		d.allowInCombat = ReadBool("General", "bAllowInCombat", false);
		d.controller = ReadBool("General", "bController", true);
		d.mouseSpeed = ReadFloat("General", "fMouseSpeed", 1.0f, 0.3f, 3.0f);
		{
			char buf[32]{};
			::GetPrivateProfileStringA("General", "sLanguage", "", buf, sizeof buf, g_ini.c_str());
			d.language = buf;
		}
		d.hookPresent = ReadBool("Debug", "bHookPresent", true);
		d.blockInput = ReadBool("Debug", "bBlockInput", true);
		d.logInput = ReadBool("Debug", "bLogInput", false);
		d.lowLevelHooks = ReadBool("Debug", "bLowLevelHooks", true);
		spdlog::info("INI: {} ({})", g_ini, std::filesystem::exists(std::filesystem::path(g_ini), ec) ? "found" : "not found - using defaults");
	}

	Data& Get() { return g_data; }

	int Version() { return g_version.load(); }

	wc::Odds OddsNow() { return g_data.odds; }

	void Changed()
	{
		++g_version;
		const Data copy = g_data;
		std::thread([copy]() { Save(copy); }).detach();
	}

	void RegisterMenu()
	{
		static bool done = false;
		if (done) {
			return;
		}
		done = true;
		const auto host = F4SEMenuFramework_GetHostModule();
		if (!host || !::GetProcAddress(host, "AddSectionItem")) {
			spdlog::info("F4SE Menu Framework not found: settings are in {} only", g_ini);
			return;
		}
		F4SEMenuFramework::SetSection("Waifu Cards");
		F4SEMenuFramework::AddSectionItem(T("menu.page"), RenderPage);
		spdlog::info("F4SE Menu Framework: Waifu Cards page added");
	}
}
