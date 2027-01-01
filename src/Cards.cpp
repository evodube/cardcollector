// Card Collector - collectible card packs for Fallout 4
// Copyright (C) 2026 evodube
//
// This program is free software: you can redistribute it and/or modify it under the terms of the GNU General Public
// License as published by the Free Software Foundation, either version 3 of the License, or (at your option) any later
// version. It is distributed WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR
// A PARTICULAR PURPOSE. See LICENSE.txt. Additional permissions: the Modding Exception and the GPL-3.0 Linking
// Exception from CommonLibF4 apply (EXCEPTIONS.txt).

#include "Cards.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <sstream>

namespace wc
{
	namespace
	{
		constexpr const char* kCodes[kRarities] = { "C", "R", "S", "SR", "SSR", "UR", "LR" };
		constexpr const char* kLong[kRarities] = { "common", "rare", "secret", "secretrare", "supersecretrare", "ultrarare", "legendaryrare" };

		bool IsPicture(const std::string& a_ext)
		{
			for (const char* e : { ".jpg", ".jpeg", ".png", ".webp", ".bmp", ".gif", ".tif", ".tiff" }) {
				if (a_ext == e) {
					return true;
				}
			}
			return false;
		}
		bool IsVideo(const std::string& a_ext) { return a_ext == ".mp4" || a_ext == ".m4v" || a_ext == ".mov" || a_ext == ".wmv"; }

		std::string Trim(std::string_view a_s)
		{
			const auto a = a_s.find_first_not_of(" \t\r\n");
			if (a == std::string_view::npos) {
				return {};
			}
			return std::string(a_s.substr(a, a_s.find_last_not_of(" \t\r\n") - a + 1));
		}

		// Set.ini: "key = value" lines; sections and capitals don't matter
		std::map<std::string, std::string> ReadIni(const fs::path& a_file)
		{
			std::map<std::string, std::string> out;
			std::ifstream                      f(a_file, std::ios::binary);
			std::string                        line;
			bool                               first = true;
			while (std::getline(f, line)) {
				if (first && line.starts_with("\xEF\xBB\xBF")) {
					line.erase(0, 3);
				}
				first = false;
				const auto t = Trim(line);
				if (t.empty() || t[0] == ';' || t[0] == '#' || t[0] == '[') {
					continue;
				}
				const auto eq = t.find('=');
				if (eq != std::string::npos) {
					out[Lower(Trim(std::string_view(t).substr(0, eq)))] = Trim(std::string_view(t).substr(eq + 1));
				}
			}
			return out;
		}

		bool Yes(const std::map<std::string, std::string>& a_ini, const char* a_key, bool a_def)
		{
			const auto it = a_ini.find(a_key);
			if (it == a_ini.end() || it->second.empty()) {
				return a_def;
			}
			const auto v = Lower(it->second);
			return !(v == "0" || v == "no" || v == "false" || v == "off");
		}

		template <class Fn>
		void Each(const fs::path& a_dir, Fn a_fn)  // sorted, and a folder that can't be read is just empty
		{
			std::error_code       ec;
			std::vector<fs::path> all;
			for (fs::directory_iterator it(a_dir, ec), end; !ec && it != end; it.increment(ec)) {
				all.push_back(it->path());
			}
			std::ranges::sort(all);
			for (const auto& p : all) {
				a_fn(p);
			}
		}

		std::string NameOf(const fs::path& a_p) { return Utf8(a_p.stem()); }
		std::string ExtOf(const fs::path& a_p) { return Lower(Utf8(a_p.extension())); }

		// A card straight in the set's folder, its rarity in its name: "SSR - Mingyin", "Mingyin [SSR]", "Mingyin (ssr)", "SSR_Mingyin"
		bool SplitName(const std::string& a_name, Rarity& a_r, std::string& a_rest)
		{
			for (const auto& [open, close] : { std::pair{ '[', ']' }, std::pair{ '(', ')' } }) {
				const auto a = a_name.find(open);
				const auto b = a_name.find(close, a == std::string::npos ? 0 : a);
				if (a != std::string::npos && b != std::string::npos && ParseRarity(std::string_view(a_name).substr(a + 1, b - a - 1), a_r)) {
					a_rest = Trim(a_name.substr(0, a) + a_name.substr(b + 1));
					return !a_rest.empty();
				}
			}
			const auto at = a_name.find_first_of(" -_");
			if (at != std::string::npos) {
				// only the short names here: "Rare Beauty" is a card's name, "R Beauty" isn't
				const auto head = Lower(std::string_view(a_name).substr(0, at));
				for (int i = 0; i < kRarities; ++i) {
					if (head == Lower(kCodes[i]) && a_name.compare(0, at, kCodes[i]) == 0) {
						const auto rest = a_name.find_first_not_of(" -_", at);
						if (rest == std::string::npos) {
							return false;
						}
						a_r = static_cast<Rarity>(i);
						a_rest = Trim(std::string_view(a_name).substr(rest));
						return true;
					}
				}
			}
			return false;
		}

