// Card Collector - collectible card packs for Fallout 4
// Copyright (C) 2026 evodube
//
// This program is free software: you can redistribute it and/or modify it under the terms of the GNU General Public
// License as published by the Free Software Foundation, either version 3 of the License, or (at your option) any later
// version. It is distributed WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR
// A PARTICULAR PURPOSE. See LICENSE.txt. Additional permissions: the Modding Exception and the GPL-3.0 Linking
// Exception from CommonLibF4 apply (EXCEPTIONS.txt).

// Draws the mod's screens without the game: the real View.cpp and a small software renderer. tools/preview/make.py runs it.
//   preview <work folder> <script> <width> <height> <fps>      frames go to stdout as RGB
#include "../../src/Etch.h"
#include "../../src/View.h"

#include <imgui_internal.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iostream>
#include <sstream>

using namespace wc;

struct Image { int w = 0, h = 0; std::vector<unsigned char> px; };
static std::map<std::string, Image> g_img;
static Image* Load(const std::string& a_file)
{
	auto it = g_img.find(a_file);
	if (it == g_img.end()) {
		Image i;
		std::ifstream f(a_file, std::ios::binary);
		if (f) { f.read(reinterpret_cast<char*>(&i.w), 4); f.read(reinterpret_cast<char*>(&i.h), 4); i.px.resize(static_cast<std::size_t>(i.w) * i.h * 4); f.read(reinterpret_cast<char*>(i.px.data()), static_cast<std::streamsize>(i.px.size())); }
		it = g_img.emplace(a_file, std::move(i)).first;
	}
	return it->second.w ? &it->second : nullptr;
}

static void Tri(std::vector<float>& a_fb, int W, int H, const ImDrawVert& a, const ImDrawVert& b, const ImDrawVert& c, const Image& t, const ImVec4& clip, bool add)
{
	const float area = (b.pos.x - a.pos.x) * (c.pos.y - a.pos.y) - (b.pos.y - a.pos.y) * (c.pos.x - a.pos.x);
	if (std::fabs(area) < 1e-6f) return;
	const int x0 = std::max({ 0, int(clip.x), int(std::floor(std::min({ a.pos.x, b.pos.x, c.pos.x }) - .5f)) }), x1 = std::min({ W, int(clip.z), int(std::ceil(std::max({ a.pos.x, b.pos.x, c.pos.x }) + .5f)) });
	const int y0 = std::max({ 0, int(clip.y), int(std::floor(std::min({ a.pos.y, b.pos.y, c.pos.y }) - .5f)) }), y1 = std::min({ H, int(clip.w), int(std::ceil(std::max({ a.pos.y, b.pos.y, c.pos.y }) + .5f)) });
	const float inv = 1 / area;
	auto col = [](ImU32 k, int s) { return float((k >> s) & 255) / 255.f; };
	const float ca[4] = { col(a.col, 0), col(a.col, 8), col(a.col, 16), col(a.col, 24) }, cb[4] = { col(b.col, 0), col(b.col, 8), col(b.col, 16), col(b.col, 24) }, cc[4] = { col(c.col, 0), col(c.col, 8), col(c.col, 16), col(c.col, 24) };
	auto top = [&](const ImVec2& p, const ImVec2& q) { const float s = area > 0 ? 1.f : -1.f; const float dx = (q.x - p.x) * s, dy = (q.y - p.y) * s; return dy < 0 || (dy == 0 && dx > 0); };
	const bool ta = top(b.pos, c.pos), tb = top(c.pos, a.pos), tc = top(a.pos, b.pos);
	for (int y = y0; y < y1; ++y) for (int x = x0; x < x1; ++x) {
		const float px = x + .5f, py = y + .5f;
		const float wa = ((b.pos.x - px) * (c.pos.y - py) - (b.pos.y - py) * (c.pos.x - px)) * inv, wb = ((c.pos.x - px) * (a.pos.y - py) - (c.pos.y - py) * (a.pos.x - px)) * inv, wc_ = 1 - wa - wb;
		if (wa < 0 || wb < 0 || wc_ < 0 || (wa == 0 && !ta) || (wb == 0 && !tb) || (wc_ == 0 && !tc)) continue;
		float u = (wa * a.uv.x + wb * b.uv.x + wc_ * c.uv.x) * t.w - .5f, v = (wa * a.uv.y + wb * b.uv.y + wc_ * c.uv.y) * t.h - .5f;
		u = std::clamp(u, 0.f, t.w - 1.f); v = std::clamp(v, 0.f, t.h - 1.f);
		const int iu = int(u), iv = int(v), ju = std::min(iu + 1, t.w - 1), jv = std::min(iv + 1, t.h - 1); const float fu = u - iu, fv = v - iv;
		float o[4];
		for (int k = 0; k < 4; ++k) {
			auto at = [&](int X, int Y) { return float(t.px[(size_t(Y) * t.w + X) * 4 + k]); };
			o[k] = ((at(iu, iv) * (1 - fu) + at(ju, iv) * fu) * (1 - fv) + (at(iu, jv) * (1 - fu) + at(ju, jv) * fu) * fv) / 255.f * (wa * ca[k] + wb * cb[k] + wc_ * cc[k]);
		}
		float* d = &a_fb[(size_t(y) * W + x) * 3];
		for (int k = 0; k < 3; ++k) d[k] = std::min(1.f, d[k] * (add ? 1 : 1 - o[3]) + o[k] * o[3]);
	}
}

