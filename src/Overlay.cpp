// Card Collector - collectible card packs for Fallout 4
// Copyright (C) 2026 evodube
//
// This program is free software: you can redistribute it and/or modify it under the terms of the GNU General Public
// License as published by the Free Software Foundation, either version 3 of the License, or (at your option) any later
// version. It is distributed WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR
// A PARTICULAR PURPOSE. See LICENSE.txt. Additional permissions: the Modding Exception and the GPL-3.0 Linking
// Exception from CommonLibF4 apply (EXCEPTIONS.txt).

// The screens in the game: drawn with Dear ImGui inside Present, with the keyboard, mouse and controller while they're
// open. What's drawn is View.cpp's; most of what's here came from Manga Reader.
//
// Threads:
//  - the keyboard / mouse hook thread (Input.cpp): turns keys into actions, nothing else
//  - the render thread (Present): owns every bit of state below that isn't atomic or behind a mutex
//  - the game's own state is Game.cpp's, on the main thread

#define IMGUI_DEFINE_MATH_OPERATORS
#include "Overlay.h"

#include "Game.h"
#include "Input.h"
#include "Lang.h"
#include "Pictures.h"
#include "Settings.h"
#include "Sounds.h"
#include "Video.h"
#include "View.h"

#include <imgui.h>
#include <imgui_impl_dx11.h>

#include <Xinput.h>

namespace Overlay
{
	namespace
	{
		using namespace wc;

		Settings::Data& Cfg() { return Settings::Get(); }
		DebugSwitches   g_dbg;  // [Debug]: read once at plugin load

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

		std::wstring FromUtf8(const std::string& a_s)
		{
			if (a_s.empty()) {
				return {};
			}
			const int    n = ::MultiByteToWideChar(CP_UTF8, 0, a_s.c_str(), static_cast<int>(a_s.size()), nullptr, 0);
			std::wstring out(static_cast<std::size_t>(n), L'\0');
			::MultiByteToWideChar(CP_UTF8, 0, a_s.c_str(), static_cast<int>(a_s.size()), out.data(), n);
			return out;
		}

		std::uint32_t VirtualKeyToDIK(int a_vk)
		{
			if (a_vk <= 0) {
				return 0;
			}
			UINT sc = ::MapVirtualKeyW(static_cast<UINT>(a_vk), MAPVK_VK_TO_VSC_EX);
			if (sc == 0) {
				return 0;
			}
			switch (a_vk) {  // keys Windows doesn't always mark as extended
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
			case VK_RCONTROL:
			case VK_RMENU:
			case VK_DIVIDE:
				sc |= 0xE000;
				break;
			default:
				break;
			}
			if ((sc & 0xFF00) == 0xE000 || (sc & 0xFF00) == 0xE100) {
				return (sc & 0x7F) | 0x80;
			}
			return sc & 0xFF;
		}

		std::atomic<std::uint32_t> g_keyDik{ 0 };

		// DirectInput key codes
		namespace dik
		{
			constexpr std::uint32_t Esc = 0x01, Tab = 0x0F, Enter = 0x1C, NumEnter = 0x9C, Space = 0x39, Backspace = 0x0E;
			constexpr std::uint32_t Left = 0xCB, Right = 0xCD, Up = 0xC8, Down = 0xD0;
			constexpr std::uint32_t A = 0x1E, D = 0x20, W = 0x11, S = 0x1F, R = 0x13, Q = 0x10, E = 0x12, F = 0x21, M = 0x32;
		}

		// ================================================================ from the input thread to the render thread
		struct InputMsg
		{
			enum class Kind : std::uint8_t
			{
				MouseMove,
				MouseButton,
				Wheel,
				Action,
				Collection  // the collection key
			} kind = Kind::Action;
			float x = 0.0f, y = 0.0f;
			int   button = 0;
			bool  down = false;
			Act   act = Act::None;
		};
		std::mutex            g_inputMtx;
		std::vector<InputMsg> g_input;

		void PushInput(const InputMsg& a_m)
		{
			std::lock_guard lk(g_inputMtx);
			if (g_input.size() < 512) {
				g_input.push_back(a_m);
			}
		}

		std::atomic<bool> g_shown{ false };  // a screen is open: written by the render thread only
		std::atomic<bool> g_askCollection{ false };
		std::atomic<bool> g_gameLoaded{ false };
		std::atomic<bool> g_inputDisabled{ false };
		std::atomic<bool> g_keyState[256]{};

		// ================================================================ the game's state (fenced: a failure switches that part off)
		std::atomic<bool> g_gameStateBroken{ false };

		template <class Fn>
		bool Fenced(std::atomic<bool>& a_broken, Fn a_fn, const char* a_what)  // no C++ objects with destructors in here: __try needs that
		{
			if (a_broken) {
				return false;
			}
			__try {
				return a_fn();
			} __except (SehFilter(GetExceptionInformation(), a_what)) {
				a_broken = true;
				return false;
			}
		}

