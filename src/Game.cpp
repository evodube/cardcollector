// Card Collector - collectible card packs for Fallout 4
// Copyright (C) 2026 evodube
//
// This program is free software: you can redistribute it and/or modify it under the terms of the GNU General Public
// License as published by the Free Software Foundation, either version 3 of the License, or (at your option) any later
// version. It is distributed WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR
// A PARTICULAR PURPOSE. See LICENSE.txt. Additional permissions: the Modding Exception and the GPL-3.0 Linking
// Exception from CommonLibF4 apply (EXCEPTIONS.txt).

#include "Game.h"

#include "Decode.h"
#include "Forms.h"
#include "Lang.h"
#include "Overlay.h"
#include "Settings.h"
#include "Wrapper.h"

namespace wc::game
{
	namespace
	{
		const fs::path kRoot = L"Data\\CardCollector";
		const fs::path kSlotsFile = L"Data\\F4SE\\Plugins\\CardCollector\\PackSlots.txt";

		// ---- shared between threads
		std::mutex                     g_mtx;
		std::shared_ptr<const Library> g_lib = std::make_shared<Library>();
		Collection                     g_col;
		std::map<std::string, int>     g_packs;   // set folder (lower case) -> carried
		std::deque<Opened>             g_opened;
		std::unordered_set<std::uint32_t> g_spots;    // where a pack was put in the world (the thing it lies in place of)
		std::uint32_t                  g_seed = 0;  // decides where, one a character
		std::atomic<int>               g_version{ 1 };
		std::atomic<bool>              g_inGame{ false };
		void (*g_collectionAsked)() = nullptr;

		// ---- the main thread's
		Slots                                 g_slots;
		RE::AlchemyItem*                      g_items[forms::kPacks]{};
		RE::BGSPerk*                          g_perk = nullptr;
		RE::TESLevItem *                      g_shop = nullptr, *g_often = nullptr, *g_seldom = nullptr;
		std::unordered_set<std::uint32_t>     g_listed;  // slots already in the shops' and loot lists
		std::vector<int>                      g_worldSlots;  // sets whose packs may lie about
		std::unordered_set<std::uint32_t>     g_cells;   // attached cells already gone through
		bool                                  g_ready = false, g_perkGiven = false;
		bool                                  g_shopTalk = false;
		int                                   g_settingsSeen = -1;
		std::mt19937_64                       g_rng{ std::random_device{}() };

		// a part of this that crashes is switched off, with a line in the log: the game goes on
		std::atomic<bool> g_broken[8]{};
		enum Part
		{
			kSetup,
			kWorld,
			kCount,
			kGive,
			kPrice,
			kPerk,
			kEquip,
			kOpen,
			kPaint
		};
		template <class Fn>
		bool Fenced(Part a_part, const char* a_what, Fn a_fn)  // no C++ objects with destructors in here: __try needs that
		{
			if (g_broken[a_part]) {
				return false;
			}
			__try {
				return a_fn();
			} __except (Overlay::SehFilter(GetExceptionInformation(), a_what)) {
				g_broken[a_part] = true;
				return false;
			}
		}

		void OnMain(std::function<void()> a_fn)
		{
			if (auto* t = F4SE::GetTaskInterface()) {
				t->AddTask(std::move(a_fn));
			}
		}

		template <class T>
		T* Own(std::uint32_t a_id)
		{
			auto* dh = RE::TESDataHandler::GetSingleton();
			return dh ? dh->LookupForm<T>(a_id, forms::kFile) : nullptr;
		}

		int SlotOf(const RE::TESForm* a_form)
		{
			for (std::uint32_t i = 0; i < forms::kPacks; ++i) {
				if (a_form && g_items[i] == a_form) {
					return static_cast<int>(i);
				}
			}
			return -1;
		}

		const CardSet* SetOf(const Library& a_lib, int a_slot)
		{
			return a_slot >= 0 && a_slot < static_cast<int>(g_slots.folders.size()) && !g_slots.folders[static_cast<std::size_t>(a_slot)].empty() ? a_lib.Find(g_slots.folders[static_cast<std::size_t>(a_slot)]) : nullptr;
		}

		// ---------------------------------------------------------------- setting up
		void AddToLists(int a_slot, const CardSet& a_set)
		{
			if (!g_listed.insert(static_cast<std::uint32_t>(a_slot)).second) {
				return;
			}
			auto* item = g_items[a_slot];
			if (a_set.shops && g_shop) {
				g_shop->AddLeveledObject(1, 1, 0, item, nullptr);
			}
			if (a_set.world) {
				g_worldSlots.push_back(a_slot);
				for (auto* l : { g_often, g_seldom }) {
					if (l) {
						l->AddLeveledObject(1, 1, 0, item, nullptr);
					}
				}
			}
		}

