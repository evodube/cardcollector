// Card Collector - collectible card packs for Fallout 4
// Copyright (C) 2026 evodube
//
// This program is free software: you can redistribute it and/or modify it under the terms of the GNU General Public
// License as published by the Free Software Foundation, either version 3 of the License, or (at your option) any later
// version. It is distributed WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR
// A PARTICULAR PURPOSE. See LICENSE.txt. Additional permissions: the Modding Exception and the GPL-3.0 Linking
// Exception from CommonLibF4 apply (EXCEPTIONS.txt).

#pragma once

// Card pictures: read and made to size on threads of our own, textures for as long as they're being drawn. However many
// cards there are, only the ones on screen take memory.

#include "View.h"

struct ID3D11Device;

namespace wc::pictures
{
	void Start();  // the threads. After the game's data has loaded

	// Render thread. The picture, about a_height pixels tall; null until it's ready (or if it can't be read). A video
	// file gives its first picture. a_etched: the card's engraving, made from the picture (Etch.h), in its place.
	Pic Get(const fs::path& a_file, int a_height, bool a_etched = false);

	void Frame(ID3D11Device* a_device);  // once a frame, before drawing: finished pictures become textures, unused ones go
	void Clear();                        // everything away (the screens have closed)

	// The heights pictures are made in: the next one up from a_height
	int Level(int a_height);
}
