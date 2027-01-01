// Card Collector - collectible card packs for Fallout 4
// Copyright (C) 2026 evodube
//
// This program is free software: you can redistribute it and/or modify it under the terms of the GNU General Public
// License as published by the Free Software Foundation, either version 3 of the License, or (at your option) any later
// version. It is distributed WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR
// A PARTICULAR PURPOSE. See LICENSE.txt. Additional permissions: the Modding Exception and the GPL-3.0 Linking
// Exception from CommonLibF4 apply (EXCEPTIONS.txt).

#pragma once

// The card sets on disk, what a pack holds, and what the player has collected. No game code in here, so all of it can
// be tested without the game (tests/cards_test.cpp).
//
//   Data\CardCollector\<Set>\<Rarity>\<Card>.jpg (or .png, .webp...)     the card
//                                  <Card>.mp4                         its moving version, if it has one (same name)
//   Data\CardCollector\<Set>\Set.ini                                     optional: name, odds, price, colour...
//
// Every folder is a set, every picture a card. Nothing is counted or listed anywhere else: put a file in and it's there.

#include <array>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <string_view>
#include <vector>

namespace wc
{
	namespace fs = std::filesystem;

	enum class Rarity : std::uint8_t
	{
		C,    // Common
		R,    // Rare
		S,    // Secret
		SR,   // Secret Rare
		SSR,  // Super Secret Rare
		UR,   // Ultra Rare
		LR,   // Legendary Rare
		kCount
	};
	inline constexpr int kRarities = static_cast<int>(Rarity::kCount);
	using Odds = std::array<float, kRarities>;

	// What's in a pack: for each rarity, how often a pack has one (%); then the places left over are filled up by "fill"
	// (shares: they needn't add up to anything)
	struct Rates
	{
		Odds chance{ 100.0f, 100.0f, 100.0f, 50.0f, 15.0f, 5.0f, 2.5f };
		Odds fill{ 60.0f, 27.0f, 13.0f, 0.0f, 0.0f, 0.0f, 0.0f };
	};

	const char* Code(Rarity a_r);  // "SSR"
	// "SSR", "Super Secret Rare", "6 - SSR"... in any capitals; false if it's none of them
	bool ParseRarity(std::string_view a_text, Rarity& a_out);

	struct Card
	{
		std::string id;    // "<set>/<rarity>/<name>", lower case: what the save remembers it by
		std::string name;  // the file's name
		Rarity      rarity = Rarity::C;
		fs::path    image;  // empty: the video's first picture is used
		fs::path    video;  // empty: a still card
	};

	struct CardSet
	{
		std::string       folder;  // the folder's name: what the save and the packs know the set by
		std::string       name;    // what's shown (Set.ini's Name, or the folder's)
		std::string       about;   // one line under it
		fs::path          packFront, packBack, cardBack;  // the set's own pictures, if it has them
		Odds              odds{ -1, -1, -1, -1, -1, -1, -1 };  // this set's own chances; -1 = the settings'
		int               perPack = 10;
		int               price = 0;  // 0 = the settings'
		std::uint32_t     color = 0;  // its packs', 0xRRGGBB
		bool              ownColor = false;  // from its Set.ini; otherwise one of PackColor's
		bool              shops = true, world = true;
		std::vector<Card> cards;  // rarest last, by name within a rarity

		[[nodiscard]] int Count(Rarity a_r) const;
	};

	struct Library
	{
		std::vector<CardSet>     sets;      // by name
		std::vector<std::string> problems;  // for the log

		static Library               Scan(const fs::path& a_root);
		[[nodiscard]] const CardSet* Find(std::string_view a_folder) const;
		[[nodiscard]] std::size_t    Cards() const;
	};

	// What the player has. One a character: it goes in the save game.
	struct Collection
	{
		std::map<std::string, std::uint32_t, std::less<>> have;    // card id -> how many
		std::set<std::string, std::less<>>                unseen;  // pulled, not looked at in the collection yet
		std::uint32_t                                     opened = 0;

		[[nodiscard]] std::uint32_t Has(std::string_view a_id) const;
		[[nodiscard]] int           Found(const CardSet& a_set) const;
		[[nodiscard]] int           Found(const CardSet& a_set, Rarity a_r) const;
		bool                        Add(const std::string& a_id);  // true: the first of it

		// as bytes for the save, and back (false: not ours, or cut short; nothing's changed then)
		[[nodiscard]] std::string Write() const;
		bool                      Read(std::string_view a_bytes);
	};

	// A pack from this set: indexes into its cards, rarest last. a_random gives 0 <= x < 1. A rarity the set has no cards
	// of is left out. A card comes twice in a pack only when there aren't enough different ones.
	std::vector<int> Roll(const CardSet& a_set, const Rates& a_rates, const std::function<double()>& a_random);

	// Which of the plugin's pack items belongs to which set. Kept in a file so that a set keeps its item when others are
	// added or taken out: the items in people's saves mustn't change into something else.
	struct Slots
	{
		std::vector<std::string> folders;  // by slot; empty = free

		void                      Load(const fs::path& a_file);
		bool                      Save(const fs::path& a_file) const;
		int                       Of(std::string_view a_folder) const;               // -1: none
		bool                      Assign(const Library& a_lib, std::size_t a_most);  // true: something was added
	};

	// Colors for the packs of sets that don't say theirs, all well apart
	inline constexpr std::size_t kPackColors = 16;
	std::uint32_t                PackColor(std::size_t a_i);

	// A set's Name and Color in its Set.ini, made if there's none; everything else in it stays as it is. An empty name: the
	// folder's. False: it couldn't be written.
	bool WriteSet(const fs::path& a_dir, const std::string& a_name, std::uint32_t a_color);

	std::string Utf8(const fs::path& a_p);
	fs::path    FromUtf8Path(const std::string& a_s);
	std::string Lower(std::string_view a_s);  // A-Z only
}
