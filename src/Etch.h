// Card Collector - collectible card packs for Fallout 4
// Copyright (C) 2026 evodube
//
// This program is free software: you can redistribute it and/or modify it under the terms of the GNU General Public
// License as published by the Free Software Foundation, either version 3 of the License, or (at your option) any later
// version. It is distributed WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR
// A PARTICULAR PURPOSE. See LICENSE.txt. Additional permissions: the Modding Exception and the GPL-3.0 Linking
// Exception from CommonLibF4 apply (EXCEPTIONS.txt).

#pragma once

// The texture of SSR, UR and LR cards, as full art trading cards have it: hair-fine ridges in wide, gentle arcs, with a
// glittering grain; faces and skin are left smooth. Made from the picture itself, so any card has its own. No game code.

#include <cstdint>
#include <vector>

namespace wc
{
	// a_rgba: a_w x a_h. a_out: kEtchParts times as wide, white; only its alpha matters. Side by side: what light from one
	// side catches, what light from the other side does, and the shade in the ridges.
	inline constexpr int kEtchParts = 3;
	void Etch(const std::uint8_t* a_rgba, int a_w, int a_h, std::vector<std::uint8_t>& a_out);
}
