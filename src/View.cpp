// Waifu Cards - collectible card packs for Fallout 4
// Copyright (C) 2026 evodube
//
// This program is free software: you can redistribute it and/or modify it under the terms of the GNU General Public
// License as published by the Free Software Foundation, either version 3 of the License, or (at your option) any later
// version. It is distributed WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR
// A PARTICULAR PURPOSE. See LICENSE.txt. Additional permissions: the Modding Exception and the GPL-3.0 Linking
// Exception from CommonLibF4 apply (EXCEPTIONS.txt).

#ifndef IMGUI_DEFINE_MATH_OPERATORS
#	define IMGUI_DEFINE_MATH_OPERATORS
#endif
#include "View.h"

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <cstdio>

namespace wc
{
	namespace
	{
		constexpr float kPi = 3.14159265f;
		constexpr float kCard = 2.0f / 3.0f;   // a card's width to its height
		constexpr float kPack = 0.5625f;       // a pack's
		constexpr float kTearAt = 0.115f;      // where a pack tears, from its top

		// Manga Reader's colours
		constexpr ImU32 kLine = IM_COL32(63, 90, 51, 255);
		constexpr ImU32 kLineSoft = IM_COL32(44, 63, 36, 255);
		constexpr ImU32 kPanel = IM_COL32(10, 15, 10, 240);
		constexpr ImU32 kPanelIn = IM_COL32(18, 26, 17, 255);
		constexpr ImU32 kText = IM_COL32(215, 228, 205, 255);
		constexpr ImU32 kTextDim = IM_COL32(169, 191, 156, 255);
		constexpr ImU32 kTextMuted = IM_COL32(143, 168, 131, 255);

		float Clamp01(float a_x) { return std::clamp(a_x, 0.0f, 1.0f); }
		float Part(float a_t, float a_from, float a_len) { return Clamp01((a_t - a_from) / a_len); }
		float Smooth(float a_x) { return a_x * a_x * (3 - 2 * a_x); }
		float Out(float a_x) { return 1 - (1 - a_x) * (1 - a_x) * (1 - a_x); }
		float In3(float a_x) { return a_x * a_x * a_x; }
		float Over(float a_x)  // a little past the end, and back
		{
			const float c = 1.4f, y = a_x - 1;
			return 1 + (c + 1) * y * y * y + c * y * y;
		}
		float  Mix(float a, float b, float t) { return a + (b - a) * t; }
		ImVec2 Mix(ImVec2 a, ImVec2 b, float t) { return a + (b - a) * t; }
		ImU32  Fade(ImU32 a_c, float a_a) { return (a_c & ~IM_COL32_A_MASK) | (static_cast<ImU32>(std::clamp(((a_c >> IM_COL32_A_SHIFT) & 0xFF) * a_a, 0.0f, 255.0f)) << IM_COL32_A_SHIFT); }
		ImU32  Shade(ImU32 a_c, float a_k, float a_a = 1.0f)  // brighter or darker
		{
			const auto ch = [&](int s) { return static_cast<ImU32>(std::clamp(((a_c >> s) & 0xFF) * a_k, 0.0f, 255.0f)) << s; };
			return ch(IM_COL32_R_SHIFT) | ch(IM_COL32_G_SHIFT) | ch(IM_COL32_B_SHIFT) | (Fade(a_c, a_a) & IM_COL32_A_MASK);
		}
		ImU32 Hue(float a_h, float a_s, float a_v, float a_a)
		{
			float r, g, b;
			ImGui::ColorConvertHSVtoRGB(a_h - std::floor(a_h), a_s, a_v, r, g, b);
			return ImGui::ColorConvertFloat4ToU32(ImVec4(r, g, b, a_a));
		}
		ImU32 Rgb(std::uint32_t a_c, float a_k = 1.0f)
		{
			return Shade(IM_COL32((a_c >> 16) & 255, (a_c >> 8) & 255, a_c & 255, 255), a_k);
		}

		void Chamfer(ImDrawList* a_dl, ImVec2 a_a, ImVec2 a_b, float a_cut, ImU32 a_fill, ImU32 a_border, float a_thick)
		{
			const float  c = (std::min)(a_cut, (std::min)(a_b.x - a_a.x, a_b.y - a_a.y) * 0.5f);
			const ImVec2 p[8] = { { a_a.x + c, a_a.y }, { a_b.x - c, a_a.y }, { a_b.x, a_a.y + c }, { a_b.x, a_b.y - c }, { a_b.x - c, a_b.y }, { a_a.x + c, a_b.y }, { a_a.x, a_b.y - c }, { a_a.x, a_a.y + c } };
			a_dl->AddConvexPolyFilled(p, 8, a_fill);
			if (a_thick > 0) {
				a_dl->AddPolyline(p, 8, a_border, ImDrawFlags_Closed, a_thick);
			}
		}

		std::string Upper(std::string a_s)
		{
			for (auto& c : a_s) {
				if (c >= 'a' && c <= 'z') {
					c = static_cast<char>(c - 32);
				}
			}
			return a_s;
		}

		int Tier(Rarity a_r)  // how much fuss is made of it
		{
			return a_r <= Rarity::R ? 0 : a_r <= Rarity::SR ? 1 : a_r == Rarity::SSR ? 2 : 3;
		}

		std::string Percent(float a_x)
		{
			char b[16];
			const float p = a_x * 100;
			std::snprintf(b, sizeof b, p >= 10 ? "%.0f%%" : p >= 1 ? "%.1f%%" : "%.2f%%", p);
			return b;
		}
	}

	std::uint32_t RarityColor(Rarity a_r, int a_alpha)
	{
		static constexpr std::uint32_t c[kRarities] = { 0xBCC6D2, 0x57A9FF, 0x45D39A, 0xB27CFF, 0xFFC44D, 0xFF5577, 0xFFF0C2 };
		const auto                     v = c[std::clamp(static_cast<int>(a_r), 0, kRarities - 1)];
		return IM_COL32((v >> 16) & 255, (v >> 8) & 255, v & 255, a_alpha);
	}

	// Where a flat thing (a card, a pack) is held: its middle on screen, and how it's turned
	struct View::Pose
	{
		ImVec2 c{};
		float  yaw = 0, pitch = 0, roll = 0;  // yaw: round its upright axis (pi = its back to you)
		float  away = 2.6f;                   // the eye's distance, in heights: less = stronger perspective

		// x, y from its middle in pixels
		[[nodiscard]] ImVec2 At(float a_x, float a_y, float a_h) const
		{
			const float cr = std::cos(roll), sr = std::sin(roll);
			const float x0 = a_x * cr - a_y * sr, y0 = a_x * sr + a_y * cr;
			const float x1 = x0 * std::cos(yaw), z1 = x0 * std::sin(yaw);
			const float y1 = y0 * std::cos(pitch) - z1 * std::sin(pitch), z2 = y0 * std::sin(pitch) + z1 * std::cos(pitch);
			const float k = away * a_h / (away * a_h + z2);
			return c + ImVec2(x1 * k, y1 * k);
		}
	};

	// ================================================================================================ drawing
	// A flat rectangle cut into a grid, so that perspective, light running over it and round corners all work.
	// a_u0..a_v1: only this part of it (its place stays); a_jag: teeth along the top / bottom edge of that part.
	void View::Mesh(const Pose& a_p, float a_w, float a_h, ImTextureID a_tex, const std::function<ImU32(float, float)>& a_col, ImVec2 a_uv0, ImVec2 a_uv1, float a_v0, float a_v1, float a_round,
		float a_jag0, float a_jag1, float a_u0, float a_u1)
	{
		if (a_v1 <= a_v0 || a_u1 <= a_u0) {
			return;
		}
		static thread_local std::vector<float> rows;
		rows.clear();
		const int ny = (std::max)(2, static_cast<int>(26 * (a_v1 - a_v0)));
		for (int i = 0; i <= ny; ++i) {
			rows.push_back(Mix(a_v0, a_v1, static_cast<float>(i) / ny));
		}
		const float rv = a_h > 0 ? a_round / a_h : 0;
		if (rv > 0) {
			for (const float k : { 0.06f, 0.2f, 0.42f, 0.7f, 1.0f }) {
				rows.push_back(rv * k);
				rows.push_back(1 - rv * k);
			}
			std::erase_if(rows, [&](float v) { return v < a_v0 || v > a_v1; });
			std::ranges::sort(rows);
		}
		const int nx = (a_jag0 > 0 || a_jag1 > 0) ? 44 : 18;
		const int nr = static_cast<int>(rows.size());
		_dl->PushTextureID(a_tex);
		_dl->PrimReserve((nr - 1) * nx * 6, nr * (nx + 1));
		const auto base = _dl->_VtxCurrentIdx;
		for (int j = 0; j < nr; ++j) {
			const float v = rows[static_cast<std::size_t>(j)];
			// round corners: the row's ends come in
			float       in = 0;
			const float edge = (std::min)(v, 1 - v) * a_h;
			if (a_round > 0 && edge < a_round) {
				const float d = a_round - edge;
				in = a_round - std::sqrt((std::max)(0.0f, a_round * a_round - d * d));
			}
			for (int i = 0; i <= nx; ++i) {
				const float u = Mix(a_u0, a_u1, static_cast<float>(i) / nx);
				float       vv = v;
				if ((j == 0 && a_jag0 > 0) || (j == nr - 1 && a_jag1 > 0)) {
					const float n = std::sin(u * 91.0f) * 0.5f + std::sin(u * 37.0f + 1.3f) * 0.5f + ((i & 1) ? 0.7f : -0.7f);
					vv += n * (j == 0 ? a_jag0 : a_jag1);
				}
				const float  x = std::clamp((u - 0.5f) * a_w, -a_w * 0.5f + in, a_w * 0.5f - in);
				const float  uu = x / a_w + 0.5f;
				const ImVec2 p = a_p.At(x, (vv - 0.5f) * a_h, a_h);
				_dl->PrimWriteVtx(p, ImVec2(Mix(a_uv0.x, a_uv1.x, uu), Mix(a_uv0.y, a_uv1.y, vv)), a_col(uu, vv));
			}
		}
		for (int j = 0; j < nr - 1; ++j) {
			for (int i = 0; i < nx; ++i) {
				const auto a = base + static_cast<unsigned>(j * (nx + 1) + i), b = a + 1, c = a + static_cast<unsigned>(nx) + 1, d = c + 1;
				for (const auto k : { a, b, d, a, d, c }) {
					_dl->PrimWriteIdx(static_cast<ImDrawIdx>(k));
				}
			}
		}
		_dl->PopTextureID();
	}

