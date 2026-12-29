// The parts that don't need the game: sets on disk, packs, the save, pack slots.   sh tests/run.sh
#include "../src/Cards.h"

#include <cstdio>
#include <fstream>
#include <random>

using namespace wc;
static int g_bad = 0;
#define CHECK(x) \
	do { if (!(x)) { std::printf("FAILED line %d: %s\n", __LINE__, #x); ++g_bad; } } while (0)

static void Touch(const fs::path& a_p, const char* a_text = "x")
{
	fs::create_directories(a_p.parent_path());
	std::ofstream(a_p, std::ios::binary) << a_text;
}

int main()
{
	const fs::path root = fs::temp_directory_path() / "wc_test";
	fs::remove_all(root);

	// ---- names
	Rarity r;
	CHECK(ParseRarity("SSR", r) && r == Rarity::SSR);
	CHECK(ParseRarity("super secret rare", r) && r == Rarity::SSR);
	CHECK(ParseRarity("Secret", r) && r == Rarity::S);
	CHECK(ParseRarity("4 - Secret Rare", r) && r == Rarity::SR);
	CHECK(ParseRarity("Legendary Rare", r) && r == Rarity::LR);
	CHECK(!ParseRarity("Extras", r));

	// ---- a set
	Touch(root / "Swimsuits/C/Mingyin.jpg");
	Touch(root / "Swimsuits/C/Mingyin.mp4");
	Touch(root / "Swimsuits/Super Secret Rare/Only Video.mp4");
	Touch(root / "Swimsuits/UR - Loose One.png");
	Touch(root / "Swimsuits/Another [LR].webp");
	Touch(root / "Swimsuits/no rarity.png");
	Touch(root / "Swimsuits/Card Back.png");
	Touch(root / "Swimsuits/Pack.png");
	Touch(root / "Swimsuits/Extras/x.png");
	Touch(root / "Swimsuits/Set.ini", "\xEF\xBB\xBF[Set]\r\nName = Summer Set\r\nCover=mingyin\r\nColor=#102030\r\nCards=5\r\nPrice=250\r\nC=1\r\nShops=no\r\n");
	Touch(root / "Empty/readme.txt");
	Touch(root / fs::path(u8"日本/R/桜.png"));
	auto lib = Library::Scan(root);
	CHECK(lib.sets.size() == 2);
	const auto* s = lib.Find("SWIMSUITS");
	CHECK(s && s->name == "Summer Set" && s->cards.size() == 4 && s->perPack == 5 && s->price == 250 && s->color == 0x102030);
	CHECK(s && !s->shops && s->world && !s->packFront.empty() && !s->cardBack.empty() && s->packBack.empty());
	CHECK(s && s->cards[0].name == "Mingyin" && !s->cards[0].image.empty() && !s->cards[0].video.empty() && s->cover == 0);
	CHECK(s && s->cards[1].rarity == Rarity::SSR && s->cards[1].image.empty());
	CHECK(s && s->cards[2].name == "Loose One" && s->cards[2].rarity == Rarity::UR);
	CHECK(s && s->cards[3].name == "Another" && s->cards[3].rarity == Rarity::LR);
	CHECK(lib.problems.size() == 3);
	CHECK(Library::Scan(root / "nowhere").sets.empty());

	// ---- packs
	std::mt19937_64 g(7);
	const auto      rnd = [&] { return std::uniform_real_distribution<double>(0.0, 1.0)(g); };
	const Odds      odds{ 50, 26, 13, 6.5f, 3, 1.2f, 0.3f };
	{  // one card in the whole set: ten of it
		CardSet one;
		one.cards.push_back({ "a/c/x", "x", Rarity::C, {}, {} });
		const auto p = Roll(one, odds, Rarity::S, rnd);
		CHECK(p.size() == 10);
		CardSet lr;  // ...even of a rarity the odds don't give
		lr.cards.push_back({ "a/lr/x", "x", Rarity::LR, {}, {} });
		CHECK(Roll(lr, Odds{ 1 }, Rarity::S, rnd).size() == 10);
		CHECK(Roll(CardSet{}, odds, Rarity::S, rnd).empty());
	}
	{
		CardSet big;
		for (int k = 0; k < kRarities; ++k) {
			for (int i = 0; i < 20; ++i) {
				big.cards.push_back({ std::to_string(k) + "/" + std::to_string(i), "", static_cast<Rarity>(k), {}, {} });
			}
		}
		std::array<double, kRarities> seen{};
		const int                     packs = 40000;
		for (int n = 0; n < packs; ++n) {
			const auto    p = Roll(big, odds, Rarity::S, rnd);
			std::set<int> u(p.begin(), p.end());
			if (p.size() != 10 || u.size() != 10 || big.cards[p.back()].rarity < Rarity::S) {
				CHECK(!"ten different cards, the last S or better");
				break;
			}
			for (std::size_t i = 1; i < p.size(); ++i) {
				if (big.cards[p[i]].rarity < big.cards[p[i - 1]].rarity) { CHECK(!"rarest last"); }
			}
			for (const int c : p) { ++seen[static_cast<int>(big.cards[c].rarity)]; }
		}
		std::printf("a rarity's share of the cards, and packs with at least about one:\n");
		for (int k = 0; k < kRarities; ++k) { std::printf("  %-3s %6.2f%%   %.2f a pack\n", Code(static_cast<Rarity>(k)), seen[k] / packs * 10, seen[k] / packs); }
		CHECK(std::abs(seen[0] / packs - 9 * 0.50) < 0.05);
		CHECK(std::abs(seen[6] / packs - (9 * 0.003 + 0.3 / 24.0)) < 0.006);
	}

	// ---- the save
	Collection c;
	CHECK(c.Add(s->cards[0].id) && !c.Add(s->cards[0].id) && c.Add("gone/c/x"));
	c.opened = 3;
	CHECK(c.Found(*s) == 1 && c.Found(*s, Rarity::C) == 1 && c.Found(*s, Rarity::LR) == 0);
	const auto bytes = c.Write();
	Collection d;
	CHECK(d.Read(bytes) && d.have == c.have && d.unseen == c.unseen && d.opened == 3);
	for (std::size_t n = 0; n < bytes.size(); ++n) { Collection e; CHECK(!e.Read(std::string_view(bytes).substr(0, n))); }

	// ---- slots: a set keeps its own whatever comes and goes
	Slots sl;
	CHECK(sl.Assign(lib, 128) && !sl.Assign(lib, 128));
	const int was = sl.Of("Swimsuits");
	CHECK(sl.Save(root / "x/Slots.txt"));
	Touch(root / "Aaa first now/C/x.png");
	Slots again;
	again.Load(root / "x/Slots.txt");
	CHECK(again.folders == sl.folders);
	CHECK(again.Assign(Library::Scan(root), 128) && again.Of("swimsuits") == was && again.folders.size() == 3);
	Slots few;
	few.Assign(Library::Scan(root), 2);
	CHECK(few.folders.size() == 2);

	fs::remove_all(root);
	std::puts(g_bad ? "FAILED" : "all good");
	return g_bad != 0;
}
