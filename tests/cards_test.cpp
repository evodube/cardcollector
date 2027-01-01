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
	Touch(root / "Swimsuits/Set.ini", "\xEF\xBB\xBF[Set]\r\nName = Summer Set\r\nColor=#102030\r\nCards=5\r\nPrice=250\r\nSSR=30\r\nShops=no\r\n");
	Touch(root / "Empty/readme.txt");
	Touch(root / fs::path(u8"日本/R/桜.png"));
	auto lib = Library::Scan(root);
	CHECK(lib.sets.size() == 2);
	const auto* s = lib.Find("SWIMSUITS");
	CHECK(s && s->name == "Summer Set" && s->cards.size() == 4 && s->perPack == 5 && s->price == 250 && s->color == 0x102030);
	CHECK(s && s->odds[4] == 30 && s->odds[0] < 0);
	CHECK(s && !s->shops && s->world && !s->packFront.empty() && !s->cardBack.empty() && s->packBack.empty());
	CHECK(s && s->cards[0].name == "Mingyin" && !s->cards[0].image.empty() && !s->cards[0].video.empty());
	CHECK(s && s->cards[1].rarity == Rarity::SSR && s->cards[1].image.empty());
	CHECK(s && s->cards[2].name == "Loose One" && s->cards[2].rarity == Rarity::UR);
	CHECK(s && s->cards[3].name == "Another" && s->cards[3].rarity == Rarity::LR);
	CHECK(lib.problems.size() == 3);
	CHECK(Library::Scan(root / "nowhere").sets.empty());

	// ---- packs
	std::mt19937_64 g(7);
	const auto      rnd = [&] { return std::uniform_real_distribution<double>(0.0, 1.0)(g); };
	const Rates     rates;
	{  // one card in the whole set: ten of it, whatever its rarity
		for (const auto r1 : { Rarity::C, Rarity::S, Rarity::LR }) {
			CardSet one;
			one.cards.push_back({ "a/c/x", "x", r1, {}, {} });
			CHECK(Roll(one, rates, rnd).size() == 10);
		}
		CHECK(Roll(CardSet{}, rates, rnd).empty());
	}
	{
		CardSet big;
		for (int k = 0; k < kRarities; ++k) {
			for (int i = 0; i < 20; ++i) {
				big.cards.push_back({ std::to_string(k) + "/" + std::to_string(i), "", static_cast<Rarity>(k), {}, {} });
			}
		}
		const auto measure = [&](const CardSet& a_set, bool a_print) {
			std::array<double, kRarities> with{}, cards{};
			const int                     packs = 60000;
			for (int n = 0; n < packs; ++n) {
				const auto    p = Roll(a_set, rates, rnd);
				std::set<int> u(p.begin(), p.end());
				if (static_cast<int>(p.size()) != a_set.perPack || u.size() != p.size()) {
					CHECK(!"as many cards as it says, all different");
					break;
				}
				std::array<int, kRarities> in{};
				for (std::size_t i = 0; i < p.size(); ++i) {
					++in[static_cast<int>(a_set.cards[p[i]].rarity)];
					if (i && a_set.cards[p[i]].rarity < a_set.cards[p[i - 1]].rarity) { CHECK(!"rarest last"); }
				}
				for (int k = 0; k < kRarities; ++k) {
					with[k] += in[k] > 0;
					cards[k] += in[k];
					if (k >= 3 && in[k] > 1) { CHECK(!"never two of SR and up"); }
				}
			}
			for (int k = 0; k < kRarities; ++k) {
				with[k] *= 100.0 / packs;
				if (a_print) { std::printf("  %-3s in %6.2f%% of packs, %.2f a pack\n", Code(static_cast<Rarity>(k)), with[k], cards[k] / packs); }
			}
			return with;
		};
		const auto w = measure(big, true);
		for (int k = 0; k < kRarities; ++k) { CHECK(std::abs(w[k] - rates.chance[k]) < 0.7); }
		big.odds[6] = 40;  // a set's own, for one rarity: the others stay
		big.perPack = 5;
		const auto v = measure(big, false);
		CHECK(std::abs(v[6] - 40) < 0.8 && std::abs(v[5] - 5) < 0.5);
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

	// ---- a set's name and color, from the settings page
	{
		const auto d = root / "Renamed";
		Touch(d / "C/x.png");
		const auto text = [&]() { std::ifstream f(d / "Set.ini", std::ios::binary); return std::string(std::istreambuf_iterator<char>(f), {}); };
		const auto look = [&]() { const auto l = Library::Scan(root); return *l.Find("renamed"); };
		CHECK(!look().ownColor && look().name == "Renamed");
		CHECK(WriteSet(d, " Nuka Girls\n", 0x00FF7F) && look().name == "Nuka Girls" && look().ownColor && look().color == 0x00FF7F);
		std::ofstream(d / "Set.ini", std::ios::binary) << "; my set\n;Name=Old\ncolor = 123456\nPrice=50\n";
		CHECK(WriteSet(d, "New", 0xABCDEF) && text() == "; my set\nName=New\nColor=ABCDEF\nPrice=50\n" && look().price == 50);
		CHECK(WriteSet(d, "", 0) && look().name == "Renamed" && look().ownColor && look().color == 0);
		fs::remove_all(d);
	}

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