		bool MenuOpen(std::string_view a_name)
		{
			auto* ui = RE::UI::GetSingleton();
			return ui && ui->GetMenuOpen(RE::BSFixedString(a_name));
		}

		bool PlayerInCombat()
		{
			bool combat = false;
			Fenced(g_gameStateBroken, [&]() { auto* pc = RE::PlayerCharacter::GetSingleton(); combat = pc && pc->IsInCombat(); return true; }, "PlayerInCombat");
			return combat;
		}

		// no reading while the game is loading, on the main menu, or in the console
		bool BlockedByMenusRaw()
		{
			for (const auto m : { "MainMenu"sv, "LoadingMenu"sv, "Console"sv, "CreditsMenu"sv }) {
				if (MenuOpen(m)) {
					return true;
				}
			}
			return false;
		}

		// ================================================================ the game's own controls: off while reading
		// (an input layer the way the game's menus do it, and the player-input block scenes use - each fenced on its own)
		auto* g_inputLayer = new RE::BSTSmartPointer<RE::BSInputEnableLayer>();  // never freed: the game may outlive us

		using UEF = RE::UserEvents::USER_EVENT_FLAG;
		constexpr std::int32_t kAllControls = 0xFFF;

		void LayerRaw(bool a_off)
		{
			auto* mgr = RE::BSInputEnableManager::GetSingleton();
			if (!mgr) {
				return;
			}
			auto& layer = *g_inputLayer;
			if (!layer && !mgr->AllocateNewLayer(layer, "CardCollector")) {
				return;
			}
			if (layer) {
				mgr->EnableUserEvent(layer->layerID, static_cast<UEF>(kAllControls), !a_off, RE::UserEvents::SENDER_ID::kMenu);
			}
		}

		bool g_blockSet = false, g_blockWas = false;
		void BlockRaw(bool a_off)
		{
			auto* pc = RE::PlayerControls::GetSingleton();
			if (!pc) {
				return;
			}
			if (a_off && !g_blockSet) {
				g_blockWas = pc->blockPlayerInput;
				pc->blockPlayerInput = true;
				g_blockSet = true;
			} else if (!a_off && g_blockSet) {
				pc->blockPlayerInput = g_blockWas;
				g_blockSet = false;
			}
		}

		std::atomic<bool> g_lockBroken[2]{};
		bool SafeLock(int a_which, void (*a_fn)(bool), bool a_off, const char* a_what)  // no C++ objects here: __try needs that
		{
			if (g_lockBroken[a_which]) {
				return false;
			}
			__try {
				a_fn(a_off);
				return true;
			} __except (SehFilter(GetExceptionInformation(), a_what)) {
				g_lockBroken[a_which] = true;
				return false;
			}
		}

		std::atomic<bool> g_controlsOff{ false };
		void SetGameControls(bool a_off)
		{
			g_controlsOff = a_off;
			if (auto* t = F4SE::GetTaskInterface()) {
				t->AddTask([a_off]() {
					const bool layer = SafeLock(0, LayerRaw, a_off, "GameControls.Layer");
					const bool block = SafeLock(1, BlockRaw, a_off, "GameControls.Block");
					spdlog::info("Game controls {}: input layer {}, player input block {}", a_off ? "off" : "back on", layer ? "ok" : "failed", block ? "ok" : "failed");
				});
			}
		}

		// ================================================================ input thread
		void HandleInput(const Input::Event& a_e)
		{
			const bool shown = g_shown;
			if (g_dbg.logInput && a_e.kind != Input::Kind::MouseMove) {
				spdlog::info("input: kind {} code {:X} down {} y {}", static_cast<int>(a_e.kind), a_e.code, a_e.down, a_e.y);
			}
			InputMsg m;
			if (a_e.kind != Input::Kind::Key) {
				if (!shown) {
					return;
				}
				m.x = a_e.x;
				m.y = a_e.y;
				if (a_e.kind == Input::Kind::MouseMove) {
					m.kind = InputMsg::Kind::MouseMove;
				} else if (a_e.kind == Input::Kind::Wheel) {
					m.kind = InputMsg::Kind::Wheel;
				} else {
					m.kind = InputMsg::Kind::MouseButton;
					m.button = static_cast<int>(a_e.code);
					m.down = a_e.down;
				}
				PushInput(m);
				return;
			}
			if (!a_e.down) {
				return;
			}
			const auto code = a_e.code;
			const auto key = g_keyDik.load();
			if (key != 0 && code == key) {
				if (g_gameLoaded) {
					m.kind = InputMsg::Kind::Collection;
					PushInput(m);
				}
				return;
			}
			if (!shown) {
				return;
			}
			switch (code) {
			case dik::Esc:
			case dik::Backspace: m.act = Act::Back; break;
			case dik::Tab: m.act = Act::Close; break;
			case dik::Space:
			case dik::Enter:
			case dik::NumEnter: m.act = Act::Confirm; break;
			case dik::F: m.act = Act::Skip; break;
			case dik::Left:
			case dik::A: m.act = Act::Left; break;
			case dik::Right:
			case dik::D: m.act = Act::Right; break;
			case dik::Up:
			case dik::W: m.act = Act::Up; break;
			case dik::Down:
			case dik::S: m.act = Act::Down; break;
			case dik::Q: m.act = Act::PrevSet; break;
			case dik::E: m.act = Act::NextSet; break;
			case dik::R: m.act = Act::Another; break;
			case dik::M: m.act = Act::Sound; break;
			default: return;
			}
			PushInput(m);
		}

