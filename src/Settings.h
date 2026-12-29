// Waifu Cards - collectible card packs for Fallout 4
// Copyright (C) 2026 evodube
//
// This program is free software: you can redistribute it and/or modify it under the terms of the GNU General Public
// License as published by the Free Software Foundation, either version 3 of the License, or (at your option) any later
// version. It is distributed WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR
// A PARTICULAR PURPOSE. See LICENSE.txt. Additional permissions: the Modding Exception and the GPL-3.0 Linking
// Exception from CommonLibF4 apply (EXCEPTIONS.txt).

#pragma once

#include "Cards.h"
#include "Look.h"

namespace Settings
{
	struct Data
	{
		// packs
		std::array<float, wc::kRarities> odds{ 50.0f, 26.0f, 13.0f, 6.5f, 3.0f, 1.2f, 0.3f };  // % for each card, C to LR
		int                              best = 2;  // the last card of a pack is at least this (a Rarity; 0 = no promise)
		int                              price = 100;
		bool                             fixedPrice = true;  // shops ask that whatever your Charisma

		// where they are
		int   shopStock = 4;      // packs in every general store
		int   often = 15;         // % of newsstands, lunch pails and suitcases with a pack in them
		int   seldom = 3;         // % of desks, safes, lockers, dressers and cigarette machines
		int   lying = 8;          // % of the cigarette packs and burnt magazines lying about that are a card pack instead

		// opening
		wc::Look look;
		float    soundVolume = 0.7f;
		float    videoVolume = 0.7f;

		int         key = 0x23;  // End: the collection
		bool        allowInCombat = false;
		bool        controller = true;
		float       mouseSpeed = 1.0f;
		std::string language;

		// [Debug]
		bool hookPresent = true;
		bool blockInput = true;
		bool logInput = false;
		bool lowLevelHooks = true;
	};

	void  Load();  // plugin load
	Data& Get();
	void  Changed();  // save soon (the INI is written on a thread of our own)
	int   Version();  // goes up with every change

	wc::Odds    OddsNow();
	void        RegisterMenu();  // the page in F4SE Menu Framework (nothing without it). After the game's data has loaded
	std::string KeyName(int a_vk);
}