static void Lit(const ImDrawList*, const ImDrawCmd*) {}

struct Demo final : Host
{
	void AddLight(ImDrawList* a_dl, bool a_on) override { a_dl->AddCallback(a_on ? &Lit : ImDrawCallback_ResetRenderState, nullptr); }
	std::string dir; double now = 0; const Library* lib = nullptr; Collection* col = nullptr; View* view = nullptr; Look* look = nullptr; Image font;
	std::map<std::string, std::string> lines; std::map<std::string, int> packs; std::vector<std::string> sounds; std::map<std::string, double> started; std::vector<int> script; int opened = 0;
	bool open = false; std::string openSet;
	static std::string Key(const fs::path& p) { std::string s; for (char c : Utf8(p.lexically_normal())) s += isalnum(static_cast<unsigned char>(c)) ? c : '_'; return s; }
	Pic Of(Image* i) { return i ? Pic{ static_cast<ImTextureID>(i), i->w, i->h } : Pic{}; }
	Pic Picture(const Card& c, int) override { return Of(Load(dir + "/img/" + Key(c.image.empty() ? c.video : c.image))); }
	Pic Etched(const Card& c, int a_height) override
	{
		const bool small = a_height < 400;  // as Pictures.cpp has it: made for the size it's shown at
		auto& e = g_img[(small ? "etched small " : "etched ") + c.id];
		if (!e.w) if (const auto* i = Load(dir + "/img/" + Key(c.image.empty() ? c.video : c.image))) {
			Image s = *i;
			if (small) {
				const int k = 4; s.w = i->w / k; s.h = i->h / k;
				for (int y = 0; y < s.h; ++y) for (int x = 0; x < s.w; ++x) for (int q = 0; q < 4; ++q) s.px[(size_t(y) * s.w + x) * 4 + q] = i->px[(size_t(y * k + k / 2) * i->w + x * k + k / 2) * 4 + q];
			}
			Etch(s.px.data(), s.w, s.h, e.px); e.w = s.w * kEtchParts; e.h = s.h;
		}
		return Of(&e);
	}
	Pic File(const fs::path& p, int) override { return Of(Load(dir + "/img/" + Key(p))); }
	Pic Art(wc::Art a) override { return Of(Load(dir + "/img/" + (a == wc::Art::CardBack ? "CardBack" : a == wc::Art::Foil ? "Foil" : a == wc::Art::Emblem ? "Emblem" : "FoilBack"))); }
	Pic Video(const Card& c, bool) override { if (!started.contains(c.id)) started[c.id] = now; char b[32]; std::snprintf(b, sizeof b, "/%03d", int((now - started[c.id]) * 12) % 72 + 1); return Of(Load(dir + "/vid/" + Key(c.video) + b)); }
	void Play(Sfx s, float v, float p) override { char b[64]; std::snprintf(b, sizeof b, "%.3f %d %.2f %.2f", now, int(s), v, p); sounds.push_back(b); }
	int Packs(const CardSet& s) override { return packs[s.folder]; }
	void OpenAnother(const CardSet& s) override { open = true; openSet = s.folder; }
	void ToggleVideoSound() override { look->videoSound = !look->videoSound; }
	void Seen(const std::string& id) override { col->unseen.erase(id); }
	std::string T(std::string_view k) override { auto i = lines.find(std::string(k)); return i == lines.end() ? "??" + std::string(k) : i->second; }
	std::string F(std::string_view k, std::initializer_list<std::pair<std::string_view, std::string>> a) override { auto t = T(k); for (auto& [n, v] : a) { auto p = t.find("{" + std::string(n) + "}"); if (p != std::string::npos) t.replace(p, n.size() + 2, v); } return t; }
	void NoteText(std::string_view) override {}
	void DoOpen(const Rates& odds, std::mt19937& g)
	{
		const auto* s = lib->Find(openSet); if (!s) return;
		--packs[openSet];
		auto pull = Roll(*s, odds, [&] { return std::uniform_real_distribution<double>(0, 1)(g); });
		if (!script.empty()) { pull = script; std::ranges::stable_sort(pull, [&](int a, int b) { return s->cards[a].rarity < s->cards[b].rarity; }); script.clear(); }
		std::vector<char> n; std::vector<std::uint32_t> c;
		for (int i : pull) { n.push_back(col->Add(s->cards[i].id)); c.push_back(col->Has(s->cards[i].id)); }
		++col->opened; view->Open(*s, pull, n, c);
	}
};

