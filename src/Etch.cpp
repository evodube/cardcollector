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
		a_out.assign(static_cast<std::size_t>(a_w) * a_h * 8, 255);
		if (a_w < 8 || a_h < 8) {
			return;
		}
		const auto         at = [&](int x, int y) { return static_cast<std::size_t>(y) * a_w + x; };
		std::vector<float> lum(static_cast<std::size_t>(a_w) * a_h);
		for (std::size_t i = 0; i < lum.size(); ++i) {
			lum[i] = (a_rgba[i * 4] * 0.30f + a_rgba[i * 4 + 1] * 0.59f + a_rgba[i * 4 + 2] * 0.11f) / 255.0f;
		}
		const int r = (std::max)(2, a_h / 110);
		for (int pass = 0; pass < 3; ++pass) {
			Blur(lum, a_w, a_h, r, false);
			Blur(lum, a_w, a_h, r, true);
		}
		// how far along the ridges a point is, in turns: they'd run straight across, but the picture's light and dark push
		// them aside, and slow waves keep the plain parts from looking ruled
		const float        spacing = (std::max)(5.0f, a_h / 190.0f);
		std::vector<float> turn(lum.size());
		for (int y = 0; y < a_h; ++y) {
			for (int x = 0; x < a_w; ++x) {
				const float u = static_cast<float>(x) / a_h, v = static_cast<float>(y) / a_h;
				const float wave = 5.0f * std::sin(u * 7.0f + v * 4.0f) + 4.0f * std::sin(v * 9.0f - u * 5.0f + 1.7f);
				turn[at(x, y)] = (y * 0.86f + x * 0.50f) / spacing + wave + lum[at(x, y)] * 17.0f;
			}
		}
		for (int y = 0; y < a_h; ++y) {
			for (int x = 0; x < a_w; ++x) {
				const float gx = turn[at((std::min)(x + 1, a_w - 1), y)] - turn[at((std::max)(x - 1, 0), y)];
				const float gy = turn[at(x, (std::min)(y + 1, a_h - 1))] - turn[at(x, (std::max)(y - 1, 0))];
				const float g = std::sqrt(gx * gx + gy * gy) + 1e-6f;  // turns in two pixels
				const float s = 0.5f + 0.5f * std::sin(turn[at(x, y)] * 6.2831853f);
				// where they'd be too close together to draw they melt into an even sheen
				const float keep = std::clamp((0.86f - g) / 0.30f, 0.0f, 1.0f);
				const float ridge = 0.30f + (s * s * s - 0.30f) * keep;
				for (int side = 0; side < 2; ++side) {
					const float d = std::fabs((gx * 0.72f + gy * (side ? -0.69f : 0.69f)) / g);
					const float a = 0.05f + 0.95f * ridge * (0.18f + 0.82f * d * d);
					a_out[(static_cast<std::size_t>(y) * a_w * 2 + x + (side ? a_w : 0)) * 4 + 3] = static_cast<std::uint8_t>(std::clamp(a, 0.0f, 1.0f) * 255.0f + 0.5f);
				}
			}
		}
	}
}