	namespace
	{
		// Cut to a card's shape: the middle of the picture
		void Crop(int a_w, int a_h, float a_aspect, ImVec2& a_0, ImVec2& a_1)
		{
			a_0 = { 0, 0 };
			a_1 = { 1, 1 };
			if (a_w <= 0 || a_h <= 0) {
				return;
			}
			const float has = static_cast<float>(a_w) / a_h;
			if (has > a_aspect * 1.01f) {
				const float k = a_aspect / has;
				a_0.x = 0.5f - k * 0.5f;
				a_1.x = 0.5f + k * 0.5f;
			} else if (has < a_aspect * 0.99f) {
				const float k = has / a_aspect;
				a_0.y = 0.5f - k * 0.5f;
				a_1.y = 0.5f + k * 0.5f;
			}
		}
	}

	void View::CardFace(const Pose& a_p, float a_h, const Card& a_card, bool a_play, ImU32 a_tint)
	{
		const float w = a_h * kCard, r = a_h * 0.022f;
		const auto  white = ImGui::GetFontTexUvWhitePixel();
		Pic         pic;
		if (a_play && !a_card.video.empty()) {
			pic = _host->Video(a_card, _look.videoSound);
		}
		if (!pic.id) {
			pic = _host->Picture(a_card, static_cast<int>(a_h));
		}
		if (pic.id) {
			ImVec2 a, b;
			Crop(pic.w, pic.h, kCard, a, b);
			Mesh(a_p, w, a_h, pic.id, [&](float, float) { return a_tint; }, a, b, 0, 1, r);
		} else {
			// still loading: its rarity's colour, breathing
			const float k = 0.25f + 0.06f * std::sin(_time * 5);
			Mesh(a_p, w, a_h, ImGui::GetIO().Fonts->TexID, [&](float, float v) { return Fade(Shade(RarityColor(a_card.rarity), k * (1.3f - v * 0.6f)), (a_tint >> 24) / 255.0f); }, white, white, 0, 1, r);
		}
		// nothing's laid over the picture, whatever its rarity: a card always looks the way it was made
	}

	void View::CardBack(const Pose& a_p, float a_h, const CardSet& a_set, float a_light, ImU32 a_tint)
	{
		const float w = a_h * kCard, r = a_h * 0.022f;
		Pic         pic = a_set.cardBack.empty() ? Pic{} : _host->File(a_set.cardBack, static_cast<int>(a_h));
		if (!pic.id) {
			pic = _host->Art(Art::CardBack);
		}
		// seen from behind, the picture's the right way round only if it's flipped here
		const bool behind = std::cos(a_p.yaw) < 0;
		ImVec2     a, b;
		Crop(pic.w, pic.h, kCard, a, b);
		if (behind) {
			std::swap(a.x, b.x);
		}
		Mesh(a_p, w, a_h, pic.id, [&](float, float) { return a_tint; }, a, b, 0, 1, r);
		if (a_light > 0) {
			const auto  white = ImGui::GetFontTexUvWhitePixel();
			const float pos = std::fmod(_time * 0.22f + a_p.yaw + 40.0f, 1.9f) - 0.45f;
			Mesh(a_p, w, a_h, ImGui::GetIO().Fonts->TexID, [&](float u, float v) {
				const float x = u * 0.72f + v * 0.42f - pos;
				return IM_COL32(255, 255, 255, static_cast<int>(46 * a_light * std::exp(-(x / 0.08f) * (x / 0.08f))));
			}, white, white, 0, 1, r);
		}
	}

	// The wrapper: the set's own picture, or foil in its colour with a card and its name on the front, and the odds on the back
	void View::Pack(const Pose& a_p, float a_h, bool a_front, float a_v0, float a_v1, float a_light, float a_alpha, float a_u0, float a_u1)
	{
		const float w = a_h * kPack;
		const auto  white = ImGui::GetFontTexUvWhitePixel();
		const auto  solid = ImGui::GetIO().Fonts->TexID;
		const auto  own = a_front ? _set.packFront : _set.packBack;
		Pic         pic = own.empty() ? Pic{} : _host->File(own, static_cast<int>(a_h));
		const bool  drawn = pic.id != nullptr;
		const float jag0 = a_v0 > 0 ? 0.005f : 0, jag1 = a_v1 < 1 ? 0.005f : 0;
		ImVec2      a{ 0, 0 }, b{ 1, 1 };
		if (drawn) {
			Crop(pic.w, pic.h, kPack, a, b);
			if (!a_front) {
				std::swap(a.x, b.x);
			}
			Mesh(a_p, w, a_h, pic.id, [&](float, float) { return IM_COL32(255, 255, 255, static_cast<int>(255 * a_alpha)); }, a, b, a_v0, a_v1, 0, jag0, jag1, a_u0, a_u1);
		} else {
			pic = _host->Art(a_front ? Art::Foil : Art::FoilBack);
			const ImU32 c = Fade(Rgb(_set.color, 1.5f), a_alpha);
			if (!a_front) {
				std::swap(a.x, b.x);
			}
			Mesh(a_p, w, a_h, pic.id, [&](float, float v) { return Shade(c, 1.05f - 0.25f * v); }, a, b, a_v0, a_v1, 0, jag0, jag1, a_u0, a_u1);
		}
		// foil catches the light
		const float pos = std::fmod(a_p.yaw * 0.9f + a_p.pitch + _time * 0.10f + 40.0f, 1.9f) - 0.45f;
		const auto  sheen = [&]() {
			Mesh(a_p, w, a_h, solid, [&](float u, float v) {
				const float x = u * 0.8f + v * 0.35f - pos;
				const float s = std::exp(-(x / 0.10f) * (x / 0.10f)) * 0.30f + std::exp(-((x - 0.24f) / 0.035f) * ((x - 0.24f) / 0.035f)) * 0.22f;
				return Hue(u + v * 0.6f + _time * 0.04f, 0.22f, 1.0f, Clamp01(s * a_light * a_alpha));
			}, white, white, (std::max)(a_v0, 0.012f), (std::min)(a_v1, 0.988f), 0, 0, jag1, a_u0, a_u1);
		};
		if (drawn || a_v1 < 0.5f) {
			sheen();
			return;
		}

		// what's printed on it goes through the same turn as the wrapper: drawn flat, then its corners moved
		// (in the middle of the screen: ImGui leaves out text outside the picture)
		const ImVec2 flat = _size * 0.5f;
		const int    from = _dl->VtxBuffer.Size;
		const auto move = [&](int a_from) {
			for (int i = a_from; i < _dl->VtxBuffer.Size; ++i) {
				auto& q = _dl->VtxBuffer[i];
				const ImVec2 d = q.pos - flat;
				q.pos = a_p.At(a_front ? d.x : -d.x, d.y, a_h);
			}
		};
		const float px = a_h / 1024.0f;
		const float real = _u;
		_u = px;  // Text sizes: of the pack
		const ImU32 ink = Fade(IM_COL32(255, 246, 228, 255), a_alpha), dark = Fade(IM_COL32(12, 8, 18, 255), 0.55f * a_alpha);
		const auto  print = [&](float a_y, float a_size, const std::string& a_t, float a_space, ImU32 a_c, float a_max) {
			const float s = (std::min)(1.0f, a_max / (std::max)(1.0f, Width(_fonts.big, a_size, a_t, a_space) / px));
			Text(_fonts.big, a_size * s, flat + ImVec2(3 * px, (a_y + 4) * px), dark, a_t, 0.5f, a_space);
			Text(_fonts.big, a_size * s, flat + ImVec2(0, a_y * px), a_c, a_t, 0.5f, a_space);
		};
		if (a_front) {
			print(-420, 78, Upper(_set.name), 0.05f, ink, 470);
			print(312, 50, _host->F("pack.cards", { { "count", std::to_string(_set.perPack) } }), 0.10f, ink, 470);
			// the rarities it can hold
			float     total = 0;
			for (int i = 0; i < kRarities; ++i) {
				total += _odds[i] > 0 ? Width(_fonts.big, 34, Code(static_cast<Rarity>(i))) / px + 26 : 0;
			}
			float x = -(total - 26) * 0.5f;
			for (int i = 0; i < kRarities; ++i) {
				if (_odds[i] > 0) {
					const auto r = static_cast<Rarity>(i);
					Text(_fonts.big, 34, flat + ImVec2((x + 2) * px, 377 * px), dark, Code(r));
					x += Text(_fonts.big, 34, flat + ImVec2(x * px, 374 * px), Fade(RarityColor(r), a_alpha), Code(r)) / px + 26;
				}
			}
		} else {
			print(-330, 54, Upper(_set.name), 0.05f, ink, 430);
			_dl->AddRectFilled(flat + ImVec2(-205, -240) * px, flat + ImVec2(205, 250) * px, Fade(IM_COL32(10, 8, 16, 255), 0.62f * a_alpha), 14 * px);
			print(-222, 34, _host->T("pack.odds"), 0.10f, Fade(ink, 0.85f), 380);
			float y = -160;
			for (int i = kRarities - 1; i >= 0; --i) {
				const auto  r = static_cast<Rarity>(i);
				const float on = _odds[i] > 0 ? 1.0f : 0.35f;
				Text(_fonts.big, 38, flat + ImVec2(-180, y) * px, Fade(RarityColor(r), a_alpha * on), Code(r));
				Text(_fonts.medium, 27, flat + ImVec2(-104, y + 7) * px, Fade(ink, 0.85f * on), _host->T(std::string("rarity.") + Lower(Code(r))), 0, 0, 195);
				Text(_fonts.big, 30, flat + ImVec2(180, y + 5) * px, Fade(ink, on), _odds[i] > 0 ? Percent(_odds[i]) : "-", 1.0f);
				y += 56;
			}
			print(282, 34, _host->F("pack.cards", { { "count", std::to_string(_set.perPack) } }), 0.10f, ink, 400);
		}
		_u = real;
		move(from);
		if (a_front && _set.cover >= 0 && _set.cover < static_cast<int>(_set.cards.size())) {
			// a card on the front, its bottom corners inside the print
			const float ch = a_h * 0.565f;
			Pose        q = a_p;
			const float dy = -0.010f * a_h;
			const auto& card = _set.cards[static_cast<std::size_t>(_set.cover)];
			// a soft shadow, then the card, both in the pack's own turn: a patch of the pack's rectangle
			const float cw = ch * kCard;
			const float u0 = 0.5f - cw / w * 0.5f, u1 = 0.5f + cw / w * 0.5f, v0 = 0.5f + (dy - ch * 0.5f) / a_h, v1 = 0.5f + (dy + ch * 0.5f) / a_h;
			for (int i = 4; i >= 1; --i) {
				const float g = 0.008f * i;
				Mesh(q, w, a_h, solid, [&](float, float) { return Fade(IM_COL32(0, 0, 0, 40), a_alpha); }, white, white, v0 - g * 0.4f, v1 + g, 0, 0, 0, u0 - g, u1 + g);
			}
			const float e = 0.006f;
			Mesh(q, w, a_h, solid, [&](float u, float v) { return Fade(Shade(IM_COL32(255, 226, 160, 255), 0.75f + 0.35f * std::sin((u + v) * 5 + pos * 4)), a_alpha); }, white, white, v0 - e * kPack, v1 + e * kPack, 0, 0, 0, u0 - e, u1 + e);
			const auto art = _host->Picture(card, static_cast<int>(ch));
			if (art.id) {
				ImVec2 c0, c1;
				Crop(art.w, art.h, kCard, c0, c1);
				// the picture's edges at the patch's: Mesh wants them for the whole rectangle
				const ImVec2 k((c1.x - c0.x) / (u1 - u0), (c1.y - c0.y) / (v1 - v0));
				Mesh(q, w, a_h, art.id, [&](float, float) { return Fade(IM_COL32_WHITE, a_alpha); }, ImVec2(c0.x - u0 * k.x, c0.y - v0 * k.y), ImVec2(c0.x + (1 - u0) * k.x, c0.y + (1 - v0) * k.y), v0, v1, 0, 0, 0, u0, u1);
			} else {
				Mesh(q, w, a_h, solid, [&](float, float) { return Fade(IM_COL32(20, 16, 30, 255), a_alpha); }, white, white, v0, v1, 0, 0, 0, u0, u1);
			}
		}
		sheen();
	}