		void Put(std::map<std::string, Card>& a_cards, const std::string& a_setKey, Rarity a_r, const std::string& a_name, const fs::path& a_file, bool a_video)
		{
			const std::string id = a_setKey + "/" + Lower(Code(a_r)) + "/" + Lower(a_name);
			auto&             c = a_cards[id];
			c.id = id;
			if (c.name.empty()) {
				c.name = a_name;
			}
			c.rarity = a_r;
			auto& slot = a_video ? c.video : c.image;
			if (slot.empty()) {
				slot = a_file;
			}
		}

		void PutU32(std::string& a_out, std::uint32_t a_v)
		{
			for (int i = 0; i < 4; ++i) {
				a_out.push_back(static_cast<char>((a_v >> (8 * i)) & 0xFF));
			}
		}
		void PutText(std::string& a_out, const std::string& a_t)
		{
			PutU32(a_out, static_cast<std::uint32_t>(a_t.size()));
			a_out += a_t;
		}
		struct Reader
		{
			std::string_view b;
			bool             ok = true;
			std::uint32_t    U32()
			{
				if (b.size() < 4) {
					ok = false;
					return 0;
				}
				std::uint32_t v = 0;
				for (int i = 0; i < 4; ++i) {
					v |= static_cast<std::uint32_t>(static_cast<unsigned char>(b[i])) << (8 * i);
				}
				b.remove_prefix(4);
				return v;
			}
			std::string Text()
			{
				const auto n = U32();
				if (!ok || n > b.size()) {
					ok = false;
					return {};
				}
				std::string t(b.substr(0, n));
				b.remove_prefix(n);
				return t;
			}
		};
		constexpr std::uint32_t kSaveMagic = 0x31434157;  // "WAC1"
	}

	std::string Utf8(const fs::path& a_p)
	{
		const auto u = a_p.u8string();
		return { reinterpret_cast<const char*>(u.data()), u.size() };
	}
	fs::path FromUtf8Path(const std::string& a_s) { return fs::path(std::u8string(reinterpret_cast<const char8_t*>(a_s.data()), a_s.size())); }

	std::string Lower(std::string_view a_s)
	{
		std::string s(a_s);
		for (auto& c : s) {
			if (c >= 'A' && c <= 'Z') {
				c = static_cast<char>(c - 'A' + 'a');
			}
		}
		return s;
	}

	const char* Code(Rarity a_r) { return kCodes[std::clamp(static_cast<int>(a_r), 0, kRarities - 1)]; }

	bool ParseRarity(std::string_view a_text, Rarity& a_out)
	{
		// letters only, so "Super-Secret Rare", "super secret rare" and "5. SuperSecretRare" are all the same
		std::string t;
		for (const char c : Lower(a_text)) {
			if (c >= 'a' && c <= 'z') {
				t += c;
			} else if (static_cast<unsigned char>(c) >= 0x80) {
				return false;
			}
		}
		for (int i = 0; i < kRarities; ++i) {
			if (t == Lower(kCodes[i]) || t == kLong[i]) {
				a_out = static_cast<Rarity>(i);
				return true;
			}
		}
		if (t == "ultra" || t == "legendary" || t == "legend") {
			a_out = t == "ultra" ? Rarity::UR : Rarity::LR;
			return true;
		}
		return false;
	}

	int CardSet::Count(Rarity a_r) const
	{
		return static_cast<int>(std::ranges::count(cards, a_r, &Card::rarity));
	}

	std::uint32_t PackColor(std::size_t a_i)
	{
		static constexpr std::uint32_t colors[kPackColors] = { 0x3E8FD0, 0xC2477F, 0x3DA38A, 0xD08A32, 0x8A5BD1, 0xB8433F, 0x5C9A3C, 0x4C62C9,
			0xD9B23C, 0x38AFC4, 0xA83FB0, 0x8C5A3A, 0xC9CDD2, 0x2C2C34, 0xE58FA8, 0x6B7F4A };
		return colors[a_i % kPackColors];
	}