		void ApplyChances()
		{
			const auto& c = Settings::Get();
			if (g_often) {
				g_often->chanceNone = static_cast<std::int8_t>(100 - std::clamp(c.often, 0, 100));
			}
			if (g_seldom) {
				g_seldom->chanceNone = static_cast<std::int8_t>(100 - std::clamp(c.seldom, 0, 100));
			}
		}

		// What a pack is worth. Shops multiply that by the player's Charisma: with the fixed price it's divided by the same
		// while talking or trading, so that what they ask is the price that was set.
		void ApplyPrices(const Library& a_lib)
		{
			const auto& c = Settings::Get();
			float       markup = 1.0f;
			if (g_shopTalk && c.fixedPrice) {
				auto* pc = RE::PlayerCharacter::GetSingleton();
				auto* av = RE::ActorValue::GetSingleton();
				if (pc && av && av->charisma) {
					// as the game has it: from fBarterMax (3.5) down by a tenth of the way to fBarterMin (2.0) a point of
					// Charisma, never under fBarterBuyMax (1.2)
					markup = (std::max)(1.2f, 3.5f - 0.15f * pc->GetActorValue(*av->charisma));
				}
			}
			for (std::uint32_t i = 0; i < forms::kPacks; ++i) {
				if (g_items[i]) {
					const auto* s = SetOf(a_lib, static_cast<int>(i));
					const int   price = s && s->price > 0 ? s->price : c.price;
					g_items[i]->data.costOverride = (std::max)(1, static_cast<int>(std::lround(price / markup)));
				}
			}
		}

		// ---------------------------------------------------------------- each set's own pack: its color, with its name on it
		// Painted into the texture of its pack item's model, before the game first loads that. Only when something about it has
		// changed: the file says what it was made from.
		struct PackJob
		{
			int            slot = 0;
			const CardSet* set = nullptr;
			std::uint64_t  mark = 0;
			fs::path       file;
			bool           ready = false;  // there's a texture of the set's to show
		};