	// Soft light round a rectangle
	void View::Glow(ImVec2 a_a, ImVec2 a_b, float a_out, ImU32 a_col)
	{
		const auto white = ImGui::GetFontTexUvWhitePixel();
		constexpr int kRing = 5, kArc = 6;
		const ImVec2  corner[4] = { { a_b.x, a_a.y }, { a_b.x, a_b.y }, { a_a.x, a_b.y }, { a_a.x, a_a.y } };
		const int     n = 4 * (kArc + 1);
		_dl->PrimReserve(kRing * n * 6, (kRing + 1) * n);
		const auto base = _dl->_VtxCurrentIdx;
		for (int k = 0; k <= kRing; ++k) {
			const float t = static_cast<float>(k) / kRing;
			const ImU32 c = Fade(a_col, (1 - t) * (1 - t));
			for (int q = 0; q < 4; ++q) {
				for (int i = 0; i <= kArc; ++i) {
					const float g = -kPi * 0.5f + q * kPi * 0.5f + kPi * 0.5f * i / kArc;
					_dl->PrimWriteVtx(corner[q] + ImVec2(std::cos(g), std::sin(g)) * (a_out * t), white, c);
				}
			}
		}
		for (int k = 0; k < kRing; ++k) {
			for (int i = 0; i < n; ++i) {
				const auto a = base + static_cast<unsigned>(k * n + i), b = base + static_cast<unsigned>(k * n + (i + 1) % n), c = a + static_cast<unsigned>(n), d = b + static_cast<unsigned>(n);
				for (const auto x : { a, b, d, a, d, c }) {
					_dl->PrimWriteIdx(static_cast<ImDrawIdx>(x));
				}
			}
		}
	}

	void View::Rays(ImVec2 a_c, float a_r, ImU32 a_col, float a_turn, int a_n)
	{
		const auto white = ImGui::GetFontTexUvWhitePixel();
		_dl->PrimReserve(a_n * 3, a_n * 3);
		for (int i = 0; i < a_n; ++i) {
			const float g = a_turn + 2 * kPi * i / a_n + 0.2f * std::sin(i * 2.4f);
			const float half = (0.05f + 0.045f * std::sin(i * 5.1f + _time * 0.7f)) * 1.5f;
			const float r = a_r * (0.82f + 0.18f * std::sin(i * 3.7f + _time));
			const auto  b = _dl->_VtxCurrentIdx;
			_dl->PrimWriteVtx(a_c, white, a_col);
			_dl->PrimWriteVtx(a_c + ImVec2(std::cos(g - half), std::sin(g - half)) * r, white, a_col & ~IM_COL32_A_MASK);
			_dl->PrimWriteVtx(a_c + ImVec2(std::cos(g + half), std::sin(g + half)) * r, white, a_col & ~IM_COL32_A_MASK);
			for (unsigned k = 0; k < 3; ++k) {
				_dl->PrimWriteIdx(static_cast<ImDrawIdx>(b + k));
			}
		}
	}

	void View::Star(ImVec2 a_c, float a_r, float a_rot, ImU32 a_col)
	{
		// four points, as the cards' frames have them (not convex: a triangle to each point)
		const float k = a_r * 0.16f;
		for (int i = 0; i < 4; ++i) {
			const float g = a_rot + kPi * 0.5f * i;
			const float len = a_r * (i % 2 ? 0.62f : 1.0f);
			const ImVec2 d(std::cos(g), std::sin(g)), n(-d.y, d.x);
			_dl->AddTriangleFilled(a_c + d * len, a_c + n * k, a_c - n * k, a_col);
		}
	}

	void View::Burst(ImVec2 a_c, float a_w, float a_h, int a_n, ImU32 a_col, float a_speed)
	{
		std::uniform_real_distribution<float> f(0, 1);
		for (int i = 0; i < a_n && _bits.size() < 600; ++i) {
			Bit         b;
			const float g = f(_rng) * 2 * kPi;
			b.p = a_c + ImVec2((f(_rng) - 0.5f) * a_w, (f(_rng) - 0.5f) * a_h);
			b.v = ImVec2(std::cos(g), std::sin(g)) * (a_speed * (0.25f + f(_rng)) * _u);
			b.life = 0.6f + f(_rng) * 1.1f;
			b.size = (5 + 15 * f(_rng) * f(_rng)) * _u;
			b.spin = (f(_rng) - 0.5f) * 3;
			b.col = f(_rng) < 0.35f ? IM_COL32(255, 252, 240, 255) : a_col;
			_bits.push_back(b);
		}
	}

	void View::Sparkles(float a_dt)
	{
		for (auto& b : _bits) {
			b.age += a_dt;
			b.p += b.v * a_dt;
			b.v *= std::exp(-2.2f * a_dt);
			b.v.y += 60 * _u * a_dt;
			const float t = b.age / b.life;
			if (t < 1) {
				Star(b.p, b.size * std::sin(kPi * std::sqrt(t)), b.spin * b.age, Fade(b.col, 1 - t * t));
			}
		}
		std::erase_if(_bits, [](const Bit& b) { return b.age >= b.life; });
	}

	// ---- text: a_px in design pixels; a_align 0 left, 0.5 middle, 1 right; a_space between letters (of the size);
	// a_max (design pixels): cut short with "..." past that. Returns its width in pixels.
	ImFont* View::Face(float a_px, bool a_bold) const { return !a_bold ? _fonts.medium : a_px * _u > 30 ? _fonts.big : _fonts.bold; }

	namespace
	{
		const char* Next(const char* a_p, const char* a_e)
		{
			const auto c = static_cast<unsigned char>(*a_p);
			const int  n = c < 0x80 ? 1 : (c >> 5) == 6 ? 2 : (c >> 4) == 14 ? 3 : (c >> 3) == 30 ? 4 : 1;
			return a_p + (std::min)(static_cast<std::ptrdiff_t>(n), a_e - a_p);
		}
	}

	float View::Width(ImFont* a_f, float a_px, const std::string& a_t, float a_space) const
	{
		const float s = a_px * _u;
		float       w = a_f->CalcTextSizeA(s, FLT_MAX, 0, a_t.data(), a_t.data() + a_t.size()).x;
		if (a_space > 0) {
			int n = -1;
			for (const char *p = a_t.data(), *e = p + a_t.size(); p < e; p = Next(p, e)) {
				++n;
			}
			w += (std::max)(0, n) * s * a_space;
		}
		return w;
	}

	float View::Text(ImFont* a_f, float a_px, ImVec2 a_p, ImU32 a_col, const std::string& a_t, float a_align, float a_space, float a_max)
	{
		_host->NoteText(a_t);
		std::string t = a_t;
		if (a_max > 0 && Width(a_f, a_px, t, a_space) > a_max * _u) {
			while (!t.empty() && Width(a_f, a_px, t + "...", a_space) > a_max * _u) {
				t.pop_back();
				while (!t.empty() && (static_cast<unsigned char>(t.back()) & 0xC0) == 0x80) {
					t.pop_back();
				}
				if (!t.empty() && static_cast<unsigned char>(t.back()) >= 0xC0) {
					t.pop_back();
				}
			}
			t += "...";
		}
		const float s = a_px * _u, w = Width(a_f, a_px, t, a_space);
		float       x = a_p.x - w * a_align;
		if (a_space <= 0) {
			_dl->AddText(a_f, s, ImVec2(x, a_p.y), a_col, t.data(), t.data() + t.size());
		} else {
			for (const char *p = t.data(), *e = p + t.size(); p < e;) {
				const char* n = Next(p, e);
				_dl->AddText(a_f, s, ImVec2(x, a_p.y), a_col, p, n);
				x += a_f->CalcTextSizeA(s, FLT_MAX, 0, p, n).x + s * a_space;
				p = n;
			}
		}
		return w;
	}

	ImU32 View::Accent(float a_a) const
	{
		static constexpr ImU32 c[4] = { IM_COL32(124, 211, 74, 255), IM_COL32(255, 182, 65, 255), IM_COL32(79, 209, 232, 255), IM_COL32(255, 126, 182, 255) };
		return Fade(c[std::clamp(_look.accent, 0, 3)], a_a);
	}

	bool View::Hover(ImVec2 a_a, ImVec2 a_b) const { return _in.mouse.x >= a_a.x && _in.mouse.y >= a_a.y && _in.mouse.x < a_b.x && _in.mouse.y < a_b.y; }

	bool View::Button(ImVec2 a_a, ImVec2 a_b, const std::string& a_t, bool a_main, float a_px, bool a_on)
	{
		const bool  over = a_on && Hover(a_a, a_b);
		const ImU32 fill = a_main ? Accent(over ? 0.95f : 0.80f) : over ? Accent(0.22f) : IM_COL32(16, 23, 15, 235);
		Chamfer(_dl, a_a, a_b, 9 * _u, a_on ? fill : IM_COL32(20, 26, 19, 235), a_main ? Accent() : kLine, 1.5f * _u);
		const float h = a_px * _u * 1.18f;
		const ImU32 ink = !a_on ? kTextMuted : a_main ? IM_COL32(12, 18, 10, 255) : kText;
		Text(Face(a_px), a_px, ImVec2((a_a.x + a_b.x) * 0.5f, (a_a.y + a_b.y - h) * 0.5f), ink, Upper(a_t), 0.5f, 0.07f, (a_b.x - a_a.x) / _u - 16);
		if (over && _in.pressed && !_ate) {
			_ate = true;
			_host->Play(Sfx::Click, 0.5f, 1);
			return true;
		}
		return false;
	}

