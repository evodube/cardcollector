// Card Collector - collectible card packs for Fallout 4
// Copyright (C) 2026 evodube
//
// This program is free software: you can redistribute it and/or modify it under the terms of the GNU General Public
// License as published by the Free Software Foundation, either version 3 of the License, or (at your option) any later
// version. It is distributed WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR
// A PARTICULAR PURPOSE. See LICENSE.txt. Additional permissions: the Modding Exception and the GPL-3.0 Linking
// Exception from CommonLibF4 apply (EXCEPTIONS.txt).

#pragma once

struct IDXGISwapChain;

namespace Overlay
{
	struct DebugSwitches
	{
		bool hookPresent = true;    // [Debug] bHookPresent
		bool blockInput = true;     // [Debug] bBlockInput: while a screen is open, the game and other mods get no keys
		bool logInput = false;      // [Debug] bLogInput
		bool lowLevelHooks = true;  // [Debug] bLowLevelHooks: keys/mouse from Windows' low-level hooks (else DirectInput only)
	};

	void                 LoadSettings();  // plugin load
	const DebugSwitches& GetDebugSwitches();
	bool                 InstallInput();   // plugin load: keyboard and mouse
	void                 OnDataLoaded();   // translations, the cards, everything in the game
	void                 OnGameLoaded();   // a save was loaded / new game
	void                 OnPresent(IDXGISwapChain* a_swapChain);  // render thread, inside Present
	std::vector<std::string> FontFiles();  // for the print on the packs: ours, then Windows' for the letters it lacks
	int                  SehFilter(EXCEPTION_POINTERS* a_info, const char* a_where);
}
