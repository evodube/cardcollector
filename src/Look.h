// Card Collector - collectible card packs for Fallout 4
// Copyright (C) 2026 evodube
//
// This program is free software: you can redistribute it and/or modify it under the terms of the GNU General Public
// License as published by the Free Software Foundation, either version 3 of the License, or (at your option) any later
// version. It is distributed WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR
// A PARTICULAR PURPOSE. See LICENSE.txt. Additional permissions: the Modding Exception and the GPL-3.0 Linking
// Exception from CommonLibF4 apply (EXCEPTIONS.txt).

#pragma once

// How the screens look and behave: the settings that View.cpp needs. (On its own because F4SE Menu Framework's header and
// Dear ImGui's can't be in the same file.)

namespace wc
{
	struct Look
	{
		float textPct = 100.0f;    // the collection's text and buttons
		float windowPct = 90.0f;   // how much of the screen's height the collection takes
		float dimPct = 78.0f;      // how dark the game gets behind
		float foilPct = 60.0f;     // how much SSR, UR and LR cards shine (0 = not at all)
		int   accent = 0;          // as Manga Reader: green, amber, cyan, pink
		bool  autoOpen = false;    // tear the pack without waiting for a click
		bool  autoReveal = false;  // ...and turn the cards by themselves
		bool  videoSound = true;
		bool  hideNames = false;   // the collection doesn't name the cards you haven't found
	};
}
