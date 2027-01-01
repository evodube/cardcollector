// Card Collector - collectible card packs for Fallout 4
// Copyright (C) 2026 evodube
//
// This program is free software: you can redistribute it and/or modify it under the terms of the GNU General Public
// License as published by the Free Software Foundation, either version 3 of the License, or (at your option) any later
// version. It is distributed WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR
// A PARTICULAR PURPOSE. See LICENSE.txt. Additional permissions: the Modding Exception and the GPL-3.0 Linking
// Exception from CommonLibF4 apply (EXCEPTIONS.txt).

#pragma once

// The game's side: the packs and where they are (shops, containers, lying about), opening them, and the save.

#include "Cards.h"

#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace wc::game
{
	// A pack that's been opened: its cards are in the collection already, now they're to be shown
	struct Opened
	{
		CardSet                    set;
		std::vector<int>           pull;
		std::vector<char>          fresh;
		std::vector<std::uint32_t> count;
	};

	bool InstallSave();   // plugin load: the F4SE co-save
	void OnDataLoaded();  // main thread
	void OnGameLoaded();  // a save was loaded, or a new game started
	void Tick();          // main thread, about once a second

	// ---- any thread
	std::shared_ptr<const Library> Cards();
	Collection                     Collected();         // a copy; see Version
	int                            Version();           // goes up when the collection changes
	int                            Packs(const CardSet& a_set);  // carried, as of the last look
	void                           LookAtPacks();       // look again soon
	void                           Refresh();           // read the card folders again (new cards, new sets)
	std::filesystem::path          SetFolder(const std::string& a_folder);  // where a set is
	void                           OpenCarried(const std::string& a_folder);  // one of the player's
	void                           Seen(const std::string& a_id);
	std::optional<Opened>          TakeOpened();        // the next one to show
	void                           ShopTalk(bool a_on);  // talking or trading: the price is set for it
	void                           Notify(std::string a_text);

	bool RegisterPapyrus(RE::BSScript::IVirtualMachine* a_vm);
	void OnCollectionAsked(void (*a_fn)());  // what CardCollector.OpenCollection() does
}