		void SafeHandleInput(const Input::Event& a_e)
		{
			__try {
				HandleInput(a_e);
			} __except (SehFilter(GetExceptionInformation(), "HandleInput")) {
				g_inputDisabled = true;
			}
		}

		// Keys come from up to three places (the keyboard hook, the game's own input events, Windows' key state) - each
		// press and release counts once, whichever reports it first.
		void OnInputEvent(const Input::Event& a_e)
		{
			if (a_e.kind == Input::Kind::Key) {
				if (a_e.code >= 256 || g_keyState[a_e.code].exchange(a_e.down) == a_e.down) {
					return;
				}
			}
			if (!g_inputDisabled) {
				SafeHandleInput(a_e);
			}
		}

		// ---- Windows' key state, read every frame while Fallout 4 is in front (covers for a hook something else hides)
		bool g_polledDown[256]{};
		bool g_wasInFront = true;

		bool GameWindowInFront()
		{
			HWND  w = ::GetForegroundWindow();
			DWORD pid = 0;
			::GetWindowThreadProcessId(w, &pid);
			return w && pid == ::GetCurrentProcessId();
		}

		void PollKeys()
		{
			const bool front = GameWindowInFront();
			if (!front && g_wasInFront) {
				for (std::uint32_t k = 0; k < 256; ++k) {
					if (g_keyState[k]) {
						OnInputEvent({ Input::Kind::Key, k, false });
					}
				}
			}
			g_wasInFront = front;
			for (int vk = 0x08; vk < 0xFF; ++vk) {
				if (vk == VK_SHIFT || vk == VK_CONTROL || vk == VK_MENU || (vk >= VK_LBUTTON && vk <= VK_XBUTTON2)) {
					continue;
				}
				const bool down = front && (::GetAsyncKeyState(vk) & 0x8000) != 0;
				if (down == g_polledDown[vk]) {
					continue;
				}
				g_polledDown[vk] = down;
				if (!g_gameLoaded) {
					continue;
				}
				const std::uint32_t d = VirtualKeyToDIK(vk);
				if (d && d < 256) {
					OnInputEvent({ Input::Kind::Key, d, down });
				}
			}
		}

		// ---- the game's own input events (keys as Fallout 4 itself sees them)
		class GameKeys final : public RE::BSInputEventUser
		{
		public:
			bool ShouldHandleEvent(const RE::InputEvent* a_e) override { return a_e && a_e->device.get() == RE::INPUT_DEVICE::kKeyboard; }
			void OnButtonEvent(const RE::ButtonEvent* a_e) override
			{
				if (!a_e || a_e->device.get() != RE::INPUT_DEVICE::kKeyboard || a_e->idCode <= 0 || a_e->idCode >= 256) {
					return;
				}
				const int vk = a_e->idCode;  // Fallout 4's keyboard events carry virtual-key codes
				if (vk == VK_SHIFT || vk == VK_CONTROL || vk == VK_MENU) {
					return;
				}
				const std::uint32_t d = VirtualKeyToDIK(vk);
				if (!d || d >= 256) {
					return;
				}
				if (a_e->QJustPressed()) {
					OnInputEvent({ Input::Kind::Key, d, true });
				} else if (a_e->QReleased()) {
					OnInputEvent({ Input::Kind::Key, d, false });
				}
			}
		};
		GameKeys*         g_gameKeys = nullptr;
		std::atomic<bool> g_gameKeysBroken{ false };

		// ================================================================ rendering basics
		ID3D11Device*        g_dev = nullptr;
		ID3D11DeviceContext* g_ctx = nullptr;
		IDXGISwapChain*      g_sc = nullptr;
		bool                 g_imguiReady = false, g_imguiFailed = false;
		float                g_displayW = 1920.0f, g_displayH = 1080.0f;
		float                g_time = 0.0f;
		std::chrono::steady_clock::time_point g_lastFrame{};

		// ================================================================ controller (XInput, read directly)
		using XInputGetState_t = DWORD(WINAPI*)(DWORD, XINPUT_STATE*);
		XInputGetState_t g_xget = nullptr;
		bool             g_xtried = false;
		WORD             g_padLast = 0;
		int              g_padIndex = -1;

		struct Pad
		{
			bool  present = false;
			WORD  pressed = 0;  // went down this frame
			WORD  held = 0;
			float lx = 0, ly = 0, rx = 0, ry = 0, lt = 0, rt = 0;
		};

		float Stick(SHORT a_v)
		{
			const float v = a_v / 32767.0f;
			constexpr float dead = 0.24f;
			return std::fabs(v) < dead ? 0.0f : (v - std::copysign(dead, v)) / (1.0f - dead);
		}

