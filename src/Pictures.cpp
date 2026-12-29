// Card Collector - collectible card packs for Fallout 4
// Copyright (C) 2026 evodube
//
// This program is free software: you can redistribute it and/or modify it under the terms of the GNU General Public
// License as published by the Free Software Foundation, either version 3 of the License, or (at your option) any later
// version. It is distributed WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR
// A PARTICULAR PURPOSE. See LICENSE.txt. Additional permissions: the Modding Exception and the GPL-3.0 Linking
// Exception from CommonLibF4 apply (EXCEPTIONS.txt).

#include "Pictures.h"

#include "Decode.h"
#include "Etch.h"
#include "Media.h"

namespace wc::pictures
{
	namespace
	{
		constexpr int         kLevels[] = { 128, 192, 288, 432, 640, 960, 1440, 2160 };
		constexpr int         kThreads = 2;
		constexpr std::size_t kKeepBytes = 256u << 20;  // textures kept a while after they were last drawn

		using Key = std::pair<std::wstring, int>;  // file, height. An engraving's: the file with kEtched before it
		constexpr wchar_t kEtched = L'|';           // (never in a file's name)

		struct Tex
		{
			ComPtr<ID3D11ShaderResourceView> srv;
			int                              w = 0, h = 0;
			std::uint64_t                    used = 0;  // the frame it was last asked for
			bool                             failed = false;
		};
		std::map<Key, Tex> g_tex;     // render thread
		std::uint64_t      g_frame = 1;

		struct Done
		{
			Key           key;
			Decode::Image image;
			bool          ok = false;
		};
		std::mutex              g_mtx;
		std::condition_variable g_cv;
		std::vector<Key>        g_want;  // most wanted first; replaced every frame
		std::set<Key>           g_busy;
		std::deque<Done>        g_done;
		std::vector<Key>        g_wantNext;  // render thread: this frame's

		bool VideoStill(const fs::path& a_file, int a_height, Decode::Image& a_out, std::string& a_error)
		{
			fv::MediaSource src;
			if (!src.Open(a_file.wstring(), false, static_cast<std::uint32_t>(a_height))) {
				a_error = "Windows can't play this video";
				return false;
			}
			src.Start();
			fv::VideoFrame f;
			bool           got = false;
			for (int i = 0; i < 300 && !got; ++i) {
				got = src.AcquireFrame(0x7FFFFFFFFFFFll, f);
				if (!got) {
					std::this_thread::sleep_for(10ms);
				}
			}
			src.Stop();
			if (!got || f.pixels.size() < static_cast<std::size_t>(f.width) * f.height * 4 || !f.width) {
				a_error = "no picture in the video";
				return false;
			}
			a_out.w = a_out.fullW = static_cast<int>(f.width);
			a_out.h = a_out.fullH = static_cast<int>(f.height);
			a_out.rgba.resize(static_cast<std::size_t>(f.width) * f.height * 4);
			for (std::size_t i = 0; i < a_out.rgba.size(); i += 4) {
				a_out.rgba[i] = f.pixels[i + 2];
				a_out.rgba[i + 1] = f.pixels[i + 1];
				a_out.rgba[i + 2] = f.pixels[i];
				a_out.rgba[i + 3] = 255;
			}
			return true;
		}