		Pixels ReadPixels(const fs::path& a_file, int a_most = 1024)
		{
			std::ifstream                   f(a_file, std::ios::binary);
			const std::vector<std::uint8_t> bytes((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
			Decode::Image                   img;
			std::string                     error;
			if (bytes.empty() || !Decode::Pixels(bytes.data(), bytes.size(), a_most, a_most, img, error)) {
				spdlog::warn("Packs: {} can't be used ({})", Utf8(a_file), bytes.empty() ? "not there" : error);
				return {};
			}
			return { img.w, img.h, std::move(img.rgba) };
		}

		std::uint64_t MarkOf(const CardSet& a_set, const std::string& a_count)
		{
			std::uint64_t h = 14695981039346656037ull;
			const auto    add = [&](std::string_view a_s) {
                for (const char c : a_s) {
                    h = (h ^ static_cast<unsigned char>(c)) * 1099511628211ull;
                }
                h = (h ^ 0xFF) * 1099511628211ull;
			};
			add("1");  // (one more whenever PaintWrapper paints something else)
			add(a_set.name);
			add(a_count);
			add(std::to_string(a_set.color));
			for (const auto& p : { a_set.packFront, a_set.packBack }) {
				std::error_code ec;
				add(p.empty() ? std::string() : std::format("{} {} {}", Utf8(p), fs::file_size(p, ec), fs::last_write_time(p, ec).time_since_epoch().count()));
			}
			return h ? h : 1;
		}

		void PaintPacks(const Library& a_lib)
		{
			const fs::path       dir = L"Data\\Textures\\CardCollector\\Packs";
			std::vector<PackJob> all;
			std::size_t          due = 0;
			const auto           count = [](const CardSet& a_set) { return F("pack.cards", { { "count", std::to_string(a_set.perPack) } }); };
			for (const auto& s : a_lib.sets) {
				const int slot = g_slots.Of(s.folder);
				if (slot < 0 || slot >= static_cast<int>(forms::kPacks) || !g_items[slot]) {
					continue;
				}
				PackJob       j{ slot, &s, MarkOf(s, count(s)), dir / std::format("Pack{:03}_d.dds", slot), false };
				std::uint8_t  head[kWrapperHead]{};
				std::ifstream f(j.file, std::ios::binary);
				f.read(reinterpret_cast<char*>(head), sizeof head);
				const auto was = WrapperMark(head, static_cast<std::size_t>(f.gcount()));
				j.ready = was != 0;
				due += was != j.mark;
				if (was == j.mark) {
					j.mark = 0;
				}
				all.push_back(std::move(j));
			}
			if (due) {
				std::atomic<std::size_t> next{ 0 }, painted{ 0 };
				const auto               start = std::chrono::steady_clock::now();
				// on threads of their own (Windows' picture decoders want one set up for them), which are waited for
				Pixels            foil, foilBack, emblem, wear;
				std::atomic<bool> read{ false };
				const auto        work = [&]() {
                    for (std::size_t i; (i = next++) < all.size();) {
                        auto& j = all[i];
                        if (!j.mark) {
                            continue;
                        }
                        try {
                            const auto front = j.set->packFront.empty() ? Pixels{} : ReadPixels(j.set->packFront);
                            const auto back = j.set->packBack.empty() ? Pixels{} : ReadPixels(j.set->packBack);
                            Wrapper    w;
                            w.name = Upper(j.set->name);
                            w.count = Upper(count(*j.set));
                            w.color = j.set->color;
                            w.foil = &foil;
                            w.foilBack = &foilBack;
                            w.emblem = &emblem;
                            w.wear = &wear;
                            w.front = &front;
                            w.back = &back;
                            w.fonts = Overlay::FontFiles();
                            auto dds = PaintWrapper(w, j.mark);
                            if (dds.empty()) {
                                continue;
                            }
                            std::error_code ec;
                            fs::create_directories(j.file.parent_path(), ec);
                            std::ofstream f(j.file, std::ios::binary | std::ios::trunc);
                            if (!f) {
                                spdlog::warn("Packs: {} can't be written now", Utf8(j.file));  // (an older one's still there, whole)
                                continue;
                            }
                            // its mark goes in last: a file that's cut short is never taken for a good one
                            const std::vector<char> mark(dds.begin() + kWrapperMarkAt, dds.begin() + kWrapperMarkAt + 8);
                            std::fill_n(dds.begin() + kWrapperMarkAt, 8, std::uint8_t{ 0 });
                            f.write(reinterpret_cast<const char*>(dds.data()), static_cast<std::streamsize>(dds.size()));
                            f.flush();
                            j.ready = false;
                            if (f.good()) {
                                f.seekp(static_cast<std::streamoff>(kWrapperMarkAt));
                                f.write(mark.data(), 8);
                                f.flush();
                                j.ready = f.good();
                            }
                            painted += j.ready;
                            if (!j.ready) {
                                spdlog::warn("Packs: {} couldn't be written", Utf8(j.file));
                            }
                        } catch (const std::exception& e) {
                            j.ready = false;
                            spdlog::warn("Packs: {}: {}", j.set->folder, e.what());
                        }
                    }
				};
				const auto art = [&]() {
					const fs::path dir2 = L"Data\\F4SE\\Plugins\\CardCollector\\Art";
					try {
						foil = ReadPixels(dir2 / L"Foil.png");
						foilBack = ReadPixels(dir2 / L"FoilBack.png");
						emblem = ReadPixels(dir2 / L"Emblem.png");
						wear = ReadPixels(dir2 / L"Wear.png");
					} catch (const std::exception& e) {
						spdlog::warn("Packs: {}", e.what());  // (without the foil nothing's painted)
					}
				};
				// fenced: if anything goes wrong in here, packs look like they did before; the game goes on
				const auto thread = [&](bool a_first) {
					Decode::ThreadInit();
					if (a_first) {
						Fenced(kPaint, "Pack art", [&]() { art(); return true; });
						read = true;
						read.notify_all();
					} else {
						read.wait(false);
					}
					Fenced(kPaint, "Painting packs", [&]() { work(); return true; });
					Decode::ThreadShutdown();
				};
				{
					std::vector<std::jthread> threads;
					const auto                n = std::clamp<std::size_t>(std::thread::hardware_concurrency() / 2, 1, (std::min)(due, std::size_t{ 8 }));
					for (std::size_t i = 0; i < n; ++i) {
						threads.emplace_back(thread, i == 0);
					}
				}
				spdlog::info("Packs: {} of {} painted, in {} ms", painted.load(), due, std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start).count());
			}
			for (const auto& j : all) {
				const auto model = j.ready ? std::format("CardCollector\\Packs\\Pack{:03}.nif", j.slot) : std::string("CardCollector\\Pack.nif");
				auto*      has = static_cast<RE::TESModel*>(g_items[j.slot]);
				if (!has->model.c_str() || model != has->model.c_str()) {
					has->model = model.c_str();
				}
			}
		}

		// The card folders, and everything that follows from them: names, prices, which packs there are
		void ReadCards()
		{
			auto lib = std::make_shared<Library>(Library::Scan(kRoot));
			if (g_slots.Assign(*lib, forms::kPacks) && !g_slots.Save(kSlotsFile)) {
				spdlog::warn("Couldn't write {}: sets added later may get other sets' packs", Utf8(kSlotsFile));
			}
			for (auto& s : lib->sets) {
				const int slot = g_slots.Of(s.folder);
				if (slot >= 0 && !s.ownColor) {
					s.color = PackColor(static_cast<std::size_t>(slot));
				}
				if (slot < 0 || slot >= static_cast<int>(forms::kPacks)) {
					lib->problems.push_back(s.folder + ": no pack item left for it (" + std::to_string(forms::kPacks) + " sets at most)");
					continue;
				}
				if (auto* item = g_items[slot]) {
					item->fullName = F("pack.name", { { "set", s.name } });
					AddToLists(slot, s);
				}
			}
			PaintPacks(*lib);
			ApplyPrices(*lib);
			std::shared_ptr<const Library> was;
			{
				std::lock_guard lk(g_mtx);
				was = std::exchange(g_lib, lib);
			}
			static bool first = true;
			if (first || was->Cards() != lib->Cards() || was->sets.size() != lib->sets.size()) {
				first = false;
				std::error_code ec;
				spdlog::info("Cards: {} in {} sets, from {}", lib->Cards(), lib->sets.size(), Utf8(fs::absolute(kRoot, ec)));
				for (const auto& s : lib->sets) {
					std::string by;
					int         videos = 0;
					for (int i = 0; i < kRarities; ++i) {
						by += std::format(" {} {}", Code(static_cast<Rarity>(i)), s.Count(static_cast<Rarity>(i)));
					}
					for (const auto& c : s.cards) {
						videos += c.video.empty() ? 0 : 1;
					}
					spdlog::info("  {} (pack item {}):{}, {} of them move", s.folder, g_slots.Of(s.folder) + 1, by, videos);
				}
				for (const auto& p : lib->problems) {
					spdlog::warn("  {}", p);
				}
			}
			++g_version;
		}

		void SetupContainers()
		{
			auto* dh = RE::TESDataHandler::GetSingleton();
			int   stores = 0, often = 0, seldom = 0;
			const int stock = Settings::Get().shopStock;
			std::unordered_set<std::uint32_t> done;
			const auto store = [&](RE::TESObjectCONT* a_c) {
				if (stock > 0 && g_shop && a_c && done.insert(a_c->GetFormID()).second) {
					a_c->AddObject(g_shop, stock, nullptr);
					++stores;
				}
			};
			for (auto* c : dh->GetFormArray<RE::TESObjectCONT>()) {
				if (!c) {
					continue;
				}
				bool general = false;
				c->ForEachContainerObject([&](RE::ContainerObject& a_o) {
					general |= a_o.obj && std::ranges::find(forms::kStoreLists, a_o.obj->GetFormID()) != std::end(forms::kStoreLists);
					return !general;  // (false stops it)
				});
				if (general) {
					store(c);
				}
			}
			for (const auto id : forms::kStores) {
				store(RE::TESForm::GetFormByID<RE::TESObjectCONT>(id));
			}
			for (const auto id : forms::kOftenIn) {
				if (auto* c = RE::TESForm::GetFormByID<RE::TESObjectCONT>(id); c && g_often) {
					c->AddObject(g_often, 1, nullptr);
					++often;
				}
			}
			for (const auto id : forms::kSeldomIn) {
				if (auto* c = RE::TESForm::GetFormByID<RE::TESObjectCONT>(id); c && g_seldom) {
					c->AddObject(g_seldom, 1, nullptr);
					++seldom;
				}
			}
			spdlog::info("Packs: {} in each of {} shops; {} + {} kinds of containers in the world", stock, stores, often, seldom);
		}

		// ---------------------------------------------------------------- the player's packs
		std::uint32_t CountOf(const RE::TESBoundObject* a_item)
		{
			auto* pc = RE::PlayerCharacter::GetSingleton();
			if (!pc || !pc->inventoryList || !a_item) {
				return 0;
			}
			RE::BSAutoReadLock lk(pc->inventoryList->rwLock);
			for (auto& i : pc->inventoryList->data) {
				if (i.object == a_item) {
					return i.GetCount();
				}
			}
			return 0;
		}

		void CountPacks()
		{
			std::map<std::string, int> now;
			auto*                      pc = RE::PlayerCharacter::GetSingleton();
			if (pc && pc->inventoryList) {
				RE::BSAutoReadLock lk(pc->inventoryList->rwLock);
				for (auto& i : pc->inventoryList->data) {
					if (!i.object || i.object->GetFormType() != RE::ENUM_FORM_ID::kALCH) {
						continue;
					}
					const int slot = SlotOf(i.object);
					if (slot >= 0 && slot < static_cast<int>(g_slots.folders.size())) {
						now[Lower(g_slots.folders[static_cast<std::size_t>(slot)])] += static_cast<int>(i.GetCount());
					}
				}
			}
			std::lock_guard lk(g_mtx);
			g_packs = std::move(now);
		}

		bool GiveOne(RE::TESBoundObject* a_item)
		{
			auto* pc = RE::PlayerCharacter::GetSingleton();
			if (pc && a_item) {
				pc->AddObjectToContainer(a_item, {}, 1, nullptr, RE::ITEM_REMOVE_REASON::kNone);
			}
			return true;
		}

		bool TakeOne(RE::TESBoundObject* a_item)
		{
			auto* pc = RE::PlayerCharacter::GetSingleton();
			if (!pc || !a_item || CountOf(a_item) == 0) {
				return false;
			}
			RE::TESObjectREFR::RemoveItemData d(a_item, 1);
			pc->RemoveItem(d);
			return true;
		}

		bool InCombat()
		{
			auto* pc = RE::PlayerCharacter::GetSingleton();
			return pc && !Settings::Get().allowInCombat && pc->IsInCombat();
		}

		// A pack that's just left the player's things: its cards into the collection, then onto the screen. False (and the
		// pack given back by whoever asked) if it can't be opened now.
		bool OpenSlot(int a_slot)
		{
			std::shared_ptr<const Library> lib = Cards();
			const auto*                    set = SetOf(*lib, a_slot);
			if (!set) {
				Notify(T("hud.noset"));
				return false;
			}
			if (InCombat()) {
				Notify(T("hud.combat"));
				return false;
			}
			const auto& c = Settings::Get();
			Opened      o;
			o.set = *set;
			o.pull = Roll(*set, c.rates, []() { return std::uniform_real_distribution<double>(0.0, 1.0)(g_rng); });
			std::string log;
			{
				std::lock_guard lk(g_mtx);
				for (const int i : o.pull) {
					const auto& card = set->cards[static_cast<std::size_t>(i)];
					o.fresh.push_back(g_col.Add(card.id) ? 1 : 0);
					o.count.push_back(g_col.Has(card.id));
					log += std::format("{}{} {}", log.empty() ? "" : ", ", Code(card.rarity), card.name);
				}
				++g_col.opened;
				g_opened.push_back(std::move(o));
			}
			++g_version;
			spdlog::info("Opened a pack of {}: {}", set->folder, log);
			return true;
		}

		void OnEquipRaw(const RE::TESEquipEvent& a_e)
		{
			if (!a_e.equipped || !g_ready) {
				return;
			}
			auto* pc = RE::PlayerCharacter::GetSingleton();
			if (!pc || a_e.actor.get() != pc) {
				return;
			}
			const int slot = SlotOf(RE::TESForm::GetFormByID(a_e.baseObject));
			if (slot < 0) {
				return;
			}
			// used up by the game itself, like any other item in Aid; the rest once it's done with that
			OnMain([slot]() {
				Fenced(kOpen, "OpenUsed", [&]() {
					if (!OpenSlot(slot)) {
						GiveOne(g_items[slot]);
					}
					CountPacks();
					return true;
				});
			});
		}

		class EquipSink final : public RE::BSTEventSink<RE::TESEquipEvent>
		{
		public:
			RE::BSEventNotifyControl ProcessEvent(const RE::TESEquipEvent& a_e, RE::BSTEventSource<RE::TESEquipEvent>*) override
			{
				Fenced(kEquip, "Equip", [&]() { OnEquipRaw(a_e); return true; });
				return RE::BSEventNotifyControl::kContinue;
			}
		};

		bool TakeAndOpen(int a_slot)
		{
			auto* item = a_slot >= 0 ? g_items[a_slot] : nullptr;
			if (!TakeOne(item)) {
				return false;
			}
			if (!OpenSlot(a_slot)) {
				GiveOne(item);
				return false;
			}
			CountPacks();
			return true;
		}

		// ---------------------------------------------------------------- packs lying about
		// In a cell the player's just got near, some of the cigarette packs and burnt magazines are a card pack instead: which
		// ones is settled by the character's seed, so it's the same however often they come by; each only ever once.
		std::uint32_t Mix(std::uint32_t a_x)
		{
			a_x ^= a_x >> 16;
			a_x *= 0x7FEB352Du;
			a_x ^= a_x >> 15;
			a_x *= 0x846CA68Bu;
			return a_x ^ (a_x >> 16);
		}

		void LookThroughCell(RE::TESObjectCELL* a_cell)
		{
			auto*         pc = RE::PlayerCharacter::GetSingleton();
			const int     chance = Settings::Get().lying;
			std::uint32_t seed = 0;
			{
				std::lock_guard lk(g_mtx);
				seed = g_seed;
			}
			std::vector<RE::ObjectRefHandle> picks;
			a_cell->ForEachReferenceInRange(pc->data.location, 1.0e9f, [&](RE::TESObjectREFR* a_ref) {
				const auto* base = a_ref ? a_ref->GetObjectReference() : nullptr;
				if (base && std::ranges::find(forms::kSpots, base->GetFormID()) != std::end(forms::kSpots)) {
					const auto id = a_ref->GetFormID();
					// (nobody's belongings, nothing the player dropped or that's gone already)
					if ((id >> 24) != 0xFF && !a_ref->IsDisabled() && !a_ref->IsDeleted() && Mix(id ^ seed) % 1000 < static_cast<std::uint32_t>(chance) * 10 && !a_ref->GetOwner()) {
						std::lock_guard lk(g_mtx);
						if (!g_spots.contains(id)) {
							picks.push_back(a_ref->GetHandle());
						}
					}
				}
				return RE::BSContainer::ForEachResult::kContinue;
			});
			auto* dh = RE::TESDataHandler::GetSingleton();
			for (auto& h : picks) {
				const auto ref = h.get();
				if (!ref) {
					continue;
				}
				const auto id = ref->GetFormID();
				const int  slot = g_worldSlots[Mix(id + seed * 31u) % g_worldSlots.size()];
				RE::NEW_REFR_DATA d;
				d.location = ref->data.location;
				d.direction = ref->data.angle;
				d.object = g_items[slot];
				if (a_cell->IsInterior()) {
					d.interior = a_cell;
				} else {
					d.world = a_cell->worldSpace;
				}
				d.initializeScripts = false;
				ref->Disable();
				if (dh->CreateReferenceAtLocation(d)) {
					std::lock_guard lk(g_mtx);
					g_spots.insert(id);
					spdlog::info("A pack lies in place of {:08X}", id);
				}
			}
		}

		void LookAround()
		{
			auto* tes = RE::TES::GetSingleton();
			if (!tes || g_worldSlots.empty() || Settings::Get().lying <= 0 || !RE::PlayerCharacter::GetSingleton()) {
				return;
			}
			static std::unordered_set<std::uint32_t> now;
			now.clear();
			std::vector<RE::TESObjectCELL*> fresh;
			const auto                      see = [&](RE::TESObjectCELL* a_c) {
				if (a_c && a_c->IsAttached()) {
					now.insert(a_c->GetFormID());
					if (!g_cells.contains(a_c->GetFormID())) {
						fresh.push_back(a_c);
					}
				}
			};
			if (tes->interiorCell) {
				see(tes->interiorCell);
			} else if (tes->gridCells && tes->gridCells->gridCell) {
				const auto dim = (std::min)(static_cast<std::uint32_t>(tes->gridCells->dimension), 15u);
				for (std::uint32_t i = 0; i < dim * dim; ++i) {
					see(tes->gridCells->gridCell[i].cell);
				}
			}
			g_cells = now;
			for (auto* c : fresh) {
				LookThroughCell(c);
			}
		}

		// ---------------------------------------------------------------- the save
		constexpr std::uint32_t kSaveId = 'CDCL', kColRecord = 'COLL', kWorldRecord = 'WRLD';

		void F4SEAPI OnSave(const F4SE::SerializationInterface* a_s)
		{
			std::string                bytes;
			std::vector<std::uint32_t> spots;
			std::uint32_t              seed = 0;
			{
				std::lock_guard lk(g_mtx);
				bytes = g_col.Write();
				spots.assign(g_spots.begin(), g_spots.end());
				seed = g_seed;
			}
			bool ok = a_s->OpenRecord(kColRecord, 1) && a_s->WriteRecordData(bytes.data(), static_cast<std::uint32_t>(bytes.size()));
			ok = ok && a_s->OpenRecord(kWorldRecord, 1) && a_s->WriteRecordData(seed);
			if (ok && !spots.empty()) {
				ok = a_s->WriteRecordData(spots.data(), static_cast<std::uint32_t>(spots.size() * 4));
			}
			if (!ok) {
				spdlog::error("The collection couldn't be written to the save");
			}
		}

		void F4SEAPI OnRevert(const F4SE::SerializationInterface*)
		{
			g_inGame = false;
			std::lock_guard lk(g_mtx);
			g_col = {};
			g_spots.clear();
			g_seed = 0;
			g_opened.clear();
			g_packs.clear();
			++g_version;
		}

		void F4SEAPI OnLoad(const F4SE::SerializationInterface* a_s)
		{
			std::uint32_t type = 0, version = 0, length = 0;
			while (a_s->GetNextRecordInfo(type, version, length)) {
				if (type == kColRecord && version == 1) {
					std::string bytes(length, '\0');
					if (a_s->ReadRecordData(bytes.data(), length) != length) {
						bytes.clear();
					}
					std::lock_guard lk(g_mtx);
					if (!g_col.Read(bytes)) {
						spdlog::error("The collection in this save can't be read");
					} else {
						spdlog::info("Collection: {} different cards, {} packs opened", g_col.have.size(), g_col.opened);
					}
				} else if (type == kWorldRecord && version == 1 && length >= 4) {
					std::vector<std::uint32_t> v(length / 4);
					const auto                 got = a_s->ReadRecordData(v.data(), static_cast<std::uint32_t>(v.size() * 4)) / 4;
					std::lock_guard            lk(g_mtx);
					g_seed = v[0];
					for (std::uint32_t i = 1; i < got; ++i) {
						if (const auto id = a_s->ResolveFormID(v[i])) {  // the load order may have changed
							g_spots.insert(*id);
						}
					}
				}
			}
			++g_version;
		}

		// ---------------------------------------------------------------- Papyrus (papyrus/CardCollector.psc)
		constexpr auto kScript = "CardCollector"sv;

		bool PapOpenPack(std::monostate, RE::TESForm* a_pack)
		{
			const int slot = SlotOf(a_pack);
			if (slot < 0 || !g_ready) {
				return false;
			}
			OnMain([slot]() { Fenced(kOpen, "OpenPack", [&]() { return TakeAndOpen(slot); }); });
			return true;
		}
		void PapOpenCollection(std::monostate)
		{
			if (g_collectionAsked) {
				g_collectionAsked();
			}
		}
		std::int32_t PapCollected(std::monostate)
		{
			const auto   lib = Cards();
			std::int32_t n = 0;
			std::lock_guard lk(g_mtx);
			for (const auto& s : lib->sets) {
				n += g_col.Found(s);
			}
			return n;
		}
		std::int32_t PapTotal(std::monostate) { return static_cast<std::int32_t>(Cards()->Cards()); }
	}

