// Card Collector - the packs' textures, painted without the game:
//   wrapper_test <folder with Foil.raw...> <font> <out.dds> <RRGGBB> <name> [front.raw]
#include "../src/Wrapper.h"

#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>

int main(int argc, char** argv)
{
	if (argc < 6) {
		return 2;
	}
	const auto load = [](const std::string& a_f) {
		wc::Pixels        p;
		std::ifstream     f(a_f, std::ios::binary);
		f.read(reinterpret_cast<char*>(&p.w), 4).read(reinterpret_cast<char*>(&p.h), 4);
		p.rgba.assign(std::istreambuf_iterator<char>(f), {});
		return p;
	};
	const std::string dir = argv[1];
	const auto        foil = load(dir + "/Foil.raw"), back = load(dir + "/FoilBack.raw"), emblem = load(dir + "/Emblem.raw"), wear = load(dir + "/Wear.raw");
	const auto        own = argc > 6 ? load(argv[6]) : wc::Pixels{};
	wc::Wrapper       w{ argv[5], "10 CARDS", static_cast<std::uint32_t>(std::strtoul(argv[4], nullptr, 16)), &foil, &back, &emblem, &wear, argc > 6 ? &own : nullptr, nullptr, { argv[2], "/usr/share/fonts/opentype/noto/NotoSansCJK-Bold.ttc" } };
	const auto        out = wc::PaintWrapper(w, 0x123456789ABCDEF0);
	std::size_t       want = 128;
	for (int s = 1024; s; s /= 2) {
		const std::size_t b = s < 4 ? 1 : s / 4;
		want += b * b * 8;
	}
	if (out.size() != want || wc::WrapperMark(out.data(), out.size()) != 0x123456789ABCDEF0 || wc::WrapperMark(out.data(), 20) != 0) {
		std::puts("FAILED");
		return 1;
	}
	std::ofstream(argv[3], std::ios::binary).write(reinterpret_cast<const char*>(out.data()), static_cast<std::streamsize>(out.size()));
	return 0;
}