		void Work()
		{
			::SetThreadPriority(::GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
			Decode::ThreadInit();
			for (;;) {
				Key key;
				{
					std::unique_lock lk(g_mtx);
					const auto       next = [&]() { return std::ranges::find_if(g_want, [](const Key& k) { return !g_busy.contains(k); }); };
					g_cv.wait(lk, [&]() { return next() != g_want.end(); });
					const auto it = next();
					key = *it;
					g_want.erase(it);
					g_busy.insert(key);
				}
				Done d;
				d.key = key;
				std::string error;
				try {
					const bool     etched = key.first.starts_with(kEtched);
					const fs::path file(etched ? key.first.substr(1) : key.first);
					const auto     ext = Lower(Utf8(file.extension()));
					if (ext == ".mp4" || ext == ".m4v" || ext == ".mov" || ext == ".wmv") {
						d.ok = VideoStill(file, key.second, d.image, error);
					} else {
						std::ifstream                   f(file, std::ios::binary);
						const std::vector<std::uint8_t> bytes((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
						d.ok = !bytes.empty() && Decode::Pixels(bytes.data(), bytes.size(), 0, key.second, d.image, error);
					}
					if (d.ok && etched) {
						std::vector<std::uint8_t> out;
						Etch(d.image.rgba.data(), d.image.w, d.image.h, out);
						d.image.rgba = std::move(out);
						d.image.w *= kEtchParts;
					}
				} catch (const std::exception& e) {
					error = e.what();
					d.ok = false;
				}
				if (!d.ok) {
					spdlog::warn("Can't show {}: {}", Utf8(fs::path(key.first)), error.empty() ? "can't read the file" : error);
				}
				std::lock_guard lk(g_mtx);
				g_done.push_back(std::move(d));
				// (stays "busy" until the render thread has it, so it isn't read twice)
			}
		}
	}

	int Level(int a_height)
	{
		for (const int l : kLevels) {
			if (l >= a_height) {
				return l;
			}
		}
		return kLevels[std::size(kLevels) - 1];
	}

	void Start()
	{
		static bool done = false;
		if (!done) {
			done = true;
			for (int i = 0; i < kThreads; ++i) {
				std::thread(Work).detach();
			}
		}
	}

	Pic Get(const fs::path& a_file, int a_height, bool a_etched)
	{
		if (a_file.empty()) {
			return {};
		}
		const Key  key{ (a_etched ? std::wstring(1, kEtched) : std::wstring()) + a_file.wstring(), Level(a_height) };
		const auto it = g_tex.find(key);
		if (it != g_tex.end()) {
			it->second.used = g_frame;
			if (it->second.srv) {
				return { it->second.srv.Get(), it->second.w, it->second.h };
			}
			return {};  // can't be read
		}
		if (std::ranges::find(g_wantNext, key) == g_wantNext.end()) {
			g_wantNext.push_back(key);
		}
		// another size of it, for now: the biggest there is
		Pic best;
		for (auto n = g_tex.lower_bound({ key.first, 0 }); n != g_tex.end() && n->first.first == key.first; ++n) {
			if (n->second.srv) {
				n->second.used = g_frame;
				best = { n->second.srv.Get(), n->second.w, n->second.h };
			}
		}
		return best;
	}

	void Frame(ID3D11Device* a_device)
	{
		{
			// last frame's wishes, in the order they were drawn
			std::lock_guard lk(g_mtx);
			g_want.swap(g_wantNext);
			if (!g_want.empty()) {
				g_cv.notify_all();
			}
		}
		g_wantNext.clear();
		++g_frame;
		for (int n = 0; n < 4; ++n) {  // a few textures a frame, so a page full of cards never stutters
			Done d;
			{
				std::lock_guard lk(g_mtx);
				if (g_done.empty()) {
					break;
				}
				d = std::move(g_done.front());
				g_done.pop_front();
				g_busy.erase(d.key);
				std::erase(g_want, d.key);
			}
			Tex t;
			t.used = g_frame;
			t.failed = !d.ok;
			if (d.ok && d.image.w > 0 && d.image.h > 0 && !d.image.rgba.empty()) {
				D3D11_TEXTURE2D_DESC desc{};
				desc.Width = static_cast<UINT>(d.image.w);
				desc.Height = static_cast<UINT>(d.image.h);
				desc.MipLevels = desc.ArraySize = 1;
				desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
				desc.SampleDesc.Count = 1;
				desc.Usage = D3D11_USAGE_IMMUTABLE;
				desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
				const D3D11_SUBRESOURCE_DATA sd{ d.image.rgba.data(), desc.Width * 4, 0 };
				ComPtr<ID3D11Texture2D>      tex;
				if (SUCCEEDED(a_device->CreateTexture2D(&desc, &sd, &tex)) && SUCCEEDED(a_device->CreateShaderResourceView(tex.Get(), nullptr, &t.srv))) {
					t.w = d.image.w;
					t.h = d.image.h;
				}
			}
			g_tex[d.key] = std::move(t);
		}
		// what hasn't been drawn for a while goes once there's a lot of it, the longest unused first
		std::size_t bytes = 0;
		for (const auto& [k, t] : g_tex) {
			bytes += static_cast<std::size_t>(t.w) * t.h * 4;
		}
		while (bytes > kKeepBytes) {
			auto old = g_tex.end();
			for (auto it = g_tex.begin(); it != g_tex.end(); ++it) {
				if (it->second.srv && it->second.used + 30 < g_frame && (old == g_tex.end() || it->second.used < old->second.used)) {
					old = it;
				}
			}
			if (old == g_tex.end()) {
				break;
			}
			bytes -= static_cast<std::size_t>(old->second.w) * old->second.h * 4;
			g_tex.erase(old);
		}
	}

	void Clear()
	{
		g_tex.clear();
		g_wantNext.clear();
		std::lock_guard lk(g_mtx);
		g_want.clear();
		for (const auto& d : g_done) {
			g_busy.erase(d.key);
		}
		g_done.clear();
	}
}