	// ==================================================================== public
	bool InstallSave()
	{
		const auto* s = F4SE::GetSerializationInterface();
		if (!s) {
			return false;
		}
		s->SetUniqueID(kSaveId);
		s->SetSaveCallback(OnSave);
		s->SetLoadCallback(OnLoad);
		s->SetRevertCallback(OnRevert);
		return true;
	}

	void OnDataLoaded()
	{
		int items = 0;
		for (std::uint32_t i = 0; i < forms::kPacks; ++i) {
			g_items[i] = Own<RE::AlchemyItem>(forms::kFirstPack + i);
			items += g_items[i] ? 1 : 0;
		}
		g_perk = Own<RE::BGSPerk>(forms::kPerk);
		g_shop = Own<RE::TESLevItem>(forms::kShop);
		g_often = Own<RE::TESLevItem>(forms::kOften);
		g_seldom = Own<RE::TESLevItem>(forms::kSeldom);
		if (!items || !g_perk || !g_shop) {
			spdlog::error("CardCollector.esp isn't loaded: tick it in your mod manager. There are no packs without it");
		}
		g_slots.Load(kSlotsFile);
		Fenced(kSetup, "ReadCards", []() { ReadCards(); return true; });
		Fenced(kSetup, "Containers", []() { ApplyChances(); SetupContainers(); return true; });
		const bool heard = Fenced(kEquip, "RegisterEquip", []() {
			static EquipSink sink;
			auto*            src = RE::TESEquipEvent::GetEventSource();
			if (src) {
				src->RegisterSink(&sink);
			}
			return src != nullptr;
		});
		if (!heard) {
			spdlog::error("Couldn't listen for packs used in the Pip-Boy: open them from the collection instead");
		}
		g_settingsSeen = Settings::Version();
		g_ready = items > 0;
	}