	// A rarity's letters in its colour, on a dark tag
	void View::Badge(ImVec2 a_p, Rarity a_r, float a_px, float a_align)
	{
		const std::string t = Code(a_r);
		const float       w = Width(Face(a_px), a_px, t, 0.04f) + a_px * 0.7f * _u, h = a_px * 1.22f * _u;
		const ImVec2      a(a_p.x - w * a_align, a_p.y);
		Chamfer(_dl, a, a + ImVec2(w, h), a_px * 0.25f * _u, IM_COL32(8, 11, 14, 225), RarityColor(a_r), 1.4f * _u);
		Text(Face(a_px), a_px, ImVec2(a.x + w * 0.5f, a.y + h * 0.02f), RarityColor(a_r), t, 0.5f, 0.04f);
	}

	// ================================================================================================ opening a pack
	void View::Open(const CardSet& a_set, std::vector<int> a_pull, std::vector<char> a_new, std::vector<std::uint32_t> a_count, const Odds& a_chances)
	{
		_set = a_set;
		_pull = std::move(a_pull);
		_new = std::move(a_new);
		_count = std::move(a_count);
		_odds = a_chances;
		_new.resize(_pull.size());
		_count.resize(_pull.size(), 1);
		_at = 0;
		_flip = 0;
		_turning = false;
		_away = -1;
		_faceAt = 0;
		_bits.clear();
		_asked = false;
		_view.clear();
		_step = StepId::Enter;
		_t = 0;
		_screen = _pull.empty() ? Screen::Closed : Screen::Opening;
	}

	void View::Close()
	{
		_screen = Screen::Closed;
		_bits.clear();
		_view.clear();
		_asked = false;
	}

	void View::Go(StepId a_s)
	{
		_step = a_s;
		_t = 0;
		switch (a_s) {
		case StepId::Turn: _host->Play(Sfx::Whoosh, 0.55f, 1.15f); break;
		case StepId::Tear: _host->Play(Sfx::Tear, 0.9f, 1); break;
		case StepId::Rise: _host->Play(Sfx::Slide, 0.7f, 1); break;
		case StepId::Summary:
			_pick = static_cast<int>(_pull.size()) - 1;  // the best one
			_pickAt = _time;
			break;
		default: break;
		}
	}

	void View::Shine(Rarity a_r, ImVec2 a_c, float a_w, float a_h)
	{
		const int tier = Tier(a_r);
		if (tier == 0) {
			return;
		}
		_host->Play(tier == 1 ? Sfx::ShineLow : tier == 2 ? Sfx::ShineHigh : Sfx::ShineTop, tier == 1 ? 0.5f : 0.75f, a_r == Rarity::SR ? 1.12f : a_r == Rarity::LR ? 1.06f : 1.0f);
		Burst(a_c, a_w, a_h, tier == 1 ? 26 : tier == 2 ? 70 : 130, RarityColor(a_r), tier == 1 ? 260.0f : tier == 2 ? 430.0f : 620.0f);
		if (a_r == Rarity::LR) {
			for (int i = 0; i < 6; ++i) {
				Burst(a_c, a_w, a_h, 14, Hue(i / 6.0f, 0.55f, 1, 1), 520);
			}
		}
	}

	void View::TurnCard()
	{
		if (!_turning && _flip <= 0) {
			_turning = true;
			_host->Play(Sfx::Flip, 0.7f, 1);
		}
	}

