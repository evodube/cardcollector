// Card Collector - collectible card packs for Fallout 4
// Copyright (C) 2026 evodube
//
// This program is free software: you can redistribute it and/or modify it under the terms of the GNU General Public
// License as published by the Free Software Foundation, either version 3 of the License, or (at your option) any later
// version. It is distributed WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR
// A PARTICULAR PURPOSE. See LICENSE.txt. Additional permissions: the Modding Exception and the GPL-3.0 Linking
// Exception from CommonLibF4 apply (EXCEPTIONS.txt).

#include "Video.h"

#include "Media.h"
#include "Pictures.h"

namespace wc::video
{
	namespace
	{
		// Opening a video takes a moment, and so does stopping one: both on a thread of their own
		struct Opening
		{
			std::mutex                       mtx;
			std::unique_ptr<fv::MediaSource> source;  // set when it's open
			bool                             done = false;
			bool                             dropped = false;  // nobody's waiting for it any more
		};

		struct Playing
		{
			std::wstring                     file;
			std::shared_ptr<Opening>         opening;
			std::unique_ptr<fv::MediaSource> source;
			ComPtr<ID3D11Texture2D>          tex;
			ComPtr<ID3D11ShaderResourceView> srv;
			int                              w = 0, h = 0;
			bool                             asked = false;
			float                            volume = -1;
			std::vector<std::wstring>        broken;  // can't be played: not tried again
		};
		Playing g_now;

		void StopLater(std::unique_ptr<fv::MediaSource> a_source)
		{
			if (a_source) {
				a_source->SetVolume(0);
				std::thread([s = std::move(a_source)]() mutable { s->Stop(); s.reset(); }).detach();
			}
		}

		void Drop()
		{
			if (g_now.opening) {
				std::unique_ptr<fv::MediaSource> s;
				{
					std::lock_guard lk(g_now.opening->mtx);
					g_now.opening->dropped = true;
					s = std::move(g_now.opening->source);
				}
				StopLater(std::move(s));
				g_now.opening.reset();
			}
			StopLater(std::move(g_now.source));
			g_now.file.clear();
			g_now.tex.Reset();
			g_now.srv.Reset();
			g_now.w = g_now.h = 0;
			g_now.volume = -1;
		}

		bool Show(ID3D11Device* a_dev, ID3D11DeviceContext* a_ctx, const fv::VideoFrame& a_f)
		{
			if (!a_f.width || !a_f.height || a_f.pixels.size() < static_cast<std::size_t>(a_f.width) * a_f.height * 4) {
				return false;
			}
			const int w = static_cast<int>(a_f.width), h = static_cast<int>(a_f.height);
			if (!g_now.tex || g_now.w != w || g_now.h != h) {
				g_now.tex.Reset();
				g_now.srv.Reset();
				D3D11_TEXTURE2D_DESC d{};
				d.Width = a_f.width;
				d.Height = a_f.height;
				d.MipLevels = d.ArraySize = 1;
				d.Format = DXGI_FORMAT_B8G8R8X8_UNORM;
				d.SampleDesc.Count = 1;
				d.Usage = D3D11_USAGE_DYNAMIC;
				d.BindFlags = D3D11_BIND_SHADER_RESOURCE;
				d.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
				if (FAILED(a_dev->CreateTexture2D(&d, nullptr, &g_now.tex)) || FAILED(a_dev->CreateShaderResourceView(g_now.tex.Get(), nullptr, &g_now.srv))) {
					g_now.tex.Reset();
					return false;
				}
				g_now.w = w;
				g_now.h = h;
			}
			D3D11_MAPPED_SUBRESOURCE m{};
			if (FAILED(a_ctx->Map(g_now.tex.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &m))) {
				return false;
			}
			for (int y = 0; y < h; ++y) {
				std::memcpy(static_cast<std::uint8_t*>(m.pData) + static_cast<std::size_t>(y) * m.RowPitch, a_f.pixels.data() + static_cast<std::size_t>(y) * w * 4, static_cast<std::size_t>(w) * 4);
			}
			a_ctx->Unmap(g_now.tex.Get(), 0);
			return true;
		}
	}

	void Init(ID3D11Device* a_device) { fv::MediaSource::SetGameDevice(a_device); }

	Pic Get(ID3D11Device* a_dev, ID3D11DeviceContext* a_ctx, const fs::path& a_file, int a_height, float a_volume)
	{
		const auto file = a_file.wstring();
		if (std::ranges::find(g_now.broken, file) != g_now.broken.end()) {
			return {};
		}
		if (g_now.file != file) {
			Drop();
			g_now.file = file;
			g_now.opening = std::make_shared<Opening>();
			std::thread([o = g_now.opening, file, tall = pictures::Level(a_height)]() {
				auto s = std::make_unique<fv::MediaSource>();
				if (!s->Open(file, true, static_cast<std::uint32_t>(tall))) {
					s.reset();
				}
				std::lock_guard lk(o->mtx);
				if (!o->dropped) {
					o->source = std::move(s);
				}
				o->done = true;
			}).detach();
		}
		g_now.asked = true;
		if (g_now.opening) {
			bool done = false;
			{
				std::lock_guard lk(g_now.opening->mtx);
				done = g_now.opening->done;
				g_now.source = std::move(g_now.opening->source);
			}
			if (!done) {
				return g_now.srv ? Pic{ g_now.srv.Get(), g_now.w, g_now.h } : Pic{};  // going round again: its last picture stays up
			}
			g_now.opening.reset();
			if (!g_now.source) {
				spdlog::warn("Can't play {}: the still picture is shown instead", Utf8(a_file));
				g_now.broken.push_back(file);
				return {};
			}
			g_now.source->SetVolume(a_volume);
			g_now.volume = a_volume;
			g_now.source->Start();  // (nothing if it's going already)
		}
		if (g_now.volume != a_volume) {
			g_now.volume = a_volume;
			g_now.source->SetVolume(a_volume);
		}
		fv::VideoFrame f;
		if (g_now.source->AcquireFrame(g_now.source->Clock(), f)) {
			Show(a_dev, a_ctx, f);
			g_now.source->RecycleFrame(std::move(f));
		}
		if (g_now.source->Finished()) {
			// round again. Going back to the start waits for the decoder: not something to do in the middle of a frame
			g_now.opening = std::make_shared<Opening>();
			std::thread([o = g_now.opening, s = std::move(g_now.source)]() mutable {
				s->Restart();
				std::lock_guard lk(o->mtx);
				if (!o->dropped) {
					o->source = std::move(s);
				}
				o->done = true;
			}).detach();
		}
		return g_now.srv ? Pic{ g_now.srv.Get(), g_now.w, g_now.h } : Pic{};
	}

	void Frame()
	{
		if (!g_now.asked && !g_now.file.empty()) {
			Drop();
		}
		g_now.asked = false;
	}
}