	bool WriteSet(const fs::path& a_dir, const std::string& a_name, std::uint32_t a_color)
	{
		const auto               file = a_dir / L"Set.ini";
		std::vector<std::string> lines;
		bool                     bom = false, cr = true;
		{
			std::ifstream f(file, std::ios::binary);
			std::string   line;
			while (std::getline(f, line)) {
				if (lines.empty()) {
					if (line.starts_with("\xEF\xBB\xBF")) {
						line.erase(0, 3);
						bom = true;
					}
					cr = line.ends_with('\r');
				}
				if (line.ends_with('\r')) {
					line.pop_back();
				}
				lines.push_back(line);
			}
		}
		std::string name;
		for (const char c : a_name) {
			name += static_cast<unsigned char>(c) < 0x20 ? ' ' : c;
		}
		char color[8];
		std::snprintf(color, sizeof color, "%06X", static_cast<unsigned>(a_color & 0xFFFFFF));
		const auto put = [&](const char* a_key, const std::string& a_value) {
			const std::string now = std::string(a_key) + "=" + a_value;
			const auto        is = [&](const std::string& a_line, bool a_off) {
                auto t = Trim(a_line);
                if (a_off) {
                    if (t.empty() || t[0] != ';') {
                        return false;
                    }
                    t = Trim(std::string_view(t).substr(1));
                }
                const auto eq = t.find('=');
                return eq != std::string::npos && Lower(Trim(std::string_view(t).substr(0, eq))) == Lower(a_key);
			};
			bool done = false;
			for (const bool off : { false, true }) {  // the line that's there (the last one counts: all of them), or one that's switched off
				for (auto& l : lines) {
					if ((!off || !done) && is(l, off)) {
						l = now;
						done = true;
					}
				}
				if (done) {
					return;
				}
			}
			lines.push_back(now);
		};
		put("Name", std::string(Trim(name)));
		put("Color", color);

		std::ofstream f(file, std::ios::binary | std::ios::trunc);
		if (bom) {
			f << "\xEF\xBB\xBF";
		}
		for (const auto& l : lines) {
			f << l << (cr ? "\r\n" : "\n");
		}
		f.flush();
		return f.good();
	}

	Library Library::Scan(const fs::path& a_root)
	{
		Library         lib;
		std::error_code ec;
		Each(a_root, [&](const fs::path& a_dir) {
			if (!fs::is_directory(a_dir, ec)) {
				return;
			}
			CardSet s;
			s.folder = Utf8(a_dir.filename());
			s.name = s.folder;
			const std::string           key = Lower(s.folder);
			std::map<std::string, Card> cards;

			Each(a_dir, [&](const fs::path& a_p) {
				if (fs::is_directory(a_p, ec)) {
					Rarity r;
					if (!ParseRarity(Utf8(a_p.filename()), r)) {
						lib.problems.push_back(s.folder + "\\" + Utf8(a_p.filename()) + ": not a rarity (C, R, S, SR, SSR, UR or LR)");
						return;
					}
					Each(a_p, [&](const fs::path& a_f) {
						const auto ext = ExtOf(a_f);
						if (IsPicture(ext) || IsVideo(ext)) {
							Put(cards, key, r, NameOf(a_f), a_f, IsVideo(ext));
						}
					});
					return;
				}
				const auto ext = ExtOf(a_p);
				const auto name = NameOf(a_p);
				const auto low = Lower(name);
				if (low == "set" && ext == ".ini") {
					const auto ini = ReadIni(a_p);
					const auto get = [&](const char* k) { const auto it = ini.find(k); return it == ini.end() ? std::string() : it->second; };
					if (!get("name").empty()) {
						s.name = get("name");
					}
					s.about = get("about");
					if (!get("cards").empty()) {
						s.perPack = std::clamp(std::atoi(get("cards").c_str()), 1, 10);
					}
					s.price = std::clamp(std::atoi(get("price").c_str()), 0, 100000);
					auto col = get("color");
					if (!col.empty()) {
						if (col[0] == '#') {
							col.erase(0, 1);
						}
						s.color = static_cast<std::uint32_t>(std::strtoul(col.c_str(), nullptr, 16)) & 0xFFFFFF;
						s.ownColor = true;
					}
					s.shops = Yes(ini, "shops", true);
					s.world = Yes(ini, "world", true);
					for (int i = 0; i < kRarities; ++i) {
						const auto v = get(Lower(kCodes[i]).c_str());
						s.odds[i] = v.empty() ? -1.0f : std::clamp(static_cast<float>(std::atof(v.c_str())), 0.0f, 100.0f);
					}
					return;
				}
				if (!IsPicture(ext) && !IsVideo(ext)) {
					return;
				}
				if (IsPicture(ext) && (low == "pack" || low == "pack front")) {
					s.packFront = a_p;
				} else if (IsPicture(ext) && low == "pack back") {
					s.packBack = a_p;
				} else if (IsPicture(ext) && low == "card back") {
					s.cardBack = a_p;
				} else {
					Rarity      r;
					std::string rest;
					if (SplitName(name, r, rest)) {
						Put(cards, key, r, rest, a_p, IsVideo(ext));
					} else {
						lib.problems.push_back(s.folder + "\\" + Utf8(a_p.filename()) + ": no rarity (put it in a folder named C, R, S, SR, SSR, UR or LR)");
					}
				}
			});

			for (auto& [id, c] : cards) {
				s.cards.push_back(std::move(c));
			}
			if (s.cards.empty()) {
				lib.problems.push_back(s.folder + ": no cards in it, so no packs of it either");
				return;
			}
			std::ranges::stable_sort(s.cards, [](const Card& a, const Card& b) { return a.rarity != b.rarity ? a.rarity < b.rarity : a.id < b.id; });
			if (!s.ownColor) {  // (the game goes by the set's pack item instead: then no two are alike)
				std::uint32_t h = 2166136261u;
				for (const char c : key) {
					h = (h ^ static_cast<unsigned char>(c)) * 16777619u;
				}
				s.color = PackColor(h >> 8);
			}
			lib.sets.push_back(std::move(s));
		});
		std::ranges::stable_sort(lib.sets, [](const CardSet& a, const CardSet& b) { return Lower(a.name) < Lower(b.name); });
		return lib;
	}