	void OnGameLoaded()
	{
		OnMain([]() {
			{
				std::lock_guard lk(g_mtx);
				while (g_seed == 0) {
					g_seed = static_cast<std::uint32_t>(g_rng());
				}
			}
			g_cells.clear();
			g_perkGiven = false;
			g_inGame = true;
		});
	}

	void Tick()
	{
		if (!g_ready || !g_inGame) {
			return;
		}
		if (!g_perkGiven) {
			g_perkGiven = true;
			Fenced(kPerk, "Perk", []() {
				auto* pc = RE::PlayerCharacter::GetSingleton();
				if (pc && g_perk) {  // (nothing happens if they have it already)
					pc->AddPerk(g_perk, 0);
				}
				return true;
			});
		}
		if (const int v = Settings::Version(); v != g_settingsSeen) {
			g_settingsSeen = v;
			Fenced(kPrice, "Settings", []() { ApplyChances(); ApplyPrices(*Cards()); return true; });
		}
		Fenced(kCount, "CountPacks", []() { CountPacks(); return true; });
		Fenced(kWorld, "LookAround", []() { LookAround(); return true; });
	}

	std::shared_ptr<const Library> Cards()
	{
		std::lock_guard lk(g_mtx);
		return g_lib;
	}
	Collection Collected()
	{
		std::lock_guard lk(g_mtx);
		return g_col;
	}
	int Version() { return g_version; }

