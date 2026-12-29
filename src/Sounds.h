// Card Collector - collectible card packs for Fallout 4
// Copyright (C) 2026 evodube
//
// This program is free software: you can redistribute it and/or modify it under the terms of the GNU General Public
// License as published by the Free Software Foundation, either version 3 of the License, or (at your option) any later
// version. It is distributed WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR
// A PARTICULAR PURPOSE. See LICENSE.txt. Additional permissions: the Modding Exception and the GPL-3.0 Linking
// Exception from CommonLibF4 apply (EXCEPTIONS.txt).

#pragma once

// The pack's and cards' sounds: Data\F4SE\Plugins\CardCollector\Sounds\*.wav (16 bit), through the videos' audio engine

#include "View.h"

namespace wc::sounds
{
	void Load();  // on a thread of its own
	void Play(Sfx a_sound, float a_volume, float a_pitch);
}
