// Card Collector - paints packs the way the plugin does while the game starts, on Windows: its picture decoders, its fonts,
// several threads, and no ImGui context.   PaintTest <folder> (writes paint0.dds...)
#include "../src/Decode.h"
#include "../src/Wrapper.h"

#include <atomic>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <thread>
#include <vector>

#include <imgui.h>

int main(int argc, char** argv)
{
	const std::filesystem::path out = argc > 1 ? argv[1] : ".";
	const auto                  load = [](const char* a_name) {
		std::ifstream                   f(std::string("dist/Data/F4SE/Plugins/CardCollector/Art/") + a_name + ".png", std::ios::binary);
		const std::vector<std::uint8_t> b((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
		Decode::Image                   img;
		std::string                     error;
		if (b.empty() || !Decode::Pixels(b.data(), b.size(), 1024, 1024, img, error)) {
			std::printf("%s: %s\n", a_name, error.c_str());
		}
		return wc::Pixels{ img.w, img.h, std::move(img.rgba) };
	};
	Decode::ThreadInit();
	const auto foil = load("Foil"), back = load("FoilBack"), emblem = load("Emblem"), wear = load("Wear");
	struct Want
	{
		const char*   name;
		std::uint32_t color;
	};
	static const Want wants[] = { { "Series 1", 0x3E8FD0 }, { "Winter Wonderland Festival 2077", 0xF4F4F4 }, { "\xE5\xA4\x8F\xE3\x81\xAE\xE6\xB0\xB4\xE7\x9D\x80", 0xC2477F }, { "", 0 } };
	std::atomic<int>  good{ 0 };
	{
		std::vector<std::jthread> threads;
		for (int i = 0; i < 4; ++i) {
			threads.emplace_back([&, i]() {
				Decode::ThreadInit();
				wc::Wrapper w;
				w.name = wc::Upper(wants[i].name);
				w.count = "10 CARDS";
				w.color = wants[i].color;
				w.foil = &foil;
				w.foilBack = &back;
				w.emblem = &emblem;
				w.wear = &wear;
				w.fonts = { "not there.ttf", "assets/fonts/BarlowCondensed-SemiBold.ttf", "C:\\Windows\\Fonts\\seguisb.ttf", "C:\\Windows\\Fonts\\msyhbd.ttc", "C:\\Windows\\Fonts\\msgothic.ttc" };
				const auto dds = wc::PaintWrapper(w, 7);
				if (wc::WrapperMark(dds.data(), dds.size()) == 7) {
					std::ofstream(out / ("paint" + std::to_string(i) + ".dds"), std::ios::binary).write(reinterpret_cast<const char*>(dds.data()), static_cast<std::streamsize>(dds.size()));
					++good;
				}
				Decode::ThreadShutdown();
			});
		}
	}
	std::printf("%d of 4 packs painted, ImGui context: %s\n", good.load(), ImGui::GetCurrentContext() ? "yes" : "none");
	return good == 4 ? 0 : 1;
}