	int Packs(const CardSet& a_set)
	{
		std::lock_guard lk(g_mtx);
		const auto      it = g_packs.find(Lower(a_set.folder));
		return it == g_packs.end() ? 0 : it->second;
	}

	void LookAtPacks()
	{
		OnMain([]() { Fenced(kCount, "CountPacks", []() { CountPacks(); return true; }); });
	}

	fs::path SetFolder(const std::string& a_folder) { return kRoot / FromUtf8Path(a_folder); }

	void Refresh()
	{
		OnMain([]() { Fenced(kSetup, "ReadCards", []() { ReadCards(); return true; }); });
	}

	void OpenCarried(const std::string& a_folder)
	{
		OnMain([a_folder]() {
			const int slot = g_slots.Of(a_folder);
			Fenced(kOpen, "OpenCarried", [&]() { return TakeAndOpen(slot); });
		});
	}

	void Seen(const std::string& a_id)
	{
		std::lock_guard lk(g_mtx);
		if (g_col.unseen.erase(a_id)) {
			++g_version;
		}
	}

	std::optional<Opened> TakeOpened()
	{
		std::lock_guard lk(g_mtx);
		if (g_opened.empty()) {
			return std::nullopt;
		}
		auto o = std::move(g_opened.front());
		g_opened.pop_front();
		return o;
	}

	void ShopTalk(bool a_on)
	{
		OnMain([a_on]() {
			g_shopTalk = a_on;
			if (g_ready) {
				Fenced(kPrice, "Prices", []() { ApplyPrices(*Cards()); return true; });
			}
		});
	}

	void Notify(std::string a_text)
	{
		OnMain([a_text]() { RE::SendHUDMessage::ShowHUDMessage(a_text.c_str(), "", false, false); });
	}

	bool RegisterPapyrus(RE::BSScript::IVirtualMachine* a_vm)
	{
		a_vm->BindNativeMethod(kScript, "OpenPack"sv, PapOpenPack, true);
		a_vm->BindNativeMethod(kScript, "OpenCollection"sv, PapOpenCollection, true);
		a_vm->BindNativeMethod(kScript, "GetCollected"sv, PapCollected, true);
		a_vm->BindNativeMethod(kScript, "GetTotal"sv, PapTotal, true);
		return true;
	}

	void OnCollectionAsked(void (*a_fn)()) { g_collectionAsked = a_fn; }
}