		Pad ReadPad()
		{
			Pad p;
			if (!Cfg().controller) {
				return p;
			}
			if (!g_xtried) {
				g_xtried = true;
				for (const wchar_t* dll : { L"xinput1_4.dll", L"xinput9_1_0.dll", L"xinput1_3.dll" }) {
					if (HMODULE m = ::LoadLibraryW(dll)) {
						g_xget = reinterpret_cast<XInputGetState_t>(::GetProcAddress(m, "XInputGetState"));
						if (g_xget) {
							break;
						}
					}
				}
			}
			if (!g_xget) {
				return p;
			}
			XINPUT_STATE st{};
			bool         got = false;
			if (g_padIndex >= 0) {
				got = g_xget(static_cast<DWORD>(g_padIndex), &st) == ERROR_SUCCESS;
			}
			if (!got) {
				g_padIndex = -1;
				static float nextScan = 0.0f;  // looking for a pad that isn't there is slow: not every frame
				if (g_time < nextScan) {
					return p;
				}
				nextScan = g_time + 2.0f;
				for (DWORD i = 0; i < 4 && !got; ++i) {
					if (g_xget(i, &st) == ERROR_SUCCESS) {
						g_padIndex = static_cast<int>(i);
						got = true;
					}
				}
				if (!got) {
					return p;
				}
			}
			p.present = true;
			p.held = st.Gamepad.wButtons;
			p.pressed = static_cast<WORD>(p.held & ~g_padLast);
			g_padLast = p.held;
			p.lx = Stick(st.Gamepad.sThumbLX);
			p.ly = Stick(st.Gamepad.sThumbLY);
			p.rx = Stick(st.Gamepad.sThumbRX);
			p.ry = Stick(st.Gamepad.sThumbRY);
			p.lt = st.Gamepad.bLeftTrigger / 255.0f;
			p.rt = st.Gamepad.bRightTrigger / 255.0f;
			return p;
		}

		// ================================================================ fonts
		Fonts           g_fonts;
		float           g_fontBuiltFor = 0.0f;
		constexpr float kBigPx = 58.0f, kSmallPx = 26.0f;  // pixels of the 1080 high design they're made for

		float WantedFontUnit() { return (std::min)(g_displayH / 1080.0f, g_displayW / 1700.0f) * (std::max)(1.0f, Cfg().look.textPct / 100.0f); }

		// Letters past Latin (Cyrillic, Greek, Chinese, Japanese, Korean...): Barlow Condensed has none, so the fonts take
		// them from Windows' own fonts. Only the letters actually shown are added; a new one rebuilds the fonts.
		std::set<ImWchar> g_seenChars;
		bool              g_fontsNeedRebuild = false;

		void NoteText(std::string_view a_t)
		{
			const auto* p = reinterpret_cast<const unsigned char*>(a_t.data());
			const auto* e = p + a_t.size();
			while (p < e) {
				std::uint32_t c = *p;
				int           n = 1;
				if (c >= 0xF0) {
					n = 4;
					c &= 0x07;
				} else if (c >= 0xE0) {
					n = 3;
					c &= 0x0F;
				} else if (c >= 0xC0) {
					n = 2;
					c &= 0x1F;
				}
				for (int i = 1; i < n && p + i < e; ++i) {
					c = (c << 6) | (p[i] & 0x3F);
				}
				p += n;
				if (c >= 0x250 && c <= 0xFFFF && g_seenChars.insert(static_cast<ImWchar>(c)).second) {
					g_fontsNeedRebuild = true;
				}
			}
		}

		const ImWchar* GlyphRanges()
		{
			static const ImWchar ranges[] = { 0x0020, 0x024F, 0x0370, 0x03FF, 0x0400, 0x052F, 0x1E00, 0x1EFF, 0x2000, 0x206F, 0x20A0, 0x20CF, 0x2100, 0x214F, 0x2190, 0x21FF, 0 };
			return ranges;
		}

		constexpr const wchar_t* kBoldFonts[] = { L"seguisb.ttf", L"msyhbd.ttc", L"msjhbd.ttc", L"YuGothB.ttc", L"malgunbd.ttf", L"segoeui.ttf", L"msyh.ttc", L"msjh.ttc", L"YuGothM.ttc", L"malgun.ttf", L"simsun.ttc", L"msgothic.ttc" };

