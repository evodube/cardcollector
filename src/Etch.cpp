// Card Collector - collectible card packs for Fallout 4
// Copyright (C) 2026 evodube
//
// This program is free software: you can redistribute it and/or modify it under the terms of the GNU General Public
// License as published by the Free Software Foundation, either version 3 of the License, or (at your option) any later
// version. It is distributed WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR
// A PARTICULAR PURPOSE. See LICENSE.txt. Additional permissions: the Modding Exception and the GPL-3.0 Linking
// Exception from CommonLibF4 apply (EXCEPTIONS.txt).

#include "Etch.h"

#include <algorithm>
#include <cmath>
#include <cstddef>

namespace wc
{
	namespace
	{
		// a box blur along rows (a_step 1) or columns, in place
		void Blur(std::vector<float>& a_v, int a_w, int a_h, int a_r, bool a_down)
		{
			const int          lines = a_down ? a_w : a_h, n = a_down ? a_h : a_w, step = a_down ? a_w : 1;
			std::vector<float> t(static_cast<std::size_t>(n));
			for (int l = 0; l < lines; ++l) {
				float* p = a_v.data() + (a_down ? l : static_cast<std::size_t>(l) * a_w);
				for (int i = 0; i < n; ++i) {
					t[i] = p[static_cast<std::ptrdiff_t>(i) * step];
				}
				float sum = 0;
				for (int i = -a_r; i <= a_r; ++i) {
					sum += t[std::clamp(i, 0, n - 1)];
				}
				for (int i = 0; i < n; ++i) {
					p[static_cast<std::ptrdiff_t>(i) * step] = sum / (2 * a_r + 1);
					sum += t[(std::min)(i + a_r + 1, n - 1)] - t[(std::max)(i - a_r, 0)];
				}
			}
		}
	}

	void Etch(const std::uint8_t* a_rgba, int a_w, int a_h, std::vector<std::uint8_t>& a_out)
	{
		const std::size_t count = static_cast<std::size_t>(a_w) * a_h;
		a_out.assign(count * 4 * kEtchParts, 255);
		if (a_w < 8 || a_h < 8) {
			return;
		}
		std::vector<float> lum(count), smooth(count);
		for (std::size_t i = 0; i < count; ++i) {
			const float r = a_rgba[i * 4] / 255.0f, g = a_rgba[i * 4 + 1] / 255.0f, b = a_rgba[i * 4 + 2] / 255.0f;
			lum[i] = r * 0.30f + g * 0.59f + b * 0.11f;
			// skin, as it's drawn: light, a little warm, neither white nor strongly colored
			const float warm = r - b, hue = warm > 0.01f ? 60.0f * (g - b) / warm : -90.0f;
			const auto  within = [](float a_x, float a_lo, float a_hi, float a_soft) { return std::clamp((a_x - a_lo) / a_soft, 0.0f, 1.0f) * std::clamp((a_hi - a_x) / a_soft, 0.0f, 1.0f); };
			smooth[i] = r > g ? within(r, 0.55f, 1.2f, 0.15f) * within(warm, 0.035f, 0.46f, 0.03f) * within(hue, -4.0f, 42.0f, 6.0f) : 0.0f;
		}
		// whole patches of skin only (gold lines and the like are too thin to count), with soft edges
		const int rs = (std::max)(1, a_h / 170);
		for (int pass = 0; pass < 2; ++pass) {
			Blur(smooth, a_w, a_h, rs, false);
			Blur(smooth, a_w, a_h, rs, true);
		}
		const int rl = (std::max)(2, a_h / 60);
		for (int pass = 0; pass < 2; ++pass) {
			Blur(lum, a_w, a_h, rl, false);
			Blur(lum, a_w, a_h, rl, true);
		}
		const float spacing = (std::max)(3.4f, a_h / 250.0f);
		const float depth = a_h < 400 ? 0.55f : 1.0f;  // small, it's more of a sheen
		for (int y = 0; y < a_h; ++y) {
			for (int x = 0; x < a_w; ++x) {
				const std::size_t i = static_cast<std::size_t>(y) * a_w + x;
				const float       u = static_cast<float>(x) / a_h, v = static_cast<float>(y) / a_h;
				// arcs round a point far off the card's lower left, easing in and out; the picture only nudges them
				const float du = u + 0.55f + 0.05f * std::sin(v * 5.0f + 0.6f), dv = v - 1.75f + 0.04f * std::sin(u * 8.0f);
				const float far = std::sqrt(du * du + dv * dv) * a_h;
				const float turns = far / spacing + lum[i] * 2.4f;
				const float p = turns * 6.2831853f;
				// the grain: short glints along the ridges, no two the same
				std::uint32_t h = static_cast<std::uint32_t>(turns) * 73856093u ^ static_cast<std::uint32_t>((std::atan2(dv, du) + 4.0f) * a_h * 1.6f / spacing) * 19349663u;
				h = (h ^ (h >> 13)) * 1274126177u;
				h ^= h >> 16;
				const float n = static_cast<float>(h & 1023) / 1023.0f;
				const float grain = 0.52f + 0.40f * n + (n > 0.95f ? 0.30f : 0.0f);
				const float bare = std::clamp((smooth[i] - 0.35f) * 3.0f, 0.0f, 1.0f);  // 1: skin
				const float on = 1.0f - 0.90f * bare;
				for (int part = 0; part < kEtchParts; ++part) {
					float a;
					if (part < 2) {  // the two flanks of each ridge
						const float s = 0.5f + 0.5f * std::sin(p + (part ? -1.05f : 1.05f));
						a = (0.42f + 0.58f * (s * s - 0.40f) * depth) * grain * on;
					} else {
						const float s = 0.5f - 0.5f * std::sin(p);
						a = s * s * (0.7f + 0.3f * n) * depth * on;
					}
					a_out[(static_cast<std::size_t>(y) * a_w * kEtchParts + x + static_cast<std::size_t>(part) * a_w) * 4 + 3] = static_cast<std::uint8_t>(std::clamp(a, 0.0f, 1.0f) * 255.0f + 0.5f);
				}
			}
		}
	}
}
