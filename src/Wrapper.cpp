// Card Collector - collectible card packs for Fallout 4
// Copyright (C) 2026 evodube
//
// This program is free software: you can redistribute it and/or modify it under the terms of the GNU General Public
// License as published by the Free Software Foundation, either version 3 of the License, or (at your option) any later
// version. It is distributed WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR
// A PARTICULAR PURPOSE. See LICENSE.txt. Additional permissions: the Modding Exception and the GPL-3.0 Linking
// Exception from CommonLibF4 apply (EXCEPTIONS.txt).

#include "Wrapper.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>

#include <imgui.h>

#define STB_DXT_IMPLEMENTATION
#define STB_DXT_STATIC
#include "../third_party/stb_dxt.h"

namespace wc
{
	namespace
	{
		constexpr int  kW = 576, kH = 1024;   // one side as it's seen (9 by 16)
		constexpr int  kSheet = 1024;
		constexpr char kMagic[] = "CCPK";

		struct Canvas
		{
			int                w, h;
			std::vector<float> rgb;
			Canvas(int a_w, int a_h) :
				w(a_w), h(a_h), rgb(static_cast<std::size_t>(a_w) * a_h * 3) {}
			float* At(int a_x, int a_y) { return &rgb[(static_cast<std::size_t>(a_y) * w + a_x) * 3]; }
			void   Over(int a_x, int a_y, const float* a_c, float a_a)
			{
				auto* p = At(a_x, a_y);
				for (int k = 0; k < 3; ++k) {
					p[k] += (a_c[k] - p[k]) * a_a;
				}
			}
		};

		// a_x, a_y: 0 to 1 across the picture. The color's weighed by its alpha, so see-through edges don't bleed.
		void Sample(const Pixels& a_p, float a_x, float a_y, float* a_out)
		{
			const float x = std::clamp(a_x * a_p.w - 0.5f, 0.0f, a_p.w - 1.0f), y = std::clamp(a_y * a_p.h - 0.5f, 0.0f, a_p.h - 1.0f);
			const int   x0 = static_cast<int>(x), y0 = static_cast<int>(y), x1 = (std::min)(x0 + 1, a_p.w - 1), y1 = (std::min)(y0 + 1, a_p.h - 1);
			const float fx = x - x0, fy = y - y0;
			float       sum[4]{};
			const auto  add = [&](int a_px, int a_py, float a_f) {
				const auto* p = &a_p.rgba[(static_cast<std::size_t>(a_py) * a_p.w + a_px) * 4];
				const float a = p[3] / 255.0f * a_f;
				for (int k = 0; k < 3; ++k) {
					sum[k] += p[k] * a;
				}
				sum[3] += a;
			};
			add(x0, y0, (1 - fx) * (1 - fy));
			add(x1, y0, fx * (1 - fy));
			add(x0, y1, (1 - fx) * fy);
			add(x1, y1, fx * fy);
			for (int k = 0; k < 3; ++k) {
				a_out[k] = sum[3] > 0 ? sum[k] / sum[3] : 0;
			}
			a_out[3] = sum[3];
		}

		// a_p over a_w x a_h of the canvas at a_x, a_y, cut to that shape; a_tint: its color times this, darker towards the bottom
		void Put(Canvas& a_c, const Pixels& a_p, int a_x, int a_y, int a_w, int a_h, const float* a_tint = nullptr)
		{
			const float want = static_cast<float>(a_w) / a_h, is = static_cast<float>(a_p.w) / a_p.h;
			const float cw = a_tint ? 1.0f : (std::min)(1.0f, want / is), ch = a_tint ? 1.0f : (std::min)(1.0f, is / want);
			// a picture much bigger than its place: the middle of several points instead of one
			const int n = std::clamp(static_cast<int>(std::ceil((std::max)(a_p.w * cw / a_w, a_p.h * ch / a_h))), 1, 4);
			for (int y = 0; y < a_h; ++y) {
				for (int x = 0; x < a_w; ++x) {
					float s[4]{};
					for (int i = 0; i < n * n; ++i) {
						float q[4];
						Sample(a_p, 0.5f + ((x + (i % n + 0.5f) / n) / a_w - 0.5f) * cw, 0.5f + ((y + (i / n + 0.5f) / n) / a_h - 0.5f) * ch, q);
						for (int k = 0; k < 3; ++k) {
							s[k] += q[k] * q[3];
						}
						s[3] += q[3];
					}
					if (s[3] <= 0) {
						continue;
					}
					for (int k = 0; k < 3; ++k) {
						s[k] /= s[3];
						if (a_tint) {
							s[k] *= a_tint[k] * (1.05f - 0.25f * y / a_h);
						}
					}
					a_c.Over(a_x + x, a_y + y, s, s[3] / (n * n));
				}
			}
		}

