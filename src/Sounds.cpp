// Card Collector - collectible card packs for Fallout 4
// Copyright (C) 2026 evodube
//
// This program is free software: you can redistribute it and/or modify it under the terms of the GNU General Public
// License as published by the Free Software Foundation, either version 3 of the License, or (at your option) any later
// version. It is distributed WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR
// A PARTICULAR PURPOSE. See LICENSE.txt. Additional permissions: the Modding Exception and the GPL-3.0 Linking
// Exception from CommonLibF4 apply (EXCEPTIONS.txt).

#include "Sounds.h"

#include "Audio.h"

namespace wc::sounds
{
	namespace
	{
		constexpr const wchar_t* kFiles[static_cast<int>(Sfx::kCount)] = { L"Whoosh", L"Tear", L"Slide", L"Flip", L"Deal", L"Click", L"ShineS", L"ShineSR", L"ShineSSR", L"ShineUR", L"ShineLR" };

		struct Wav
		{
			WAVEFORMATEX              format{};
			std::vector<std::uint8_t> pcm;
		};
		std::vector<Wav>  g_wavs[static_cast<int>(Sfx::kCount)];  // written by Load's thread, read once g_ready is set
		std::atomic<bool> g_ready{ false };

		struct Voice
		{
			IXAudio2SourceVoice* voice = nullptr;
			WAVEFORMATEX         format{};
		};
		std::vector<Voice> g_voices;  // the render thread's

		bool Read(const std::filesystem::path& a_file, Wav& a_out)
		{
			std::ifstream f(a_file, std::ios::binary);
			std::string   d((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
			if (d.size() < 12 || d.compare(0, 4, "RIFF") != 0 || d.compare(8, 4, "WAVE") != 0) {
				return false;
			}
			for (std::size_t at = 12; at + 8 <= d.size();) {
				std::uint32_t n = 0;
				std::memcpy(&n, d.data() + at + 4, 4);
				const auto body = at + 8;
				const auto have = (std::min)(static_cast<std::size_t>(n), d.size() - body);
				if (d.compare(at, 4, "fmt ") == 0 && have >= 16) {
					std::memcpy(&a_out.format, d.data() + body, 16);
					a_out.format.cbSize = 0;
				} else if (d.compare(at, 4, "data") == 0) {
					a_out.pcm.assign(d.begin() + static_cast<std::ptrdiff_t>(body), d.begin() + static_cast<std::ptrdiff_t>(body + have));
				}
				at = body + have + (n & 1);
			}
			const auto& w = a_out.format;
			if (w.wFormatTag != WAVE_FORMAT_PCM || w.wBitsPerSample != 16 || w.nChannels < 1 || w.nChannels > 2 || w.nBlockAlign != w.nChannels * 2 || w.nSamplesPerSec < 8000 || w.nSamplesPerSec > 192000) {
				a_out.pcm.clear();
			}
			a_out.pcm.resize(w.nBlockAlign ? a_out.pcm.size() / w.nBlockAlign * w.nBlockAlign : 0);
			return !a_out.pcm.empty();
		}
	}

	void Load()
	{
		std::thread([]() {
			for (int i = 0; i < static_cast<int>(Sfx::kCount); ++i) {
				// "Flip.wav", and "Flip 2.wav" to "Flip 4.wav" if they're there: a different one each time
				for (int take = 1; take <= 4; ++take) {
					const auto      file = std::filesystem::path(L"Data\\F4SE\\Plugins\\CardCollector\\Sounds") / (std::wstring(kFiles[i]) + (take > 1 ? L" " + std::to_wstring(take) : L"") + L".wav");
					std::error_code ec;
					if (take > 1 && !std::filesystem::exists(file, ec)) {
						continue;
					}
					Wav w;
					if (Read(file, w)) {
						g_wavs[i].push_back(std::move(w));
					} else {
						spdlog::warn("Sound {} is missing, or not a 16 bit wav", Utf8(file));
					}
				}
			}
			if (fv::AudioEngine::Get().EnsureInit()) {
				g_ready = true;
			}
		}).detach();
	}

	void Play(Sfx a_sound, float a_volume, float a_pitch)
	{
		if (!g_ready || a_volume <= 0.0f) {
			return;
		}
		const auto& takes = g_wavs[static_cast<int>(a_sound)];
		if (takes.empty()) {
			return;
		}
		static std::size_t turn = 0;
		const auto&        w = takes[turn++ % takes.size()];
		// one that's finished, or a new one
		Voice* use = nullptr;
		for (auto& v : g_voices) {
			XAUDIO2_VOICE_STATE st{};
			v.voice->GetState(&st, XAUDIO2_VOICE_NOSAMPLESPLAYED);
			if (st.BuffersQueued == 0 && std::memcmp(&v.format, &w.format, sizeof(WAVEFORMATEX)) == 0) {
				use = &v;
				break;
			}
		}
		if (!use) {
			if (g_voices.size() >= 24) {
				return;
			}
			Voice v;
			v.format = w.format;
			if (FAILED(fv::AudioEngine::Get().XAudio()->CreateSourceVoice(&v.voice, &w.format, 0, 2.0f)) || !v.voice) {
				return;
			}
			g_voices.push_back(v);
			use = &g_voices.back();
		}
		XAUDIO2_BUFFER b{};
		b.AudioBytes = static_cast<UINT32>(w.pcm.size());
		b.pAudioData = w.pcm.data();  // there for good
		b.Flags = XAUDIO2_END_OF_STREAM;
		use->voice->SetVolume(std::clamp(a_volume, 0.0f, 1.0f));
		use->voice->SetFrequencyRatio(std::clamp(a_pitch, 0.5f, 2.0f));
		if (SUCCEEDED(use->voice->SubmitSourceBuffer(&b))) {
			use->voice->Start(0);
		}
	}
}