	void View::DrawOpening(float a_dt)
	{
		const ImVec2 mid = _size * 0.5f;
		const float  packH = 760 * _u, cardH = 780 * _u;
		const ImVec2 cardAt(mid.x, mid.y - 62 * _u);
		const int    n = static_cast<int>(_pull.size());

		bool go = false, skip = false;
		for (const auto a : _in.acts) {
			go |= a == Act::Confirm || a == Act::Right;
			skip |= a == Act::Skip;
			if (a == Act::Sound) {
				_host->ToggleVideoSound();
			}
			if (a == Act::Close || (a == Act::Back && _step >= StepId::Cards)) {
				if (_step == StepId::Summary || a == Act::Close) {
					Close();  // the cards are in the collection already
					return;
				}
				skip = true;
			} else if (a == Act::Back) {
				skip = true;
			}
		}
		if (_step == StepId::Summary) {
			DrawSummary();
			Sparkles(a_dt);
			return;
		}
		if (skip) {
			Go(StepId::Summary);
			Shine(Pulled(n - 1).rarity, ImVec2(_size.x * 0.26f, mid.y), 500 * _u, 760 * _u);
			DrawSummary();
			return;
		}

		// small print along the bottom, once there's something to do
		const auto hint = [&](const std::string& a_key, float a_a) {
			const float k = a_a * (0.72f + 0.28f * std::sin(_time * 3.2f));
			Text(Face(27), 27, ImVec2(mid.x, _size.y - 66 * _u), Fade(kText, k), Upper(_host->T(a_key)), 0.5f, 0.12f);
		};
		if (_step >= StepId::Wait) {
			const ImVec2 b(_size.x - 40 * _u, 86 * _u), a(b.x - 210 * _u, 40 * _u);
			if (Button(a, b, _host->T("open.all"), false, 22)) {
				Go(StepId::Summary);
				Shine(Pulled(n - 1).rarity, ImVec2(_size.x * 0.26f, mid.y), 500 * _u, 760 * _u);
				return;
			}
		}
		const bool click = (_in.pressed && !_ate) || go;
		_t += a_dt;

		for (int i = 0; i < n && _step < StepId::Cards; ++i) {
			(void)_host->Picture(Pulled(i), static_cast<int>(cardH));  // read them while the pack's being opened
		}

		const ImU32 tint = Rgb(_set.color, 1.5f);
		Pose        p;
		p.c = mid;
		p.pitch = _tilt.y * 0.16f;
		const float bob = std::sin(_time * 1.7f) * 6 * _u;

		switch (_step) {
		case StepId::Enter:
		{
			const float k = Over(Part(_t, 0, 0.75f));
			p.c.y = Mix(_size.y + packH * 0.6f, mid.y, k) + bob * k;
			p.yaw = (1 - Out(Part(_t, 0, 0.9f))) * -0.9f + _tilt.x * 0.30f;
			p.roll = (1 - k) * 0.25f;
			Glow(p.c - ImVec2(packH * kPack * (0.1f + 0.9f * std::fabs(std::cos(p.yaw))), packH) * 0.40f, p.c + ImVec2(packH * kPack * (0.1f + 0.9f * std::fabs(std::cos(p.yaw))), packH) * 0.40f, 300 * _u, Fade(tint, 0.42f * k));
			Pack(p, packH, true, 0, 1, 1);
			if (_t > 1.7f || (_t > 0.6f && click)) {
				Go(StepId::Turn);
			}
			break;
		}
		case StepId::Turn:
		case StepId::Wait:
		{
			const float k = _step == StepId::Turn ? Smooth(Part(_t, 0, 0.8f)) : 1.0f;
			p.c.y += bob;
			p.yaw = kPi * k + _tilt.x * 0.30f;
			p.away = 2.0f;
			p.c.y -= std::sin(kPi * k) * 26 * _u;
			Glow(p.c - ImVec2(packH * kPack * (0.1f + 0.9f * std::fabs(std::cos(p.yaw))), packH) * 0.40f, p.c + ImVec2(packH * kPack * (0.1f + 0.9f * std::fabs(std::cos(p.yaw))), packH) * 0.40f, 300 * _u, Fade(tint, 0.42f));
			Pack(p, packH, std::cos(p.yaw) > 0, 0, 1, 1);
			if (_step == StepId::Turn) {
				if (_t > 0.8f) {
					Go(StepId::Wait);
				}
			} else {
				hint("open.tear", Part(_t, 0.1f, 0.4f));
				// where it'll tear: a light running along
				const float x = std::fmod(_time * 0.7f, 1.6f) - 0.3f;
				if (x > 0 && x < 1) {
					Star(p.At((0.5f - x) * packH * kPack, (kTearAt - 0.5f) * packH, packH), 17 * _u * std::sin(kPi * x), 0, IM_COL32(255, 250, 235, 220));
				}
				if (click || (_look.autoOpen && _t > 0.5f)) {
					Go(StepId::Tear);
				}
			}
			break;
		}
		case StepId::Tear:
		{
			// from one side to the other; what's torn off lifts, then goes
			p.yaw = kPi;
			const float k = Smooth(Part(_t, 0.05f, 0.55f));
			const float off = Out(Part(_t, 0.58f, 0.5f));
			const float w = packH * kPack;
			Glow(p.c - ImVec2(w, packH) * 0.40f, p.c + ImVec2(w, packH) * 0.40f, 300 * _u, Fade(tint, 0.42f));
			// light out of the opening
			const ImVec2 lip = p.At(0, (kTearAt - 0.5f) * packH, packH);
			const float  lw = w * 0.46f * k;
			Rays(lip, 620 * _u * k, Fade(IM_COL32(255, 244, 206, 255), 0.34f * k), _time * 0.25f, 22);
			Glow(lip - ImVec2(lw, 2 * _u), lip + ImVec2(lw, 2 * _u), 110 * _u * k, Fade(IM_COL32(255, 250, 230, 255), 0.75f * k));
			Pack(p, packH, false, kTearAt, 1, 1);
			// (its back faces you: the tear runs from its own right side to its left, left to right on screen)
			Pose s = p;
			if (k < 1) {
				Pack(p, packH, false, 0, kTearAt, 1, 1, 0, 1 - k);
			}
			s.roll = 0.20f * k + 0.9f * off;
			s.c = p.c + ImVec2(-20 * _u * k - 330 * _u * off, -26 * _u * k - 300 * _u * off + 240 * _u * off * off);
			Pack(s, packH, false, 0, kTearAt, 1, 1 - In3(off), 1 - k, 1);
			if (_t < 0.6f) {
				Burst(p.At((0.5f - k) * w, (kTearAt - 0.5f) * packH, packH), 8 * _u, 8 * _u, 1, tint, 260);
			}
			if (_t > 0.95f) {
				Go(StepId::Rise);
			}
			break;
		}
		case StepId::Rise:
		{
			p.yaw = kPi;
			const float w = packH * kPack;
			const float up = Smooth(Part(_t, 0, 0.62f)), drop = In3(Part(_t, 0.40f, 0.55f)), grow = Smooth(Part(_t, 0.45f, 0.55f));
			const float h0 = w * 0.90f / kCard;  // the cards as they sit in the wrapper
			const float h = Mix(h0, cardH, grow);
			const float in = p.c.y + (kTearAt - 0.5f) * packH + 14 * _u + h0 * 0.5f;
			Pose        c;
			c.c = ImVec2(mid.x, Mix(Mix(in, in - h0 * 0.62f, up), cardAt.y, grow));
			const ImVec2 lip(p.c.x, p.c.y + (kTearAt - 0.5f) * packH + drop * _size.y * 0.9f);
			Rays(ImVec2(p.c.x, p.c.y + (kTearAt - 0.5f) * packH), 620 * _u, Fade(IM_COL32(255, 244, 206, 255), 0.34f * (1 - drop)), _time * 0.25f, 22);
			for (int i = (std::min)(n, 5) - 1; i >= 0; --i) {
				Pose q = c;
				q.c += ImVec2(i * 3.0f, i * -3.0f) * _u;
				CardBack(q, h, _set, i == 0 ? 1.0f : 0.0f, i ? IM_COL32(150, 150, 160, 255) : IM_COL32_WHITE);
			}
			p.c.y += drop * _size.y * 0.9f;
			p.roll = drop * 0.12f;
			if (drop < 1) {
				Pack(p, packH, false, kTearAt, 1, 1, 1 - drop * 0.5f);
			}
			if (_t > 1.02f) {
				Go(StepId::Cards);
			}
			break;
		}
		case StepId::Cards:
		{
			const Card& card = Pulled(_at);
			const int   tier = Tier(card.rarity);
			const ImU32 col = RarityColor(card.rarity);
			const float cw = cardH * kCard;

			// the row along the bottom: a place for each
			const float sh = 118 * _u, sw = sh * kCard, gap = 12 * _u;
			const float x0 = mid.x - (n * sw + (n - 1) * gap) * 0.5f, sy = _size.y - 112 * _u;
			const auto  place = [&](int i) { return ImVec2(x0 + i * (sw + gap) + sw * 0.5f, sy); };
			if (_turning) {
				_flip = (std::min)(1.0f, _flip + a_dt / (tier >= 2 ? 0.75f : 0.5f));
				if (_flip >= 1) {
					_turning = false;
					_faceAt = 0;
				}
			}
			const float f = Smooth(_flip);
			if (_flip >= 1) {
				_faceAt += a_dt;
			}
			// a hint of what's coming, before it's turned: something shows round the edges of the good ones
			const float tell = tier >= 1 ? 0.30f + 0.12f * tier + 0.10f * std::sin(_time * 5) : 0.0f;
			const float shown = Clamp01(f * 2 - 1);
			const float leave = _away >= 0 ? Smooth(_away) : 0;
			const float lit = (tier == 0 ? 0.22f * shown : Mix(tell, 0.9f, shown)) * (1 - leave);
			if (tier >= 3 && shown > 0) {
				Rays(cardAt, 980 * _u * shown, Fade(col, 0.34f * shown * (1 - leave)), _time * 0.16f, 26);
				Rays(cardAt, 860 * _u * shown, card.rarity == Rarity::LR ? Hue(_time * 0.12f, 0.5f, 1, 0.26f * shown * (1 - leave)) : Fade(IM_COL32_WHITE, 0.12f * shown * (1 - leave)), -_time * 0.11f, 17);
			} else if (tier == 2 && shown > 0) {
				Rays(cardAt, 820 * _u * shown, Fade(col, 0.24f * shown * (1 - leave)), _time * 0.13f, 20);
			}
			if (lit > 0) {
				// (as wide as the card looks while it turns, or there'd be a hole in the light)
				const float side = _turning ? 0.12f + 0.88f * std::fabs(std::cos(kPi * f)) : 1.0f;
				Glow(cardAt - ImVec2(cw * side, cardH) * 0.49f, cardAt + ImVec2(cw * side, cardH) * 0.49f, Mix(90, 190, shown) * _u, Fade(card.rarity == Rarity::LR ? Hue(_time * 0.15f, 0.45f, 1, 1) : col, lit));
			}
			// (after the light, which must not fall on the cards)
			for (int i = 0; i < n; ++i) {
				const ImVec2 a = place(i) - ImVec2(sw, sh) * 0.5f, b = a + ImVec2(sw, sh);
				if (i < _at) {
					Pose q;
					q.c = place(i);
					CardFace(q, sh, Pulled(i), false);
					_dl->AddRect(a, b, RarityColor(Pulled(i).rarity), 3 * _u, 0, 2 * _u);
				} else {
					_dl->AddRectFilled(a, b, IM_COL32(10, 14, 18, 120), 3 * _u);
					_dl->AddRect(a, b, IM_COL32(200, 215, 190, i == _at ? 110 : 45), 3 * _u, 0, 1.5f * _u);
				}
			}

			// the ones still to come, under it
			for (int i = (std::min)(n - 1 - _at, 4); i >= 1; --i) {
				Pose q;
				q.c = cardAt + ImVec2(i * 4.0f, i * -4.0f) * _u;
				if (_flip > 0 || _turning) {
					// they keep out of the way of what you're looking at
					const float k = Clamp01(f * 1.4f) * (1 - leave);
					q.c.x += 0;
					CardBack(q, cardH * (1 - 0.03f * k), _set, 0, IM_COL32(120, 120, 135, 255));
				} else {
					CardBack(q, cardH, _set, 0, IM_COL32(150, 150, 160, 255));
				}
			}
			Pose  q;
			float h = cardH;
			q.c = cardAt;
			q.yaw = kPi * (1 - f) + _tilt.x * 0.26f;
			q.pitch = _tilt.y * 0.18f;
			q.away = 2.1f;
			if (_turning) {
				h *= 1 + 0.07f * std::sin(kPi * f);
			}
			if (_away >= 0) {
				q.c = Mix(cardAt, place(_at), leave) - ImVec2(0, std::sin(kPi * leave) * 60 * _u);
				q.yaw *= 1 - leave;
				q.pitch *= 1 - leave;
				h = Mix(cardH, sh, leave);
				if (_at + 1 < n) {  // the next one's already there
					Pose r;
					r.c = cardAt;
					CardBack(r, cardH, _set, 1);
				}
			}
			const bool was = std::cos(q.yaw) > 0;
			if (was) {
				CardFace(q, h, card, _flip > 0);
			} else {
				CardBack(q, h, _set, 1);
			}
			if (_turning && was && _faceAt == 0) {  // just come round
				_faceAt = 0.001f;
				Shine(card.rarity, cardAt, cw, cardH);
			}
			Sparkles(a_dt);

			// who it is
			if (_flip >= 1 && _away < 0) {
				const float  a = Smooth(Part(_faceAt, 0.02f, 0.25f));
				const ImVec2 at(cardAt.x + cw * 0.5f + 54 * _u, cardAt.y - 128 * _u);
				const float  dx = (1 - a) * 24 * _u, room = (_size.x - at.x) / _u - 40;
				Text(_fonts.big, 92, at + ImVec2(dx, 0), Fade(col, a), Code(card.rarity), 0, 0.02f);
				Text(Face(30), 30, at + ImVec2(dx, 104 * _u), Fade(col, a), Upper(_host->T(std::string("rarity.") + Lower(Code(card.rarity)))), 0, 0.10f, room);
				_dl->AddRectFilled(at + ImVec2(dx, 150 * _u), at + ImVec2(dx + 64 * _u, 153 * _u), Fade(col, a * 0.7f));
				Text(_fonts.big, 46, at + ImVec2(dx, 166 * _u), Fade(kText, a), card.name, 0, 0, room);
				const bool fresh = _new[static_cast<std::size_t>(_at)] != 0;
				Text(Face(27), 27, at + ImVec2(dx, 226 * _u), Fade(fresh ? Accent() : kTextMuted, a),
					fresh ? Upper(_host->T("open.new")) : _host->F("open.count", { { "count", std::to_string(_count[static_cast<std::size_t>(_at)]) } }), 0, fresh ? 0.10f : 0.03f, room);
				Text(Face(30), 30, ImVec2(cardAt.x - cw * 0.5f - 54 * _u, cardAt.y - 20 * _u), Fade(kTextDim, a), std::to_string(_at + 1) + " / " + std::to_string(n), 1, 0.06f);
			}

			if (_away >= 0) {
				_away += a_dt / 0.34f;
				if (_away >= 1) {
					_away = -1;
					++_at;
					_flip = 0;
					_faceAt = 0;
					if (_at >= n) {
						_at = n;
						Go(StepId::Summary);
						return;
					}
				}
			} else if (_flip <= 0 && !_turning) {
				if (click || (_look.autoReveal && _t > 0.35f)) {
					TurnCard();
					_t = 0;
				} else if (_at == 0) {
					Text(Face(27), 27, ImVec2(cardAt.x + cw * 0.5f + 54 * _u, cardAt.y - 16 * _u), Fade(kText, 0.72f + 0.28f * std::sin(_time * 3.2f)), Upper(_host->T("open.turn")), 0, 0.12f);
				}
			} else if (_flip >= 1) {
				const float hold = card.video.empty() ? (tier >= 2 ? 2.6f : 1.3f) : 4.0f;
				if ((click && _faceAt > 0.15f) || (_look.autoReveal && _faceAt > hold)) {
					_away = 0;
					_t = 0;
					_host->Play(Sfx::Whoosh, 0.3f, 1.5f);
				}
			}
			return;
		}
		default: break;
		}
		Sparkles(a_dt);
	}