		void ApplyFonts()
		{
			auto& io = ImGui::GetIO();
			if (g_imguiReady) {
				ImGui_ImplDX11_InvalidateDeviceObjects();
			}
			io.Fonts->Clear();
			std::error_code   ec;
			const std::string dir = ToUtf8(fs::absolute(fs::path(L"Data\\F4SE\\Plugins\\CardCollector\\Fonts"), ec).wstring()) + "\\";
			const std::string semi = dir + "BarlowCondensed-SemiBold.ttf", med = dir + "BarlowCondensed-Medium.ttf";
			const bool        have = fs::exists(fs::path(FromUtf8(semi)), ec) && fs::exists(fs::path(FromUtf8(med)), ec);
			const float u = WantedFontUnit();
			g_fontBuiltFor = u;
			const auto load = [&](const std::string& a_path, float a_px) -> ImFont* {
				ImFontConfig fc;
				fc.OversampleH = 2;
				fc.OversampleV = 2;
				if (have) {
					return io.Fonts->AddFontFromFileTTF(a_path.c_str(), a_px, &fc, GlyphRanges());
				}
				fc.SizePixels = a_px;
				return io.Fonts->AddFontDefault(&fc);
			};
			// the letters Barlow doesn't have, from Windows' fonts: Segoe UI (Cyrillic, Greek...), Microsoft YaHei and
			// JhengHei (Chinese, and Japanese kana), Yu Gothic (Japanese), Malgun Gothic (Korean)
			static std::vector<ImWchar> extra;
			extra.clear();
			if (!g_seenChars.empty()) {
				ImFontGlyphRangesBuilder b;
				for (const ImWchar c : g_seenChars) {
					b.AddChar(c);
				}
				ImVector<ImWchar> r;
				b.BuildRanges(&r);
				extra.assign(r.begin(), r.end());
			}
			wchar_t winDir[MAX_PATH]{};
			::GetWindowsDirectoryW(winDir, MAX_PATH);
			const fs::path fontsDir = fs::path(winDir) / L"Fonts";
			const auto     merge = [&](bool a_bold, float a_px) {
                if (extra.empty()) {
                    return;
                }
                static const auto&     bold = kBoldFonts;
                static const wchar_t* medium[] = { L"segoeui.ttf", L"msyh.ttc", L"msjh.ttc", L"YuGothM.ttc", L"malgun.ttf", L"seguisb.ttf", L"msyhbd.ttc", L"simsun.ttc", L"msgothic.ttc" };
                const auto            list = a_bold ? std::span<const wchar_t* const>(bold) : std::span<const wchar_t* const>(medium);
                for (const wchar_t* name : list) {
                    const fs::path  path = fontsDir / name;
                    std::error_code ec2;
                    if (!fs::exists(path, ec2)) {
                        continue;
                    }
                    ImFontConfig fc;
                    fc.MergeMode = true;  // only letters the fonts before it lack
                    fc.OversampleH = 1;
                    fc.OversampleV = 1;
                    io.Fonts->AddFontFromFileTTF(ToUtf8(path.wstring()).c_str(), a_px, &fc, extra.data());
                }
			};
			g_fonts.big = load(semi, std::round(kBigPx * u));
			merge(true, std::round(kBigPx * u));
			g_fonts.bold = load(semi, std::round(kSmallPx * u));
			merge(true, std::round(kSmallPx * u));
			g_fonts.medium = load(med, std::round(kSmallPx * u));
			merge(false, std::round(kSmallPx * u));
			g_fontsNeedRebuild = false;
			if (!g_seenChars.empty()) {
				spdlog::info("UI: {} letters beyond Latin taken from Windows' fonts", g_seenChars.size());
			}
			io.FontDefault = g_fonts.bold;
			spdlog::info("UI: fonts made for {:.2f}x ({})", u, have ? "Barlow Condensed" : "MISSING (Data\\F4SE\\Plugins\\CardCollector\\Fonts) - using ImGui's own");
		}

		bool InitImGui()
		{
			IMGUI_CHECKVERSION();
			ImGui::CreateContext();
			auto& io = ImGui::GetIO();
			io.IniFilename = nullptr;
			io.LogFilename = nullptr;
			io.ConfigFlags |= ImGuiConfigFlags_NoMouseCursorChange;
			NoteText(lang::AllText());  // the translation's letters, from the first frame
			ApplyFonts();
			return ImGui_ImplDX11_Init(g_dev, g_ctx);
		}

		// ================================================================ the screens
		ComPtr<ID3D11BlendState> g_addBlend;  // new = there + what's drawn x its alpha

		void SetAddBlend(const ImDrawList*, const ImDrawCmd*)
		{
			if (!g_addBlend) {
				D3D11_BLEND_DESC d{};
				auto&            t = d.RenderTarget[0];
				t.BlendEnable = TRUE;
				t.SrcBlend = D3D11_BLEND_SRC_ALPHA;
				t.DestBlend = D3D11_BLEND_ONE;
				t.BlendOp = D3D11_BLEND_OP_ADD;
				t.SrcBlendAlpha = D3D11_BLEND_ZERO;
				t.DestBlendAlpha = D3D11_BLEND_ONE;
				t.BlendOpAlpha = D3D11_BLEND_OP_ADD;
				t.RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
				g_dev->CreateBlendState(&d, &g_addBlend);
			}
			if (g_addBlend) {
				const float none[4]{};
				g_ctx->OMSetBlendState(g_addBlend.Get(), none, 0xFFFFFFFF);
			}
		}

