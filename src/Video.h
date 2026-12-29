// Card Collector - collectible card packs for Fallout 4
// Copyright (C) 2026 evodube
//
// This program is free software: you can redistribute it and/or modify it under the terms of the GNU General Public
// License as published by the Free Software Foundation, either version 3 of the License, or (at your option) any later
// version. It is distributed WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR
// A PARTICULAR PURPOSE. See LICENSE.txt. Additional permissions: the Modding Exception and the GPL-3.0 Linking
// Exception from CommonLibF4 apply (EXCEPTIONS.txt).

#pragma once

// The one moving card on screen, with Real Videos' player (Media.cpp)

#include "View.h"

struct ID3D11Device;
struct ID3D11DeviceContext;

namespace wc::video
{
	void Init(ID3D11Device* a_device);

	// Render thread. The video's picture now; null until the first one's there (or if Windows can't play it). It plays,
	// round and round, as long as it's asked for every frame.
	Pic Get(ID3D11Device* a_device, ID3D11DeviceContext* a_context, const fs::path& a_file, int a_height, float a_volume);

	void Frame();  // once a frame, after drawing: a video nobody asked for stops
}