	const CardSet* Library::Find(std::string_view a_folder) const
	{
		const auto key = Lower(a_folder);
		for (const auto& s : sets) {
			if (Lower(s.folder) == key) {
				return &s;
			}
		}
		return nullptr;
	}

	std::size_t Library::Cards() const
	{
		std::size_t n = 0;
		for (const auto& s : sets) {
			n += s.cards.size();
		}
		return n;
	}

	// ------------------------------------------------------------------------------------------------ the collection
	std::uint32_t Collection::Has(std::string_view a_id) const
	{
		const auto it = have.find(a_id);
		return it == have.end() ? 0 : it->second;
	}
	int Collection::Found(const CardSet& a_set) const
	{
		return static_cast<int>(std::ranges::count_if(a_set.cards, [&](const Card& c) { return Has(c.id) > 0; }));
	}
	int Collection::Found(const CardSet& a_set, Rarity a_r) const
	{
		return static_cast<int>(std::ranges::count_if(a_set.cards, [&](const Card& c) { return c.rarity == a_r && Has(c.id) > 0; }));
	}
	bool Collection::Add(const std::string& a_id)
	{
		auto& n = have[a_id];
		if (n < 0xFFFFFFFFu) {
			++n;
		}
		if (n == 1) {
			unseen.insert(a_id);
		}
		return n == 1;
	}

	std::string Collection::Write() const
	{
		std::string out;
		PutU32(out, kSaveMagic);
		PutU32(out, opened);
		PutU32(out, static_cast<std::uint32_t>(have.size()));
		for (const auto& [id, n] : have) {
			PutText(out, id);
			PutU32(out, n);
		}
		PutU32(out, static_cast<std::uint32_t>(unseen.size()));
		for (const auto& id : unseen) {
			PutText(out, id);
		}
		return out;
	}

	bool Collection::Read(std::string_view a_bytes)
	{
		Reader     r{ a_bytes };
		Collection c;
		if (r.U32() != kSaveMagic) {
			return false;
		}
		c.opened = r.U32();
		for (auto n = r.U32(); r.ok && n > 0; --n) {
			auto id = r.Text();
			c.have[std::move(id)] = r.U32();
		}
		for (auto n = r.U32(); r.ok && n > 0; --n) {
			c.unseen.insert(r.Text());
		}
		if (!r.ok) {
			return false;
		}
		*this = std::move(c);
		return true;
	}