		class GameHost final : public Host
		{
		public:
			void AddLight(ImDrawList* a_dl, bool a_on) override { a_dl->AddCallback(a_on ? &SetAddBlend : ImDrawCallback_ResetRenderState, nullptr); }
			Pic  Picture(const Card& a_card, int a_height) override { return pictures::Get(a_card.image.empty() ? a_card.video : a_card.image, a_height); }
			Pic  Etched(const Card& a_card, int a_height) override { return pictures::Get(a_card.image.empty() ? a_card.video : a_card.image, a_height, true); }
			Pic  File(const fs::path& a_file, int a_height) override { return pictures::Get(a_file, a_height); }
			Pic  Art(wc::Art a_art) override
			{
				static const fs::path dir = L"Data\\F4SE\\Plugins\\CardCollector\\Art";
				static const fs::path files[] = { dir / L"CardBack.png", dir / L"Foil.png", dir / L"FoilBack.png", dir / L"Emblem.png" };
				return pictures::Get(files[static_cast<int>(a_art)], 1024);
			}
			Pic  Video(const Card& a_card, bool a_sound) override { return video::Get(g_dev, g_ctx, a_card.video, static_cast<int>(g_displayH * 0.74f), a_sound ? Cfg().videoVolume : 0.0f); }
			void Play(Sfx a_sound, float a_volume, float a_pitch) override { sounds::Play(a_sound, a_volume * Cfg().soundVolume, a_pitch); }
			int  Packs(const CardSet& a_set) override { return game::Packs(a_set); }
			void OpenAnother(const CardSet& a_set) override { game::OpenCarried(a_set.folder); }
			void ToggleVideoSound() override
			{
				Cfg().look.videoSound = !Cfg().look.videoSound;
				Settings::Changed();
			}
			void        Seen(const std::string& a_id) override { game::Seen(a_id); }
			std::string T(std::string_view a_key) override { return lang::T(a_key); }
			std::string F(std::string_view a_key, std::initializer_list<std::pair<std::string_view, std::string>> a_args) override { return lang::F(a_key, a_args); }
			void        NoteText(std::string_view a_text) override { Overlay::NoteText(a_text); }
		};
		GameHost g_host;
		View     g_view;

		Collection g_col;  // a copy, made again when it's changed
		int        g_colVersion = -1;

		bool   g_open = false;  // what was applied
		ImVec2 g_mouse{ 0.0f, 0.0f };
		bool   g_leftDown = false;

		// Cursor, input blocking and the game's controls
		void ApplyOpen(bool a_on)
		{
			if (g_open == a_on) {
				return;
			}
			g_open = a_on;
			Input::SetBlocking(a_on && g_dbg.blockInput);
			if (g_dbg.blockInput) {
				if (a_on) {
					Input::Rehook(2);
				}
				SetGameControls(a_on);
			}
			if (a_on) {
				g_mouse = { g_displayW * 0.5f, g_displayH * 0.5f };
			}
			g_leftDown = false;
			std::lock_guard lk(g_inputMtx);
			g_input.clear();
		}

		void AskCollection()
		{
			g_askCollection = true;
		}

		In TakeInput(float a_dt, bool& a_key)
		{
			std::vector<InputMsg> msgs;
			{
				std::lock_guard lk(g_inputMtx);
				msgs.swap(g_input);
			}
			In   in;
			bool collection = g_view.Now() == View::Screen::Collection;
			for (const auto& m : msgs) {
				switch (m.kind) {
				case InputMsg::Kind::MouseMove:
					g_mouse.x = std::clamp(g_mouse.x + m.x * Cfg().mouseSpeed, 0.0f, g_displayW - 1.0f);
					g_mouse.y = std::clamp(g_mouse.y + m.y * Cfg().mouseSpeed, 0.0f, g_displayH - 1.0f);
					break;
				case InputMsg::Kind::MouseButton:
					if (m.button == 0) {
						in.pressed |= m.down && !g_leftDown;
						g_leftDown = m.down;
					} else if (m.button == 1) {
						in.rightPressed |= m.down;
					}
					break;
				case InputMsg::Kind::Wheel: in.wheel += m.y; break;
				case InputMsg::Kind::Action: in.acts.push_back(m.act); break;
				case InputMsg::Kind::Collection: a_key = true; break;
				}
			}
			const Pad pad = ReadPad();
			if (pad.present) {
				const auto on = [&](WORD a_b, Act a_act) {
					if (pad.pressed & a_b) {
						in.acts.push_back(a_act);
					}
				};
				on(XINPUT_GAMEPAD_A, Act::Confirm);
				on(XINPUT_GAMEPAD_B, Act::Back);
				on(XINPUT_GAMEPAD_X, Act::Another);
				on(XINPUT_GAMEPAD_Y, Act::Skip);
				on(XINPUT_GAMEPAD_DPAD_LEFT, Act::Left);
				on(XINPUT_GAMEPAD_DPAD_RIGHT, Act::Right);
				on(XINPUT_GAMEPAD_DPAD_UP, Act::Up);
				on(XINPUT_GAMEPAD_DPAD_DOWN, Act::Down);
				on(XINPUT_GAMEPAD_LEFT_SHOULDER, Act::PrevSet);
				on(XINPUT_GAMEPAD_RIGHT_SHOULDER, Act::NextSet);
				on(XINPUT_GAMEPAD_BACK, Act::Close);
				on(XINPUT_GAMEPAD_START, Act::Sound);
				// the left stick moves the cursor (the thing in hand leans after it), the right one scrolls
				g_mouse.x = std::clamp(g_mouse.x + pad.lx * std::fabs(pad.lx) * g_displayH * 1.1f * a_dt * Cfg().mouseSpeed, 0.0f, g_displayW - 1.0f);
				g_mouse.y = std::clamp(g_mouse.y - pad.ly * std::fabs(pad.ly) * g_displayH * 1.1f * a_dt * Cfg().mouseSpeed, 0.0f, g_displayH - 1.0f);
				if (collection) {
					in.wheel += pad.ry * a_dt * 7.0f;
				}
			}
			in.mouse = g_mouse;
			in.down = g_leftDown;
			return in;
		}