int main(int argc, char** argv)
{
	if (argc < 6) return 2;
	const std::string dir = argv[1]; const int W = atoi(argv[3]), H = atoi(argv[4]), fps = atoi(argv[5]);
	std::map<std::string, std::string> lines = {
#define LINE(k, t) { k, t },
#include "../../src/Strings.inc"
#undef LINE
	};
	ImGui::CreateContext(); auto& io = ImGui::GetIO(); io.IniFilename = nullptr; io.DisplaySize = ImVec2(float(W), float(H)); io.BackendFlags |= ImGuiBackendFlags_RendererHasVtxOffset;
	static const ImWchar ranges[] = { 0x20, 0x24F, 0x2000, 0x206F, 0 };
	const float u = H / 1080.f; const std::string f = dir + "/fonts/BarlowCondensed-";
	Fonts fonts; fonts.big = io.Fonts->AddFontFromFileTTF((f + "SemiBold.ttf").c_str(), 60 * u, nullptr, ranges); fonts.bold = io.Fonts->AddFontFromFileTTF((f + "SemiBold.ttf").c_str(), 26 * u, nullptr, ranges); fonts.medium = io.Fonts->AddFontFromFileTTF((f + "Medium.ttf").c_str(), 26 * u, nullptr, ranges);
	Image atlas; unsigned char* px; io.Fonts->GetTexDataAsRGBA32(&px, &atlas.w, &atlas.h); atlas.px.assign(px, px + size_t(atlas.w) * atlas.h * 4); io.Fonts->SetTexID(&atlas);

	const auto lib = Library::Scan(dir + "/CardCollector"); Collection col; View view; Look look; Demo host;
	for (auto& p : lib.problems) std::cerr << "skipped: " << p << "\n";
	host.dir = dir; host.lib = &lib; host.col = &col; host.view = &view; host.look = &look; host.lines = lines;
	const Rates odds; std::mt19937 g(3); In in; in.mouse = ImVec2(W * .5f, H * .5f); ImVec2 to = in.mouse;
	Image* bg = Load(dir + "/img/bg");
	std::ifstream sf(argv[2]); std::string line; std::vector<float> fb(size_t(W) * H * 3); std::vector<unsigned char> out(fb.size()); int frames = 0; std::map<int, double> steps;
	auto run = [&](double secs, bool write) {
		for (int n = int(std::lround(secs * fps)); n > 0; --n, ++frames) {
			host.now = double(frames) / fps; in.mouse += (to - in.mouse) * .22f;
			if (host.open) { host.open = false; host.DoOpen(odds, g); }
			ImGui::NewFrame(); auto* dl = ImGui::GetForegroundDrawList(); view.Draw(dl, io.DisplaySize, 1.f / fps, in, host, fonts, look, lib, col); ImGui::Render();
			in.pressed = false; in.wheel = 0; in.acts.clear(); in.rightPressed = false;
			if (!write) continue;
			for (int y = 0; y < H; ++y) for (int x = 0; x < W; ++x) for (int k = 0; k < 3; ++k) fb[(size_t(y) * W + x) * 3 + k] = bg ? bg->px[(size_t(y * bg->h / H) * bg->w + x * bg->w / W) * 4 + k] / 255.f : .25f;
			bool add = false;
			for (auto* l : ImGui::GetDrawData()->CmdLists) for (auto& c : l->CmdBuffer) if (c.UserCallback) add = c.UserCallback == &Lit; else for (unsigned i = 0; i + 2 < c.ElemCount + 1; i += 3) {
				const auto* ix = l->IdxBuffer.Data + c.IdxOffset + i; const auto* v = l->VtxBuffer.Data + c.VtxOffset;
				Tri(fb, W, H, v[ix[0]], v[ix[1]], v[ix[2]], *static_cast<Image*>(c.GetTexID()), c.ClipRect, add);
			}
			for (size_t i = 0; i < fb.size(); ++i) out[i] = static_cast<unsigned char>(std::clamp(fb[i], 0.f, 1.f) * 255 + .5f);
			std::fwrite(out.data(), 1, out.size(), stdout);
		}
	};
	while (std::getline(sf, line)) {
		std::istringstream s(line); std::string c; s >> c;
		if (c == "own") { std::string id; int n; s >> n; std::getline(s, id); id.erase(0, 1); col.have[id] = n; }
		else if (c == "ownall") { double part; s >> part; for (auto& st : lib.sets) for (auto& k : st.cards) if (std::uniform_real_distribution<double>(0, 1)(g) < part / (1 + int(k.rarity) * .35)) col.have[k.id] = 1 + g() % 5; }
		else if (c == "packs") { int n; std::string f_; s >> n; std::getline(s, f_); host.packs[f_.substr(1)] = n; }
		else if (c == "pull") { int i; while (s >> i) host.script.push_back(i); }
		else if (c == "open") { std::string f_; std::getline(s, f_); host.openSet = f_.substr(1); host.DoOpen(odds, g); }
		else if (c == "collection") { view.ShowCollection(); }
		else if (c == "mouse") { float x, y; s >> x >> y; to = ImVec2(x * W, y * H); }
		else if (c == "click") { in.mouse = to; in.pressed = true; }
		else if (c == "wheel") { s >> in.wheel; }
		else if (c == "act") { int a; s >> a; in.acts.push_back(static_cast<Act>(a)); }
		else if (c == "look") { std::string k; float v; s >> k >> v; if (k == "accent") look.accent = int(v); if (k == "text") look.textPct = v; if (k == "hide") look.hideNames = v != 0; }
		else if (c == "run") { double t; s >> t; run(t, true); }
		else if (c == "skip") { double t; s >> t; run(t, false); }
		else if (c == "shot") { run(1.0 / fps, true); }
		else if (c == "time") { std::cerr << "at " << double(frames) / fps << " step " << view.Step() << " turned " << view.Turned() << " screen " << int(view.Now()) << "\n"; }
	}
	std::ofstream so(dir + "/sounds.txt"); for (auto& x : host.sounds) so << x << "\n";
}
