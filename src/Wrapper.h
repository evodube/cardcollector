// Card Collector - collectible card packs for Fallout 4
// Copyright (C) 2026 evodube
//
// This program is free software: you can redistribute it and/or modify it under the terms of the GNU General Public
// License as published by the Free Software Foundation, either version 3 of the License, or (at your option) any later
// version. It is distributed WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR
// A PARTICULAR PURPOSE. See LICENSE.txt. Additional permissions: the Modding Exception and the GPL-3.0 Linking
// Exception from CommonLibF4 apply (EXCEPTIONS.txt).

#pragma once

// A pack's wrapper as a texture for its model in the world and in the Pip-Boy: foil in the set's color, the set's name, the
// emblem and the number of cards on the front, plain foil on the back. The opening screen (View::Pack) draws the same one.

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace wc
{
	std::string Upper(std::string a_s);  // a-z only

	struct Pixels
	{
		int                       w = 0, h = 0;
		std::vector<std::uint8_t> rgba;  // straight alpha
		[[nodiscard]] bool        Empty() const { return w <= 0 || h <= 0 || rgba.size() < static_cast<std::size_t>(w) * h * 4; }
	};

	struct Wrapper
	{
		std::string              name, count;  // as printed
		std::uint32_t            color = 0;    // 0xRRGGBB
		const Pixels*            foil = nullptr;
		const Pixels*            foilBack = nullptr;
		const Pixels*            emblem = nullptr;
		const Pixels*            wear = nullptr;   // dirt over the whole of it; may be null
		const Pixels*            front = nullptr;  // the set's own pictures, if it has them
		const Pixels*            back = nullptr;
		std::vector<std::string> fonts;  // files, UTF-8: what the first one lacks is taken from the next ones
	};

	// What the foil (gray) is multiplied by for a set's color, 0xRRGGBB: that color, as bright as it can be (up to a half
	// more) without turning into another one
	std::uint32_t FoilTint(std::uint32_t a_color);
	// Foil this light gets dark print on it
	bool LightFoil(std::uint32_t a_color);

	// The name as it goes on the pack: one line, or two if that makes the letters a good deal bigger
	struct NameLine
	{
		std::string text;
		float       y, size;  // its top, from the middle of a pack 1024 high
	};
	// a_width: how wide a text is at size 1
	std::vector<NameLine> LayName(const std::string& a_name, const std::function<float(const std::string&)>& a_width);

	inline constexpr float kNameSpace = 0.05f, kCountSpace = 0.12f;  // between letters
	inline constexpr float kCountY = 312, kCountSize = 58, kPrintWidth = 480;

	// 1024 x 1024, front on the left half and back on the right (tools/make_nif.py): a whole .dds, with a_mark in its
	// header. Empty: the foil's missing.
	std::vector<std::uint8_t> PaintWrapper(const Wrapper& a_w, std::uint64_t a_mark);

	// The mark of a .dds made above, from its first bytes (kWrapperHead of them); 0: it isn't one
	inline constexpr std::size_t kWrapperHead = 128, kWrapperMarkAt = 36;  // (8 bytes)
	std::uint64_t                WrapperMark(const std::uint8_t* a_head, std::size_t a_size);
}
