// Card Collector - collectible card packs for Fallout 4
// Copyright (C) 2026 evodube
//
// This program is free software: you can redistribute it and/or modify it under the terms of the GNU General Public
// License as published by the Free Software Foundation, either version 3 of the License, or (at your option) any later
// version. It is distributed WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR
// A PARTICULAR PURPOSE. See LICENSE.txt. Additional permissions: the Modding Exception and the GPL-3.0 Linking
// Exception from CommonLibF4 apply (EXCEPTIONS.txt).

#pragma once

// CardCollector.esp's records (tools/make_esp.py writes them) and the game's own that the mod works with

#include <cstdint>

namespace wc::forms
{
	inline constexpr auto kFile = "CardCollector.esp";

	enum : std::uint32_t
	{
		kKeyword = 0x800,
		kPerk = 0x801,
		kShop = 0x803,
		kOften = 0x804,
		kSeldom = 0x805,
		kFirstPack = 0x900
	};
	inline constexpr std::uint32_t kPacks = 128;

	// Shops: any container that holds one of these is a general store's (the traders', settlements' and add-ons' included)
	inline constexpr std::uint32_t kStoreLists[] = {
		0x075789,  // VL_Vendor_General
		0x2492EB,  // VL_Vendor_General_Drumlin
		0x08532E,  // LL_Vendor_Junk_A-F: settlements' trading stands
	};
	// ...and the ones that sell odds and ends without those
	inline constexpr std::uint32_t kStores[] = {
		0x1338A5,  // VendorDCSwatters: a sports shop with no cards would be a shame
		0x130D9A,  // VendorVault81Misc
		0x197544,  // VendorBunkerHillDeb
		0x190E59,  // WorkshopVendorChestMisc04TraderRylee
		0x02F5FE,  // REMerchant01VendorChest
		0x249860,  // POIJS011MerchantVendorChest
	};

	// Containers in the world
	inline constexpr std::uint32_t kOftenIn[] = {
		0x023869,  // Prewar_NewsStand
		0x02B6E2,  // LunchPail
		0x064A3C,  // Loot_Prewar_Suitcase_Clothes
	};
	inline constexpr std::uint32_t kSeldomIn[] = {
		0x0BD53C, 0x049DA3, 0x01F453, 0x1A6E4A, 0x1A6E48,  // office desks
		0x017C0D,                                          // CigaretteMachine01
		0x08CD00, 0x06D4C3,                                // pre-war safes
		0x018F7B, 0x11EB5C, 0x11EB5B,                      // pre-war lockers
		0x0913FA, 0x0913FB, 0x0B1E36,                      // dressers
	};

	// Things lying about that a pack may lie in place of, here and there
	inline constexpr std::uint32_t kSpots[] = {
		0x05821A,                      // CigarettePack
		0x05821C,                      // CigaretteCarton
		0x19569E, 0x19569F, 0x1956A0,  // MagazineBurnt01-03
	};
}