	// Everything the pack held: one of them big on the left (playing, if it moves), the rest as stills
	void View::DrawSummary()
	{
		const int n = static_cast<int>(_pull.size());
		for (const auto a : _in.acts) {
			const int was = _pick;
			if (a == Act::Left) {
				_pick = (_pick + n - 1) % n;
			} else if (a == Act::Right) {
				_pick = (_pick + 1) % n;
			} else if (a == Act::Up && _pick >= 5) {
				_pick -= 5;
			} else if (a == Act::Down && _pick + 5 < n) {
				_pick += 5;
			}
			if (was != _pick) {
				_pickAt = _time;
				_host->Play(Sfx::Click, 0.35f, 1.2f);
			}
		}
		_pick = std::clamp(_pick, 0, n - 1);
		const Card&  card = Pulled(_pick);
		const float  h = 790 * _u, w = h * kCard;
		const float  gw = 172 * _u, gh = gw / kCard, gap = 20 * _u;
		const float  gridW = 5 * gw + 4 * gap, all = w + 90 * _u + gridW;
		const float  left = (_size.x - all) * 0.5f;
		const ImVec2 big(left + w * 0.5f, _size.y * 0.5f - 34 * _u);
		const float  gx = left + w + 90 * _u;
		const ImU32  col = RarityColor(card.rarity);
		const int    tier = Tier(card.rarity);
		if (tier >= 2) {
			Rays(big, 760 * _u, Fade(col, 0.20f), _time * 0.13f, 22);
		}
		Glow(big - ImVec2(w, h) * 0.49f, big + ImVec2(w, h) * 0.49f, 130 * _u, Fade(card.rarity == Rarity::LR ? Hue(_time * 0.15f, 0.45f, 1, 1) : col, tier == 0 ? 0.25f : 0.6f));
		Pose p;
		p.c = big;
		p.yaw = _tilt.x * 0.24f + (1 - Out(Part(_time - _pickAt, 0, 0.35f))) * 0.7f;
		p.pitch = _tilt.y * 0.16f;
		p.away = 2.2f;
		CardFace(p, h, card, true);
		const std::string under = card.name + "  ·  " + _host->T(std::string("rarity.") + Lower(Code(card.rarity)));
		Text(Face(30), 30, ImVec2(big.x, big.y + h * 0.5f + 22 * _u), kText, under, 0.5f, 0.02f, w / _u + 40);

		// title, and how the set's coming along
		const float top = big.y - h * 0.5f;
		Text(_fonts.big, 44, ImVec2(gx, top - 4 * _u), kText, Upper(_set.name), 0, 0.05f, gridW / _u * 0.7f);
		const auto* set = _lib->Find(_set.folder);
		const int   have = _col->Found(set ? *set : _set), of = static_cast<int>((set ? *set : _set).cards.size());
		Text(Face(28), 28, ImVec2(gx + gridW, top + 10 * _u), kTextDim, std::to_string(have) + " / " + std::to_string(of), 1, 0.04f);
		const ImVec2 ba(gx, top + 58 * _u), bb(gx + gridW, top + 66 * _u);
		_dl->AddRectFilled(ba, bb, Accent(0.16f), 4 * _u);
		if (have > 0) {
			_dl->AddRectFilled(ba, ImVec2(ba.x + (bb.x - ba.x) * have / (std::max)(1, of), bb.y), Accent(), 4 * _u);
		}

		const float gy = top + 92 * _u;
		for (int i = 0; i < n; ++i) {  // all their light first: it mustn't fall on the card next door
			const ImVec2 a(gx + (i % 5) * (gw + gap), gy + (i / 5) * (gh + gap)), b = a + ImVec2(gw, gh);
			const auto   r = Pulled(i).rarity;
			if (Tier(r) > 0) {
				Glow(a + ImVec2(4, 4) * _u, b - ImVec2(4, 4) * _u, (Tier(r) >= 2 ? 26 : 16) * _u, Fade(r == Rarity::LR ? Hue(_time * 0.15f + i * 0.1f, 0.45f, 1, 1) : RarityColor(r), 0.55f * Out(Part(_t, 0.03f * i, 0.3f))));
			}
		}
		for (int i = 0; i < n; ++i) {
			const ImVec2 a(gx + (i % 5) * (gw + gap), gy + (i / 5) * (gh + gap)), b = a + ImVec2(gw, gh);
			const auto   r = Pulled(i).rarity;
			const float  in = Out(Part(_t, 0.03f * i, 0.3f));
			const bool   over = Hover(a, b);
			if (over && !_ate && _in.pressed && _pick != i) {
				_ate = true;
				_pick = i;
				_pickAt = _time;
				_host->Play(Sfx::Click, 0.35f, 1.2f);
			}
			Pose q;
			q.c = (a + b) * 0.5f + ImVec2(0, (1 - in) * 30 * _u);
			CardFace(q, gh * (over ? 1.03f : 1.0f), Pulled(i), false, IM_COL32(255, 255, 255, static_cast<int>(255 * in)));
			if (i == _pick) {
				_dl->AddRect(a - ImVec2(5, 5) * _u, b + ImVec2(5, 5) * _u, Accent(), 7 * _u, 0, 3 * _u);
			}
			if (_new[static_cast<std::size_t>(i)]) {
				const std::string t = Upper(_host->T("card.new"));
				const float       tw = Width(Face(18), 18, t, 0.06f) + 14 * _u;
				Chamfer(_dl, ImVec2(b.x - tw - 6 * _u, a.y + 6 * _u), ImVec2(b.x - 6 * _u, a.y + 30 * _u), 5 * _u, Accent(in), Accent(in), 0);
				Text(Face(18), 18, ImVec2(b.x - 6 * _u - tw * 0.5f, a.y + 7 * _u), Fade(IM_COL32(12, 18, 10, 255), in), t, 0.5f, 0.06f);
			}
		}
		_t += _dt;

		// what now
		const int   more = _host->Packs(_set);
		const float by = gy + 2 * gh + gap + 40 * _u, bh = 62 * _u;
		bool        another = false;
		for (const auto a : _in.acts) {
			another |= a == Act::Another;
			if (a == Act::Confirm) {
				if (more > 0) {
					another = true;
				} else {
					Close();
					return;
				}
			}
		}
		if (_asked && _time - _askedAt > 3) {
			_asked = false;  // nothing came of it
		}
		const float third = (gridW - 2 * gap) / 3;
		another |= Button(ImVec2(gx, by), ImVec2(gx + third, by + bh), more > 0 ? _host->F("open.another", { { "count", std::to_string(more) } }) : _host->T("open.nomore"), more > 0, 23, more > 0 && !_asked);
		if (another && more > 0 && !_asked) {
			_asked = true;
			_askedAt = _time;
			_host->OpenAnother(_set);
		}
		if (Button(ImVec2(gx + third + gap, by), ImVec2(gx + 2 * third + gap, by + bh), _host->T("open.collection"), false, 23)) {
			ShowCollection(_set.folder);
			return;
		}
		if (Button(ImVec2(gx + 2 * (third + gap), by), ImVec2(gx + gridW, by + bh), _host->T("open.done"), more <= 0, 23)) {
			Close();
		}
	}

	// ================================================================================================ the collection
	void View::ShowCollection(std::string_view a_folder)
	{
		_screen = Screen::Collection;
		_bits.clear();
		_view.clear();
		if (!a_folder.empty()) {
			_folder = a_folder;
		}
		_filter = -1;
		_scroll = _scrollTo = 0;
		_sel = -1;
		_selShown = false;
		_barHeld = false;
		_enterAt = _time;
	}