		int g_settingsSeen = -1;
	}

	// ==================================================================== public
	void LoadSettings()
	{
		Settings::Load();
		const auto& c = Settings::Get();
		g_dbg.hookPresent = c.hookPresent;
		g_dbg.blockInput = c.blockInput;
		g_dbg.logInput = c.logInput;
		g_dbg.lowLevelHooks = c.lowLevelHooks;
		spdlog::info("Collection key: {} ({})", Settings::KeyName(c.key), c.key);
	}

	const DebugSwitches& GetDebugSwitches() { return g_dbg; }

	bool InstallInput() { return Input::Install(&OnInputEvent, g_dbg.lowLevelHooks); }

	std::vector<std::string> FontFiles()
	{
		std::error_code          ec;
		std::vector<std::string> out{ ToUtf8(fs::absolute(fs::path(L"Data\\F4SE\\Plugins\\CardCollector\\Fonts\\BarlowCondensed-SemiBold.ttf"), ec).wstring()) };
		wchar_t                  winDir[MAX_PATH]{};
		::GetWindowsDirectoryW(winDir, MAX_PATH);
		for (const wchar_t* name : kBoldFonts) {
			out.push_back(ToUtf8((fs::path(winDir) / L"Fonts" / name).wstring()));
		}
		return out;
	}

	void OnDataLoaded()
	{
		lang::Load(Settings::Get().language);
		game::OnCollectionAsked(&AskCollection);
		game::OnDataLoaded();
		pictures::Start();
		sounds::Load();
		Settings::RegisterMenu();
		const bool keys = Fenced(g_gameKeysBroken, []() {
			auto* mc = RE::MenuControls::GetSingleton();
			if (!mc) {
				return false;
			}
			if (!g_gameKeys) {
				g_gameKeys = new GameKeys();
			}
			mc->RegisterHandler(g_gameKeys);
			return true;
		}, "RegisterGameKeys");
		spdlog::info(keys ? "Keys: listening to the game's own input events too" : "Keys: couldn't listen to the game's input events");
	}

	void OnGameLoaded()
	{
		g_gameLoaded = true;
		game::OnGameLoaded();
		Input::Rehook(1);
	}

