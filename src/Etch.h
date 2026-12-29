// Card Collector - collectible card packs for Fallout 4
// Copyright (C) 2026 evodube
//
// This program is free software: you can redistribute it and/or modify it under the terms of the GNU General Public
// License as published by the Free Software Foundation, either version 3 of the License, or (at your option) any later
// version. It is distributed WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR
// A PARTICULAR PURPOSE. See LICENSE.txt. Additional permissions: the Modding Exception and the GPL-3.0 Linking
// Exception from CommonLibF4 apply (EXCEPTIONS.txt).

#pragma once

// The engraving on SSR, UR and LR cards, like a textured trading card's: fine ridges that run across the card and bend
// round what's in the picture. Made from the picture itself, so any card has its own. No game code.

#include <cstdint>
#include <vector>

namespace wc
{
	// a_rgba: a_w x a_h. a_out: twice as wide, white, only its alpha matters: on the left the ridges that light from one side
	// catches, on the right the ones light from the other side does.
	void Etch(const std::uint8_t* a_rgba, int a_w, int a_h, std::vector<std::uint8_t>& a_out);
}