	void View::DrawCollection(float a_dt)
	{
		const float screenU = _u;
		_u = screenU * (_look.textPct / 100.0f);
		const float  H = _size.y * _look.windowPct / 100.0f;
		const float  W = (std::min)(H * 1.62f, _size.x * 0.97f);
		const ImVec2 a((_size.x - W) * 0.5f, (_size.y - H) * 0.5f + (1 - Out(Part(_time - _enterAt, 0, 0.25f))) * 24 * _u), b = a + ImVec2(W, H);
		Chamfer(_dl, a, b, 18 * _u, kPanel, kLine, 1.5f * _u);

		// while a card's shown big, the window behind it hears nothing
		const In real = _in;
		const bool behind = !_view.empty();
		if (behind) {
			_in.pressed = _in.down = _in.rightPressed = false;
			_in.wheel = 0;
			_in.acts.clear();
			_in.mouse = ImVec2(-1, -1);
		}

		const auto& sets = _lib->sets;
		int         cur = 0;
		for (std::size_t i = 0; i < sets.size(); ++i) {
			if (Lower(sets[i].folder) == Lower(_folder)) {
				cur = static_cast<int>(i);
			}
		}
		if (!sets.empty()) {
			_folder = sets[static_cast<std::size_t>(cur)].folder;
		}
		const auto pick = [&](int i) {
			if (i != cur) {
				_scroll = _scrollTo = 0;
				_sel = -1;
				_filter = -1;
			}
			cur = i;
			_folder = sets[static_cast<std::size_t>(i)].folder;
		};
		bool close = false;
		int  step = 0, row = 0;
		bool confirm = false, another = false;
		for (const auto x : _in.acts) {
			switch (x) {
			case Act::Back:
			case Act::Close: close = true; break;
			case Act::PrevSet:
			case Act::NextSet:
				if (!sets.empty()) {
					pick((cur + (x == Act::NextSet ? 1 : static_cast<int>(sets.size()) - 1)) % static_cast<int>(sets.size()));
					_host->Play(Sfx::Click, 0.4f, 1);
				}
				break;
			case Act::Left: --step; break;
			case Act::Right: ++step; break;
			case Act::Up: --row; break;
			case Act::Down: ++row; break;
			case Act::Confirm: confirm = true; break;
			case Act::Another: another = true; break;
			case Act::Sound: _host->ToggleVideoSound(); break;
			default: break;
			}
		}

		// ---- the title bar: all the sets together
		const float pad = 30 * _u, head = 92 * _u;
		int         found = 0;
		for (const auto& s : sets) {
			found += _col->Found(s);
		}
		const int total = static_cast<int>(_lib->Cards());
		const float tw = Text(_fonts.big, 40, ImVec2(a.x + pad, a.y + 22 * _u), kText, Upper(_host->T("col.title")), 0, 0.09f);
		_dl->AddRectFilled(ImVec2(a.x + pad + tw + 20 * _u, a.y + 45 * _u), ImVec2(a.x + pad + tw + 44 * _u, a.y + 48 * _u), kLine);
		Text(Face(26), 26, ImVec2(a.x + pad + tw + 60 * _u, a.y + 31 * _u), kTextDim,
			_host->F("col.sub", { { "found", std::to_string(found) }, { "total", std::to_string(total) }, { "packs", std::to_string(_col->opened) } }), 0, 0.03f, (b.x - a.x - tw) / _u - 220);
		{
			const ImVec2 x(b.x - 48 * _u, a.y + head * 0.5f);
			const float  r = 11 * _u;
			const bool   over = Hover(x - ImVec2(r, r) * 2, x + ImVec2(r, r) * 2);
			if (over) {
				_dl->AddCircleFilled(x, r * 2, Accent(0.16f), 32);
			}
			_dl->AddLine(x - ImVec2(r, r), x + ImVec2(r, r), over ? kText : kTextDim, 2.6f * _u);
			_dl->AddLine(x + ImVec2(r, -r), x + ImVec2(-r, r), over ? kText : kTextDim, 2.6f * _u);
			if (over && _in.pressed) {
				close = true;
				_ate = true;
			}
		}
		_dl->AddLine(ImVec2(a.x, a.y + head), ImVec2(b.x, a.y + head), kLine, 1.5f * _u);
		if (close) {
			_u = screenU;
			_in = real;
			Close();
			return;
		}
		if (sets.empty()) {
			Text(Face(30), 30, ImVec2((a.x + b.x) * 0.5f, a.y + H * 0.44f), kText, _host->T("col.empty"), 0.5f);
			Text(Face(24, false), 24, ImVec2((a.x + b.x) * 0.5f, a.y + H * 0.44f + 48 * _u), kTextMuted, _host->T("col.empty.how"), 0.5f, 0.02f, W / _u - 80);
			_u = screenU;
			_in = real;
			return;
		}

		// ---- the sets, down the left
		const float  sideW = 350 * _u;
		const ImVec2 sa(a.x, a.y + head), sb(a.x + sideW, b.y);
		_dl->AddLine(ImVec2(sb.x, sa.y), ImVec2(sb.x, sb.y), kLine, 1.5f * _u);
		_dl->PushClipRect(sa + ImVec2(1, 1), sb - ImVec2(1, 14 * _u), true);
		const float rowH = 112 * _u;
		{
			const float room = sb.y - sa.y - 28 * _u, need = rowH * sets.size();
			if (Hover(sa, sb) && _in.wheel != 0) {
				_sideTo -= _in.wheel * rowH;
			}
			_sideTo = std::clamp(_sideTo, 0.0f, (std::max)(0.0f, need - room));
			_side += (_sideTo - _side) * (1 - std::exp(-16 * a_dt));
		}
		for (std::size_t i = 0; i < sets.size(); ++i) {
			const auto&  s = sets[i];
			const ImVec2 ra(sa.x + 14 * _u, sa.y + 14 * _u + rowH * i - _side), rb(sb.x - 14 * _u, ra.y + rowH - 10 * _u);
			if (rb.y < sa.y || ra.y > sb.y) {
				continue;
			}
			const bool on = static_cast<int>(i) == cur, over = Hover(ra, rb);
			if (on || over) {
				Chamfer(_dl, ra, rb, 9 * _u, Accent(on ? 0.16f : 0.08f), Accent(on ? 0.9f : 0.3f), 1.5f * _u);
			}
			if (over && _in.pressed && !_ate) {
				_ate = true;
				pick(static_cast<int>(i));
				_host->Play(Sfx::Click, 0.4f, 1);
			}
			_dl->AddRectFilled(ra + ImVec2(14, 16) * _u, ImVec2(ra.x + 20 * _u, rb.y - 16 * _u), Rgb(s.color, 1.2f), 2 * _u);
			const int   have = _col->Found(s), of = static_cast<int>(s.cards.size());
			const int   packs = _host->Packs(s);
			const float tx = ra.x + 34 * _u, right = rb.x - 16 * _u;
			Text(Face(27), 27, ImVec2(tx, ra.y + 12 * _u), on ? kText : kTextDim, s.name, 0, 0.02f, (right - tx) / _u);
			Text(Face(21), 21, ImVec2(tx, ra.y + 45 * _u), kTextMuted, std::to_string(have) + " / " + std::to_string(of), 0, 0.03f);
			if (packs > 0) {
				Text(Face(21), 21, ImVec2(right, ra.y + 45 * _u), Accent(), _host->F("col.packs", { { "count", std::to_string(packs) } }), 1, 0.03f);
			}
			const ImVec2 pa(tx, rb.y - 21 * _u), pb(right, rb.y - 15 * _u);
			_dl->AddRectFilled(pa, pb, Accent(0.15f), 3 * _u);
			if (have > 0) {
				_dl->AddRectFilled(pa, ImVec2(pa.x + (pb.x - pa.x) * have / of, pb.y), have == of ? IM_COL32(255, 196, 77, 255) : Accent(), 3 * _u);
			}
		}
		_dl->PopClipRect();

		// ---- the set: its progress, a button for its packs, and the rarities (click one to see only those)
		const auto&  s = sets[static_cast<std::size_t>(cur)];
		const float  mx = sb.x + 28 * _u, mr = b.x - 28 * _u;
		float        y = sa.y + 22 * _u;
		const int    have = _col->Found(s), of = static_cast<int>(s.cards.size()), packs = _host->Packs(s);
		const float  bw = 270 * _u;
		Text(_fonts.big, 38, ImVec2(mx, y), kText, s.name, 0, 0.02f, (mr - mx - bw) / _u - 170);
		Text(_fonts.big, 34, ImVec2(mr - bw - 24 * _u, y + 3 * _u), have == of ? IM_COL32(255, 196, 77, 255) : Accent(), std::to_string(of ? have * 100 / of : 0) + "%", 1, 0.02f);
		if (Button(ImVec2(mr - bw, y - 2 * _u), ImVec2(mr, y + 50 * _u), packs > 0 ? _host->F("col.open", { { "count", std::to_string(packs) } }) : _host->T("col.nopacks"), packs > 0, 22, packs > 0) || (another && packs > 0)) {
			_host->OpenAnother(s);
		}
		y += 66 * _u;
		_dl->AddRectFilled(ImVec2(mx, y), ImVec2(mr, y + 8 * _u), Accent(0.15f), 4 * _u);
		if (have > 0) {
			_dl->AddRectFilled(ImVec2(mx, y), ImVec2(mx + (mr - mx) * have / of, y + 8 * _u), have == of ? IM_COL32(255, 196, 77, 255) : Accent(), 4 * _u);
		}
		y += 26 * _u;
		{
			const float chipH = 60 * _u, gap = 10 * _u;
			const float cw = (mr - mx - gap * kRarities) / (kRarities + 1);
			for (int i = -1; i < kRarities; ++i) {
				const auto   r = static_cast<Rarity>((std::max)(0, i));
				const int    n = i < 0 ? of : s.Count(r), f = i < 0 ? have : _col->Found(s, r);
				const ImVec2 ca(mx + (i + 1) * (cw + gap), y), cb = ca + ImVec2(cw, chipH);
				const bool   on = _filter == i, over = n > 0 && Hover(ca, cb);
				const ImU32  c = i < 0 ? Accent() : RarityColor(r);
				Chamfer(_dl, ca, cb, 8 * _u, on ? Fade(c, 0.20f) : over ? Fade(c, 0.10f) : kPanelIn, on ? c : kLineSoft, 1.5f * _u);
				const float dim = n > 0 ? 1.0f : 0.35f;
				Text(Face(25), 25, ImVec2((ca.x + cb.x) * 0.5f, ca.y + 5 * _u), Fade(c, dim), i < 0 ? Upper(_host->T("col.all")) : Code(r), 0.5f, 0.05f);
				Text(Face(20), 20, ImVec2((ca.x + cb.x) * 0.5f, ca.y + 33 * _u), Fade(n > 0 && f == n ? IM_COL32(255, 196, 77, 255) : kTextMuted, dim), n > 0 ? std::to_string(f) + " / " + std::to_string(n) : "-", 0.5f, 0.03f);
				if (over && _in.pressed && !_ate) {
					_ate = true;
					_filter = on ? -1 : i;
					_scrollTo = 0;
					_sel = -1;
					_host->Play(Sfx::Click, 0.4f, 1);
				}
			}
			y += chipH + 20 * _u;
		}

		// ---- the cards
		static thread_local std::vector<int> list;
		list.clear();
		for (std::size_t i = 0; i < s.cards.size(); ++i) {
			if (_filter < 0 || static_cast<int>(s.cards[i].rarity) == _filter) {
				list.push_back(static_cast<int>(i));
			}
		}
		const ImVec2 ga(mx - 6 * _u, y), gb(mr + 6 * _u, b.y - 20 * _u);
		const float  barW = 12 * _u, gap = 18 * _u;
		const float  room = mr - barW - 14 * _u - mx;
		const int    cols = (std::max)(2, static_cast<int>((room + gap) / (178 * _u + gap)));
		const float  cw = (room - gap * (cols - 1)) / cols, ch = cw / kCard, line = ch + 50 * _u;
		const int    rowsN = (static_cast<int>(list.size()) + cols - 1) / cols;
		const float  need = rowsN * line, seen = gb.y - ga.y, most = (std::max)(0.0f, need - seen);

		if ((step || row) && !list.empty()) {
			_selShown = true;
			_sel = _sel < 0 ? 0 : std::clamp(_sel + step + row * cols, 0, static_cast<int>(list.size()) - 1);
			const float top = (_sel / cols) * line;
			_scrollTo = std::clamp(_scrollTo, top + line - seen, top);
		}
		if (Hover(ga, ImVec2(b.x, gb.y)) && _in.wheel != 0) {
			_scrollTo -= _in.wheel * line * 0.55f;
		}
		_scrollTo = std::clamp(_scrollTo, 0.0f, most);
		_scroll += (_scrollTo - _scroll) * (1 - std::exp(-16 * a_dt));

		_dl->PushClipRect(ga, gb, true);
		for (std::size_t i = 0; i < list.size(); ++i) {
			const auto&  card = s.cards[static_cast<std::size_t>(list[i])];
			const ImVec2 ca(mx + (i % cols) * (cw + gap), y + 6 * _u + (i / cols) * line - _scroll), cb = ca + ImVec2(cw, ch);
			if (cb.y + 50 * _u < ga.y || ca.y > gb.y) {
				continue;
			}
			const auto  n = _col->Has(card.id);
			const bool  over = Hover(ca, cb) && Hover(ga, gb);
			const ImU32 c = RarityColor(card.rarity);
			Pose        p;
			p.c = (ca + cb) * 0.5f;
			if (n > 0) {
				if (Tier(card.rarity) > 0) {
					Glow(ca + ImVec2(4, 4) * _u, cb - ImVec2(4, 4) * _u, 14 * _u, Fade(c, 0.40f));
				}
				CardFace(p, ch * (over ? 1.025f : 1.0f), card, false);
				if (n > 1) {
					const std::string t = "x" + std::to_string(n);
					const float       w = Width(Face(21), 21, t) + 16 * _u;
					Chamfer(_dl, ImVec2(cb.x - w - 6 * _u, cb.y - 34 * _u), ImVec2(cb.x - 6 * _u, cb.y - 7 * _u), 5 * _u, IM_COL32(8, 11, 14, 225), kLine, 1.2f * _u);
					Text(Face(21), 21, ImVec2(cb.x - 6 * _u - w * 0.5f, cb.y - 33 * _u), kText, t, 0.5f);
				}
				if (_col->unseen.contains(card.id)) {
					const std::string t = Upper(_host->T("card.new"));
					const float       w = Width(Face(18), 18, t, 0.06f) + 14 * _u;
					Chamfer(_dl, ImVec2(cb.x - w - 6 * _u, ca.y + 6 * _u), ImVec2(cb.x - 6 * _u, ca.y + 30 * _u), 5 * _u, Accent(), 0, 0);
					Text(Face(18), 18, ImVec2(cb.x - 6 * _u - w * 0.5f, ca.y + 7 * _u), IM_COL32(12, 18, 10, 255), t, 0.5f, 0.06f);
				}
			} else {
				CardBack(p, ch, s, 0, IM_COL32(70, 74, 84, 255));
				_dl->AddRectFilled(ca, cb, IM_COL32(8, 11, 12, 120), ch * 0.022f);
				Text(_fonts.big, 64, ImVec2(p.c.x, p.c.y - 40 * _u), Fade(c, 0.75f), "?", 0.5f);
			}
			if ((_selShown && _sel == static_cast<int>(i)) || (over && n > 0)) {
				_dl->AddRect(ca - ImVec2(4, 4) * _u, cb + ImVec2(4, 4) * _u, Accent(), 6 * _u, 0, 2.5f * _u);
			}
			const float cr = Text(Face(23), 23, ImVec2(ca.x + 2 * _u, cb.y + 10 * _u), n ? c : Fade(c, 0.55f), Code(card.rarity), 0, 0.03f);
			Text(Face(23), 23, ImVec2(ca.x + cr + 12 * _u, cb.y + 10 * _u), n ? kText : kTextMuted, n || !_look.hideNames ? card.name : "???", 0, 0, (cw - cr) / _u - 14);
			if (n > 0 && ((over && _in.pressed && !_ate) || (confirm && _selShown && _sel == static_cast<int>(i)))) {
				_ate = true;
				_view = card.id;
				_viewAt = _time;
				_sel = static_cast<int>(i);
				_host->Seen(card.id);
				_host->Play(Sfx::Flip, 0.5f, 1.1f);
			}
		}
		_dl->PopClipRect();
		if (_in.mouse.x > 0 && _in.pressed) {
			_selShown = false;
		}
		if (most > 0) {
			// the slider
			const ImVec2 ta(mr - barW, y + 6 * _u), tb(mr, gb.y - 6 * _u);
			const float  hh = (std::max)(50 * _u, (tb.y - ta.y) * seen / need), run = tb.y - ta.y - hh;
			float        hy = ta.y + run * _scroll / most;
			const bool   over = Hover(ta - ImVec2(8, 0) * _u, tb + ImVec2(8, 0) * _u);
			if (over && _in.pressed && !_ate) {
				_ate = true;
				_barHeld = true;
				_barGrab = _in.mouse.y >= hy && _in.mouse.y <= hy + hh ? _in.mouse.y - hy : hh * 0.5f;
			}
			if (_barHeld) {
				_scrollTo = _scroll = std::clamp((_in.mouse.y - _barGrab - ta.y) / run, 0.0f, 1.0f) * most;
				hy = ta.y + run * _scroll / most;
				_barHeld = _in.down;
			}
			_dl->AddRectFilled(ta, tb, Accent(0.10f), barW * 0.5f);
			_dl->AddRectFilled(ImVec2(ta.x, hy), ImVec2(tb.x, hy + hh), Accent(over || _barHeld ? 0.9f : 0.55f), barW * 0.5f);
		} else {
			_barHeld = false;
		}
		_in = real;
		_u = screenU;
		if (behind) {
			DrawPreview(a_dt);
		}
	}