		// The letters
		class Print
		{
		public:
			static constexpr float kPx = 96.0f;

			Print(const std::vector<std::string>& a_fonts, const std::string& a_text)
			{
				ImFontGlyphRangesBuilder b;
				b.AddText(a_text.c_str(), a_text.c_str() + a_text.size());
				b.AddChar('?');
				b.BuildRanges(&_ranges);
				bool odd = false;  // letters that aren't in our own font
				for (const ImWchar* r = _ranges.Data; r[0]; r += 2) {
					odd = odd || (r[1] > 0x24F && !(r[0] >= 0x2000 && r[1] <= 0x206F));
				}
				for (const auto& f : a_fonts) {
					// read here: on Windows ImGui's own file functions only work once it has a context (at the game's start
					// there's none yet), and that one belongs to the render thread
					std::ifstream           in(std::filesystem::path(reinterpret_cast<const char8_t*>(f.c_str())), std::ios::binary);
					const std::vector<char> bytes((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
					if (bytes.empty()) {
						continue;
					}
					void* data = ImGui::MemAlloc(bytes.size());  // the atlas frees it
					std::memcpy(data, bytes.data(), bytes.size());
					ImFontConfig c;
					c.MergeMode = !_atlas.Fonts.empty();
					c.OversampleH = c.OversampleV = 1;
					_atlas.AddFontFromMemoryTTF(data, static_cast<int>(bytes.size()), kPx, &c, _ranges.Data);
					if (!odd) {
						break;
					}
				}
				if (_atlas.Fonts.empty()) {
					_atlas.AddFontDefault();
				}
				_atlas.Flags |= ImFontAtlasFlags_NoMouseCursors | ImFontAtlasFlags_NoBakedLines;
				_atlas.GetTexDataAsAlpha8(&_px, &_w, &_h);
				if (!_px) {  // a font file that isn't one
					_atlas.Clear();
					_atlas.AddFontDefault();
					_atlas.GetTexDataAsAlpha8(&_px, &_w, &_h);
				}
				_font = _atlas.Fonts[0];
			}

			template <class F>
			float Each(const std::string& a_t, float a_space, F&& a_fn) const  // at size 1; how wide it all is
			{
				const float s = 1.0f / _font->FontSize;
				float       x = 0;
				bool        first = true;
				for (const char *p = a_t.data(), *e = p + a_t.size(); p < e;) {
					const unsigned char c = static_cast<unsigned char>(*p);
					const int           n = c < 0x80 ? 1 : c < 0xE0 ? 2 : c < 0xF0 ? 3 : 4;
					unsigned            u = n == 1 ? c : c & (0xFF >> (n + 1));
					for (int i = 1; i < n && p + i < e; ++i) {
						u = (u << 6) | (static_cast<unsigned char>(p[i]) & 0x3F);
					}
					p += (std::min)(static_cast<std::ptrdiff_t>(n), e - p);
					const auto* g = _font->FindGlyph(static_cast<ImWchar>(u > 0xFFFF ? '?' : u));
					if (!g) {
						continue;
					}
					x += first ? 0 : a_space;
					first = false;
					a_fn(*g, x, s);
					x += g->AdvanceX * s;
				}
				return x;
			}

			float Width(const std::string& a_t, float a_space) const
			{
				return Each(a_t, a_space, [](const ImFontGlyph&, float, float) {});
			}

			void Draw(Canvas& a_c, const std::string& a_t, float a_mid, float a_y, float a_size, float a_space, const float* a_col, float a_alpha) const
			{
				const float left = a_mid - Width(a_t, a_space) * a_size * 0.5f;
				Each(a_t, a_space, [&](const ImFontGlyph& g, float a_x, float a_s) {
					const float k = a_s * a_size;
					const float x0 = left + a_x * a_size + g.X0 * k, x1 = left + a_x * a_size + g.X1 * k, y0 = a_y + g.Y0 * k, y1 = a_y + g.Y1 * k;
					if (x1 <= x0 || y1 <= y0) {
						return;
					}
					for (int y = (std::max)(0, static_cast<int>(y0) - 1); y < (std::min)(a_c.h, static_cast<int>(y1) + 2); ++y) {
						for (int x = (std::max)(0, static_cast<int>(x0) - 1); x < (std::min)(a_c.w, static_cast<int>(x1) + 2); ++x) {
							float a = 0;
							for (int i = 0; i < 9; ++i) {
								const float u = (x + (i % 3 + 0.5f) / 3 - x0) / (x1 - x0), v = (y + (i / 3 + 0.5f) / 3 - y0) / (y1 - y0);
								if (u >= 0 && u <= 1 && v >= 0 && v <= 1) {
									a += Ink((g.U0 + (g.U1 - g.U0) * u) * _w, (g.V0 + (g.V1 - g.V0) * v) * _h);
								}
							}
							if (a > 0) {
								a_c.Over(x, y, a_col, a / 9 * a_alpha);
							}
						}
					}
				});
			}

		private:
			float Ink(float a_x, float a_y) const
			{
				const float x = std::clamp(a_x - 0.5f, 0.0f, _w - 1.0f), y = std::clamp(a_y - 0.5f, 0.0f, _h - 1.0f);
				const int   x0 = static_cast<int>(x), y0 = static_cast<int>(y), x1 = (std::min)(x0 + 1, _w - 1), y1 = (std::min)(y0 + 1, _h - 1);
				const float fx = x - x0, fy = y - y0;
				const auto  p = [&](int a_px, int a_py) { return _px[static_cast<std::size_t>(a_py) * _w + a_px] / 255.0f; };
				return (p(x0, y0) * (1 - fx) + p(x1, y0) * fx) * (1 - fy) + (p(x0, y1) * (1 - fx) + p(x1, y1) * fx) * fy;
			}

			ImVector<ImWchar> _ranges;  // (before the atlas: it points at them)
			ImFontAtlas       _atlas;
			ImFont*           _font = nullptr;
			unsigned char*    _px = nullptr;
			int               _w = 0, _h = 0;
		};

		void Side(Canvas& a_sheet, int a_left, const Canvas& a_side)  // squeezed to half the sheet
		{
			const int   w = a_sheet.w / 2;
			const float each = static_cast<float>(a_side.w) / w;
			for (int y = 0; y < a_sheet.h; ++y) {
				for (int x = 0; x < w; ++x) {
					const float from = x * each, to = from + each;
					float       sum[3]{};
					for (int q = static_cast<int>(from); q < a_side.w && q < to; ++q) {
						const float part = (std::min)(to, q + 1.0f) - (std::max)(from, static_cast<float>(q));
						const auto* p = &a_side.rgb[(static_cast<std::size_t>(y) * a_side.w + q) * 3];
						for (int k = 0; k < 3; ++k) {
							sum[k] += p[k] * part;
						}
					}
					for (int k = 0; k < 3; ++k) {
						a_sheet.At(a_left + x, y)[k] = sum[k] / each;
					}
				}
			}
		}

		void Word(std::vector<std::uint8_t>& a_out, std::uint32_t a_v)
		{
			for (int i = 0; i < 4; ++i) {
				a_out.push_back(static_cast<std::uint8_t>(a_v >> (8 * i)));
			}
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

	std::uint32_t FoilTint(std::uint32_t a_color)
	{
		const std::uint32_t r = (a_color >> 16) & 255, g = (a_color >> 8) & 255, b = a_color & 255;
		const float         k = (std::min)(1.5f, 255.0f / (std::max)({ 1u, r, g, b }));
		return static_cast<std::uint32_t>(r * k) << 16 | static_cast<std::uint32_t>(g * k) << 8 | static_cast<std::uint32_t>(b * k);
	}

	bool LightFoil(std::uint32_t a_color)
	{
		const auto t = FoilTint(a_color);
		return ((t >> 16) & 255) * 0.30f + ((t >> 8) & 255) * 0.59f + (t & 255) * 0.11f > 199;
	}

	std::vector<NameLine> LayName(const std::string& a_name, const std::function<float(const std::string&)>& a_width)
	{
		constexpr float kOne = 88, kTwo = 70, kTop = -388;
		const auto      fit = [&](const std::string& a_t, float a_size) { return (std::min)(a_size, kPrintWidth / (std::max)(0.01f, a_width(a_t))); };
		const float     one = fit(a_name, kOne);
		std::string     a, b;
		float           two = 0;
		for (auto at = a_name.find(' '); at != std::string::npos; at = a_name.find(' ', at + 1)) {
			const auto  l = a_name.substr(0, at), r = a_name.substr(at + 1);
			const float s = l.empty() || r.empty() ? 0 : (std::min)(fit(l, kTwo), fit(r, kTwo));
			if (s > two) {
				two = s;
				a = l;
				b = r;
			}
		}
		if (two > one * 1.2f) {
			const float mid = kTop + kOne * 0.62f;
			return { { a, mid - two * 1.06f, two }, { b, mid - two * 0.10f, two } };
		}
		return { { a_name, kTop + (kOne - one) * 0.6f, one } };
	}

	std::vector<std::uint8_t> PaintWrapper(const Wrapper& a_w, std::uint64_t a_mark)
	{
		const auto has = [](const Pixels* a_p) { return a_p && !a_p->Empty(); };
		if (!has(a_w.foil) || !has(a_w.foilBack)) {
			return {};
		}
		float tint[3];
		for (int k = 0; k < 3; ++k) {
			tint[k] = ((FoilTint(a_w.color) >> (16 - 8 * k)) & 255) / 255.0f;
		}
		Canvas front(kW, kH), back(kW, kH);
		Put(front, *a_w.foil, 0, 0, kW, kH, tint);  // (under a picture of its own too: that may have see-through edges)
		Put(back, *a_w.foilBack, 0, 0, kW, kH, tint);
		if (has(a_w.back)) {
			Put(back, *a_w.back, 0, 0, kW, kH);
		}
		if (has(a_w.front)) {
			Put(front, *a_w.front, 0, 0, kW, kH);
		} else {
			if (has(a_w.emblem)) {
				const int e = static_cast<int>(kW * 0.98f);
				Put(front, *a_w.emblem, (kW - e) / 2, static_cast<int>(kH * 0.512f) - e / 2, e, e);
			}
			const Print print(a_w.fonts, a_w.name + a_w.count);
			const bool  light = LightFoil(a_w.color);
			const float cream[3]{ 255, 246, 228 }, dark[3]{ 24, 16, 30 };
			const auto  line = [&](const std::string& a_t, float a_y, float a_size, float a_space) {
				if (!light) {
					print.Draw(front, a_t, kW * 0.5f + 3, kH * 0.5f + a_y + 4, a_size, a_space, dark, 0.6f);
				}
				print.Draw(front, a_t, kW * 0.5f, kH * 0.5f + a_y, a_size, a_space, light ? dark : cream, 1.0f);
			};
			for (const auto& l : LayName(a_w.name, [&](const std::string& a_t) { return print.Width(a_t, kNameSpace); })) {
				line(l.text, l.y, l.size, kNameSpace);
			}
			const float cs = (std::min)(kCountSize, kPrintWidth / (std::max)(0.01f, print.Width(a_w.count, kCountSpace)));
			line(a_w.count, kCountY + (kCountSize - cs) * 0.6f, cs, kCountSpace);
		}

		Canvas sheet(kSheet, kSheet);
		Side(sheet, 0, front);
		Side(sheet, kSheet / 2, back);
		for (auto& v : sheet.rgb) {
			v *= 0.86f;  // the game's light makes it brighter than a screen does
		}
		if (has(a_w.wear)) {
			Put(sheet, *a_w.wear, 0, 0, kSheet, kSheet);
		}

		std::vector<std::uint8_t> out;
		int                       levels = 0;
		for (int s = kSheet; s > 0; s /= 2) {
			++levels;
		}
		out.reserve(kWrapperHead + kSheet * kSheet * 2 / 3 + 64);
		for (const char c : { 'D', 'D', 'S', ' ' }) {
			out.push_back(static_cast<std::uint8_t>(c));
		}
		for (const std::uint32_t v : { 124u, 0xA1007u, static_cast<std::uint32_t>(kSheet), static_cast<std::uint32_t>(kSheet), static_cast<std::uint32_t>(kSheet * kSheet / 2), 0u, static_cast<std::uint32_t>(levels) }) {
			Word(out, v);
		}
		std::uint32_t own[11]{};  // (free for whoever writes the file)
		std::memcpy(own, kMagic, 4);
		own[1] = static_cast<std::uint32_t>(a_mark);
		own[2] = static_cast<std::uint32_t>(a_mark >> 32);
		for (const auto v : own) {
			Word(out, v);
		}
		std::uint32_t dxt1;
		std::memcpy(&dxt1, "DXT1", 4);
		for (const std::uint32_t v : { 32u, 4u, dxt1, 0u, 0u, 0u, 0u, 0u, 0x401008u, 0u, 0u, 0u, 0u }) {
			Word(out, v);
		}
		for (int s = kSheet;; s /= 2) {
			for (int by = 0; by < (std::max)(1, s / 4); ++by) {
				for (int bx = 0; bx < (std::max)(1, s / 4); ++bx) {
					unsigned char block[64], packed[8];
					for (int i = 0; i < 16; ++i) {
						const auto* p = sheet.At((std::min)(bx * 4 + i % 4, s - 1), (std::min)(by * 4 + i / 4, s - 1));
						for (int k = 0; k < 3; ++k) {
							block[i * 4 + k] = static_cast<unsigned char>(std::clamp(p[k] + 0.5f, 0.0f, 255.0f));
						}
						block[i * 4 + 3] = 255;
					}
					stb_compress_dxt_block(packed, block, 0, STB_DXT_HIGHQUAL);
					out.insert(out.end(), packed, packed + 8);
				}
			}
			if (s == 1) {
				break;
			}
			Canvas half(s / 2, s / 2);
			for (int y = 0; y < s / 2; ++y) {
				for (int x = 0; x < s / 2; ++x) {
					for (int k = 0; k < 3; ++k) {
						half.At(x, y)[k] = (sheet.At(x * 2, y * 2)[k] + sheet.At(x * 2 + 1, y * 2)[k] + sheet.At(x * 2, y * 2 + 1)[k] + sheet.At(x * 2 + 1, y * 2 + 1)[k]) / 4;
					}
				}
			}
			sheet = std::move(half);
		}
		return out;
	}

	std::uint64_t WrapperMark(const std::uint8_t* a_head, std::size_t a_size)
	{
		if (a_size < kWrapperHead || std::memcmp(a_head, "DDS ", 4) != 0 || std::memcmp(a_head + 32, kMagic, 4) != 0) {
			return 0;
		}
		std::uint32_t lo, hi;
		std::memcpy(&lo, a_head + 36, 4);
		std::memcpy(&hi, a_head + 40, 4);
		return lo | static_cast<std::uint64_t>(hi) << 32;
	}
}