	int SehFilter(EXCEPTION_POINTERS* a_info, const char* a_where)
	{
		const auto* rec = a_info ? a_info->ExceptionRecord : nullptr;
		const auto  addr = rec ? reinterpret_cast<std::uintptr_t>(rec->ExceptionAddress) : 0;
		HMODULE     mod = nullptr;
		wchar_t     modPath[MAX_PATH]{};
		if (addr && ::GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, reinterpret_cast<LPCWSTR>(addr), &mod)) {
			::GetModuleFileNameW(mod, modPath, MAX_PATH);
		}
		const auto offset = mod ? addr - reinterpret_cast<std::uintptr_t>(mod) : addr;
		spdlog::critical("CRASH CAUGHT in {}: exception 0x{:08X} at {}+0x{:X} - this part is now switched off so the game keeps running", a_where,
			rec ? static_cast<std::uint32_t>(rec->ExceptionCode) : 0u, ToUtf8(fs::path(modPath).filename().wstring()), offset);
		return EXCEPTION_EXECUTE_HANDLER;
	}

	void OnPresent(IDXGISwapChain* a_sc)
	{
		if (!g_sc) {
			DXGI_SWAP_CHAIN_DESC desc{};
			if (FAILED(a_sc->GetDesc(&desc)) || !desc.OutputWindow) {
				return;
			}
			if (FAILED(a_sc->GetDevice(__uuidof(ID3D11Device), reinterpret_cast<void**>(&g_dev))) || !g_dev) {
				return;
			}
			g_dev->GetImmediateContext(&g_ctx);
			g_sc = a_sc;
			video::Init(g_dev);
			spdlog::info("Attached to the game's swap chain ({}x{})", desc.BufferDesc.Width, desc.BufferDesc.Height);
		}
		if (a_sc != g_sc) {
			return;
		}
		if (const int v = Settings::Version(); v != g_settingsSeen) {
			g_settingsSeen = v;
			g_keyDik = VirtualKeyToDIK(Cfg().key);
		}
		PollKeys();
		const auto now = std::chrono::steady_clock::now();
		float      dt = g_lastFrame.time_since_epoch().count() ? std::chrono::duration<float>(now - g_lastFrame).count() : 1.0f / 60.0f;
		g_lastFrame = now;
		dt = std::clamp(dt, 1.0f / 1000.0f, 0.1f);
		g_time += dt;

		const bool menusBlock = Fenced(g_gameStateBroken, []() { return BlockedByMenusRaw(); }, "Menus");
		const bool playing = g_gameLoaded && !menusBlock;
		if (playing) {
			static float nextTick = 0.0f;
			if (g_time >= nextTick) {
				nextTick = g_time + 1.0f;
				if (auto* t = F4SE::GetTaskInterface()) {
					t->AddTask([]() { game::Tick(); });
				}
			}
			// prices are made up for the player's Charisma while there's a shop to talk to
			static bool talking = false;
			const bool  talk = Fenced(g_gameStateBroken, []() { return MenuOpen("DialogueMenu"sv) || MenuOpen("BarterMenu"sv); }, "Menus");
			if (talk != talking) {
				talking = talk;
				game::ShopTalk(talk);
			}
		}

		// ---- what's to be shown
		bool     key = g_askCollection.exchange(false);
		const In in = TakeInput(dt, key);
		if (!playing) {
			g_view.Close();
		} else {
			if (g_view.Now() != View::Screen::Closed && !Cfg().allowInCombat && PlayerInCombat()) {
				static float last = -10.0f;
				if (g_time - last > 0.5f) {
					last = g_time;
					game::Notify(T("hud.combat"));
				}
				g_view.Close();  // (the cards of a pack being opened are in the collection already)
			} else if (key) {
				if (g_view.Now() == View::Screen::Collection) {
					g_view.Close();
				} else if (g_view.Now() == View::Screen::Closed) {
					if (!Cfg().allowInCombat && PlayerInCombat()) {
						game::Notify(T("hud.combat"));
					} else {
						game::Refresh();  // cards put in since the last look
						game::LookAtPacks();
						g_view.ShowCollection();
					}
				}
			}
			// a pack that's been opened: at once, unless another is still being turned over
			if (g_view.Now() != View::Screen::Opening || g_view.Step() == 6) {
				if (auto o = game::TakeOpened()) {
					g_view.Open(o->set, std::move(o->pull), std::move(o->fresh), std::move(o->count));
				}
			}
		}
		const bool show = g_view.Now() != View::Screen::Closed && !g_imguiFailed;
		const bool wasShown = g_shown.exchange(show);
		ApplyOpen(show);
		if (!show) {
			static bool cleared = true;
			if (wasShown) {
				cleared = false;
			}
			if (!cleared) {
				cleared = true;
				pictures::Clear();
				video::Frame();  // twice: once more than it was asked for
				video::Frame();
			}
			return;
		}

		ID3D11Texture2D* back = nullptr;
		if (FAILED(a_sc->GetBuffer(0, __uuidof(ID3D11Texture2D), reinterpret_cast<void**>(&back))) || !back) {
			return;
		}
		D3D11_TEXTURE2D_DESC bd{};
		back->GetDesc(&bd);
		g_displayW = static_cast<float>(bd.Width);
		g_displayH = static_cast<float>(bd.Height);
		if (!g_imguiReady) {
			if (!InitImGui()) {
				g_imguiFailed = true;
				spdlog::error("ImGui failed to start - the cards can't be shown");
				back->Release();
				return;
			}
			g_imguiReady = true;
		} else if (const float want = WantedFontUnit(); g_fontsNeedRebuild || std::fabs(want - g_fontBuiltFor) > g_fontBuiltFor * 0.03f) {
			ApplyFonts();
		}
		pictures::Frame(g_dev);
		if (const int v = game::Version(); v != g_colVersion) {
			g_colVersion = v;
			g_col = game::Collected();
		}
		const auto lib = game::Cards();

		auto& io = ImGui::GetIO();
		io.DisplaySize = ImVec2(g_displayW, g_displayH);
		io.DeltaTime = dt;
		io.MouseDrawCursor = true;
		io.AddMousePosEvent(g_mouse.x, g_mouse.y);
		ImGui_ImplDX11_NewFrame();
		ImGui::NewFrame();
		g_view.Draw(ImGui::GetBackgroundDrawList(), io.DisplaySize, dt, in, g_host, g_fonts, Cfg().look, *lib, g_col);
		ImGui::Render();
		video::Frame();

		ID3D11RenderTargetView* rtv = nullptr;
		g_dev->CreateRenderTargetView(back, nullptr, &rtv);
		back->Release();
		if (rtv) {
			g_ctx->OMSetRenderTargets(1, &rtv, nullptr);
			ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
			rtv->Release();
		}
	}
}