	// One card, big, over the collection
	void View::DrawPreview(float a_dt)
	{
		const CardSet* set = _lib->Find(_folder);
		std::vector<int> mine;  // the found ones, as the grid has them
		int              at = -1;
		if (set) {
			for (std::size_t i = 0; i < set->cards.size(); ++i) {
				const auto& c = set->cards[i];
				if ((_filter < 0 || static_cast<int>(c.rarity) == _filter) && _col->Has(c.id) > 0) {
					if (c.id == _view) {
						at = static_cast<int>(mine.size());
					}
					mine.push_back(static_cast<int>(i));
				}
			}
		}
		if (at < 0) {
			_view.clear();
			return;
		}
		int  step = 0;
		bool close = _in.rightPressed;
		for (const auto x : _in.acts) {
			step += x == Act::Right ? 1 : x == Act::Left ? -1 : 0;
			close |= x == Act::Back || x == Act::Confirm;
			if (x == Act::Close) {
				Close();
				return;
			}
			if (x == Act::Sound) {
				_host->ToggleVideoSound();
			}
		}
		step -= static_cast<int>(_in.wheel);

		const float in = Out(Part(_time - _viewAt, 0, 0.3f));
		_dl->AddRectFilled(ImVec2(0, 0), _size, IM_COL32(3, 5, 4, static_cast<int>(228 * in)));
		const Card&  card = set->cards[static_cast<std::size_t>(mine[static_cast<std::size_t>(at)])];
		const float  h = 900 * _u, w = h * kCard;
		const ImVec2 mid(_size.x * 0.5f - 150 * _u, _size.y * 0.5f);
		const ImU32  col = RarityColor(card.rarity);
		const int    tier = Tier(card.rarity);
		if (tier >= 2) {
			Rays(mid, 860 * _u, Fade(col, 0.20f * in), _time * 0.13f, 24);
		}
		Glow(mid - ImVec2(w, h) * 0.49f, mid + ImVec2(w, h) * 0.49f, 140 * _u, Fade(card.rarity == Rarity::LR ? Hue(_time * 0.15f, 0.45f, 1, 1) : col, (tier == 0 ? 0.25f : 0.6f) * in));
		Pose p;
		p.c = mid;
		p.yaw = _tilt.x * 0.30f + (1 - in) * 1.1f;
		p.pitch = _tilt.y * 0.20f;
		p.away = 2.1f;
		CardFace(p, h * Mix(0.86f, 1, in), card, true);
		if (tier >= 2 && std::uniform_real_distribution<float>(0, 1)(_rng) < a_dt * 9) {
			Burst(mid, w * 1.1f, h, 1, col, 60);
		}
		Sparkles(a_dt);

		const ImVec2 t(mid.x + w * 0.5f + 62 * _u, mid.y - 190 * _u);
		const float  room = (_size.x - t.x) / _u - 30;
		Text(_fonts.big, 100, t, Fade(col, in), Code(card.rarity), 0, 0.02f);
		Text(Face(30), 30, t + ImVec2(0, 112 * _u), Fade(col, in), Upper(_host->T(std::string("rarity.") + Lower(Code(card.rarity)))), 0, 0.10f, room);
		_dl->AddRectFilled(t + ImVec2(0, 160 * _u), t + ImVec2(64 * _u, 163 * _u), Fade(col, in * 0.7f));
		Text(_fonts.big, 50, t + ImVec2(0, 176 * _u), Fade(kText, in), card.name, 0, 0, room);
		Text(Face(26), 26, t + ImVec2(0, 240 * _u), Fade(kTextDim, in), set->name, 0, 0.02f, room);
		Text(Face(26), 26, t + ImVec2(0, 276 * _u), Fade(kTextMuted, in), _host->F("open.count", { { "count", std::to_string(_col->Has(card.id)) } }), 0, 0.02f, room);
		if (!card.video.empty()) {
			const ImVec2 ba = t + ImVec2(0, 330 * _u);
			if (Button(ba, ba + ImVec2(230, 52) * _u, _host->T(_look.videoSound ? "card.sound.on" : "card.sound.off"), false, 21)) {
				_host->ToggleVideoSound();
			}
		}

		if (mine.size() > 1) {
			for (const int d : { -1, 1 }) {
				const ImVec2 c(mid.x + d * (w * 0.5f + (d < 0 ? 62 : 0) * _u), mid.y);
				const ImVec2 q = d < 0 ? c : ImVec2(t.x + 34 * _u + 74 * _u, mid.y + 260 * _u);
				const ImVec2 e = d < 0 ? ImVec2(t.x + 34 * _u, mid.y + 260 * _u) : q;
				const float  r = 32 * _u;
				const bool   over = Hover(e - ImVec2(r, r), e + ImVec2(r, r));
				_dl->AddCircleFilled(e, r, over ? Accent(0.25f) : IM_COL32(14, 20, 14, 230), 40);
				_dl->AddCircle(e, r, over ? Accent() : kLine, 40, 1.5f * _u);
				const ImVec2 v[3] = { e + ImVec2(-d * 6.0f, -13) * _u, e + ImVec2(d * 7.0f, 0) * _u, e + ImVec2(-d * 6.0f, 13) * _u };
				_dl->AddPolyline(v, 3, kText, 0, 3 * _u);
				if (over && _in.pressed && !_ate) {
					_ate = true;
					step += d;
				}
			}
			Text(Face(25), 25, ImVec2(t.x + 170 * _u, mid.y + 245 * _u), Fade(kTextMuted, in), std::to_string(at + 1) + " / " + std::to_string(mine.size()), 0, 0.04f);
		}
		const bool onCard = Hover(mid - ImVec2(w, h) * 0.5f, mid + ImVec2(w, h) * 0.5f);
		if (_in.pressed && !_ate && !onCard) {
			close = true;
		}
		if (step != 0 && mine.size() > 1) {
			const int n = static_cast<int>(mine.size());
			_view = set->cards[static_cast<std::size_t>(mine[static_cast<std::size_t>(((at + step) % n + n) % n)])].id;
			_viewAt = _time - 0.08f;
			_host->Seen(_view);
			_host->Play(Sfx::Flip, 0.45f, 1.1f);
		} else if (close) {
			_view.clear();
			_bits.clear();
		}
	}

	// ================================================================================================ a frame
	void View::Draw(ImDrawList* a_dl, ImVec2 a_size, float a_dt, const In& a_in, Host& a_host, const Fonts& a_fonts, const Look& a_look, const Library& a_lib, const Collection& a_col)
	{
		if (_screen == Screen::Closed) {
			return;
		}
		_dl = a_dl;
		_size = a_size;
		_u = (std::min)(a_size.y / 1080.0f, a_size.x / 1700.0f);  // 16:9 and wider go by the height; 4:3 and 16:10 still fit
		_in = a_in;
		_host = &a_host;
		_fonts = a_fonts;
		_look = a_look;
		_lib = &a_lib;
		_col = &a_col;
		_ate = false;
		_dt = a_dt;
		_time += a_dt;
		const ImVec2 lean((std::clamp)((a_in.mouse.x / a_size.x - 0.5f) * 2, -1.0f, 1.0f), std::clamp((a_in.mouse.y / a_size.y - 0.5f) * 2, -1.0f, 1.0f));
		_tilt += (lean - _tilt) * (1 - std::exp(-7 * a_dt));

		_dl->AddRectFilled(ImVec2(0, 0), _size, IM_COL32(4, 7, 6, static_cast<int>(std::clamp(_look.dimPct, 0.0f, 100.0f) * 2.55f)));
		if (_screen == Screen::Opening) {
			DrawOpening(a_dt);
		} else {
			DrawCollection(a_dt);
		}
		_dl = nullptr;
	}
}