	// ------------------------------------------------------------------------------------------------ packs
	std::vector<int> Roll(const CardSet& a_set, const Rates& a_rates, const std::function<double()>& a_random)
	{
		std::vector<int> out;
		if (a_set.cards.empty() || a_set.perPack <= 0) {
			return out;
		}
		std::array<std::vector<int>, kRarities> by;  // each rarity's cards still not in this pack
		for (std::size_t i = 0; i < a_set.cards.size(); ++i) {
			by[static_cast<int>(a_set.cards[i].rarity)].push_back(static_cast<int>(i));
		}
		const auto full = by;
		const auto take = [&](int a_r) {
			auto& left = by[a_r];
			if (left.empty()) {
				left = full[a_r];  // every one of them is in already: round again
			}
			const auto at = (std::min)(static_cast<std::size_t>(a_random() * static_cast<double>(left.size())), left.size() - 1);
			out.push_back(left[at]);
			left.erase(left.begin() + static_cast<std::ptrdiff_t>(at));
		};
		const auto most = static_cast<std::size_t>(a_set.perPack);

		// one of each rarity, as often as its chance says; the rarest first, so a small pack never leaves one out
		for (int r = kRarities - 1; r >= 0 && out.size() < most; --r) {
			const float chance = a_set.odds[r] >= 0.0f ? a_set.odds[r] : a_rates.chance[r];
			if (!full[r].empty() && a_random() * 100.0 < chance) {
				take(r);
			}
		}
		// the rest
		Odds  fill{};
		float sum = 0.0f;
		for (int r = 0; r < kRarities; ++r) {
			sum += fill[r] = full[r].empty() ? 0.0f : (std::max)(0.0f, a_rates.fill[r]);
		}
		if (sum <= 0.0f) {  // none of those in this set: its most common ones
			for (int r = 0; r < kRarities; ++r) {
				if (!full[r].empty()) {
					sum = fill[r] = 1.0f;
					break;
				}
			}
		}
		while (out.size() < most) {
			double x = a_random() * sum;
			int    pick = 0;
			for (int r = 0; r < kRarities; ++r) {
				if (fill[r] <= 0.0f) {
					continue;
				}
				pick = r;
				if (x < fill[r]) {
					break;
				}
				x -= fill[r];
			}
			take(pick);
		}
		std::ranges::stable_sort(out, [&](int a, int b) { return a_set.cards[a].rarity < a_set.cards[b].rarity; });
		return out;
	}

	// ------------------------------------------------------------------------------------------------ slots
	void Slots::Load(const fs::path& a_file)
	{
		folders.clear();
		std::ifstream f(a_file, std::ios::binary);
		std::string   line;
		while (std::getline(f, line)) {
			const auto t = Trim(line);
			const auto eq = t.find('=');
			if (t.empty() || t[0] == ';' || eq == std::string::npos) {
				continue;
			}
			const int n = std::atoi(t.c_str());
			if (n < 1 || n > 4096) {
				continue;
			}
			if (folders.size() < static_cast<std::size_t>(n)) {
				folders.resize(static_cast<std::size_t>(n));
			}
			folders[static_cast<std::size_t>(n) - 1] = Trim(std::string_view(t).substr(eq + 1));
		}
	}

	bool Slots::Save(const fs::path& a_file) const
	{
		std::error_code ec;
		fs::create_directories(a_file.parent_path(), ec);
		std::ofstream f(a_file, std::ios::binary | std::ios::trunc);
		f << "; Which pack item belongs to which card set. Written by Card Collector: a set keeps its number for good, so that\r\n"
			 "; the packs in your saves stay what they are. Renaming a set's folder? Change its name here too.\r\n";
		for (std::size_t i = 0; i < folders.size(); ++i) {
			if (!folders[i].empty()) {
				f << (i + 1) << "=" << folders[i] << "\r\n";
			}
		}
		f.flush();
		return static_cast<bool>(f);
	}

	int Slots::Of(std::string_view a_folder) const
	{
		const auto key = Lower(a_folder);
		for (std::size_t i = 0; i < folders.size(); ++i) {
			if (!folders[i].empty() && Lower(folders[i]) == key) {
				return static_cast<int>(i);
			}
		}
		return -1;
	}

	bool Slots::Assign(const Library& a_lib, std::size_t a_most)
	{
		bool added = false;
		for (const auto& s : a_lib.sets) {
			if (Of(s.folder) >= 0) {
				continue;
			}
			auto it = std::ranges::find(folders, std::string());
			if (it == folders.end()) {
				if (folders.size() >= a_most) {
					break;
				}
				it = folders.insert(folders.end(), std::string());
			}
			*it = s.folder;
			added = true;
		}
		return added;
	}
}
