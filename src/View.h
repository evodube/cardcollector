// Card Collector - collectible card packs for Fallout 4
// Copyright (C) 2026 evodube
//
// This program is free software: you can redistribute it and/or modify it under the terms of the GNU General Public
// License as published by the Free Software Foundation, either version 3 of the License, or (at your option) any later
// version. It is distributed WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR
// A PARTICULAR PURPOSE. See LICENSE.txt. Additional permissions: the Modding Exception and the GPL-3.0 Linking
// Exception from CommonLibF4 apply (EXCEPTIONS.txt).

#pragma once

// Everything the player sees: opening a pack, and the collection. Plain Dear ImGui draw lists and no game code, so the
// same code draws in the game (Overlay.cpp) and in the preview renderer (tools/preview).

#include "Cards.h"
#include "Look.h"

#include <imgui.h>

#include <functional>
#include <random>
#include <string>
#include <vector>

namespace wc
{
	enum class Sfx : std::uint8_t
	{
		Whoosh,  // the pack turns over
		Tear,
		Slide,   // the cards come out
		Flip,    // a card's turned
		Deal,    // ...and put with the others
		Click,
		ShineS,  // from here on: a good card, by rarity
		ShineSR,
		ShineSSR,
		ShineUR,
		ShineLR,
		kCount
	};

	struct Pic
	{
		ImTextureID id = nullptr;  // null: not ready (yet)
		int         w = 0, h = 0;
	};

	enum class Art : std::uint8_t
	{
		CardBack,
		Foil,
		FoilBack,
		Emblem,
		Holo  // the foil on the rarest cards: two patterns side by side
	};

	enum class Act : std::uint8_t
	{
		None,
		Confirm,  // Space, Enter, A
		Skip,     // S, Y: turn all the cards at once
		Back,     // Esc, B
		Close,    // Tab
		Left,
		Right,
		Up,
		Down,
		PrevSet,  // Q, LB
		NextSet,  // E, RB
		Another,  // R, X: the next pack of the same set
		Sound     // M: the videos' sound
	};

	struct In
	{
		ImVec2           mouse{ 0, 0 };
		bool             pressed = false, down = false, rightPressed = false;
		float            wheel = 0.0f;
		std::vector<Act> acts;
	};

	// What the screens need from whoever runs them. All of it on the thread that draws.
	class Host
	{
	public:
		virtual ~Host() = default;
		virtual Pic  Picture(const Card& a_card, int a_height) = 0;            // loads by itself, dropped when no longer asked for
		virtual Pic  Etched(const Card& a_card, int a_height) = 0;             // its engraving (Etch.h)
		virtual Pic  File(const fs::path& a_file, int a_height) = 0;           // the same, for a set's own pack and card backs
		virtual Pic  Art(Art a_art) = 0;
		virtual void AddLight(ImDrawList* a_dl, bool a_on) = 0;                // on: what's drawn next is added to what's there, like light
		virtual Pic  Video(const Card& a_card, bool a_sound) = 0;              // plays (looping) as long as it's asked for every frame
		virtual void Play(Sfx a_sound, float a_volume, float a_pitch) = 0;
		virtual int  Packs(const CardSet& a_set) = 0;                          // how many the player carries
		virtual void OpenAnother(const CardSet& a_set) = 0;                    // takes one, and calls View::Open once it's taken
		virtual void ToggleVideoSound() = 0;
		virtual void Seen(const std::string& a_id) = 0;                        // a new card was looked at in the collection
		virtual std::string T(std::string_view a_key) = 0;
		virtual std::string F(std::string_view a_key, std::initializer_list<std::pair<std::string_view, std::string>> a_args) = 0;
		virtual void NoteText(std::string_view a_text) = 0;                    // about to be drawn (fonts may need its letters)
	};

	struct Fonts
	{
		ImFont* big = nullptr;    // SemiBold, made large
		ImFont* bold = nullptr;   // SemiBold, made small
		ImFont* medium = nullptr;
	};

	std::uint32_t RarityColor(Rarity a_r, int a_alpha = 255);  // as IM_COL32

	class View
	{
	public:
		enum class Screen : std::uint8_t
		{
			Closed,
			Opening,
			Collection
		};

		// a_pull: indexes into the set's cards, rarest last; a_new and a_count: for each, whether it's the first one ever,
		// and how many there are now. The collection already has them: closing halfway loses nothing.
		void Open(const CardSet& a_set, std::vector<int> a_pull, std::vector<char> a_new, std::vector<std::uint32_t> a_count);
		void ShowCollection(std::string_view a_folder = {});
		void Close();

		[[nodiscard]] Screen Now() const { return _screen; }
		void                 Draw(ImDrawList* a_dl, ImVec2 a_size, float a_dt, const In& a_in, Host& a_host, const Fonts& a_fonts, const Look& a_look, const Library& a_lib, const Collection& a_col);

		// For the preview: which step the opening is at
		[[nodiscard]] int Step() const { return static_cast<int>(_step); }
		[[nodiscard]] int Turned() const { return _at; }

	private:
		enum class StepId : std::uint8_t
		{
			Enter,   // the pack comes up, its front to you
			Turn,    // turns over
			Wait,    // its back: click to open
			Tear,
			Rise,    // the cards come out, the wrapper goes
			Cards,   // one by one
			Summary  // all of them
		};

		struct Bit  // a sparkle
		{
			ImVec2 p, v;
			float  age = 0, life = 1, size = 10, spin = 0;
			ImU32  col = 0;
		};

		// drawing helpers (View.cpp)
		struct Pose;
		void  Mesh(const Pose& a_pose, float a_w, float a_h, ImTextureID a_tex, const std::function<ImU32(float, float)>& a_col, ImVec2 a_uv0, ImVec2 a_uv1, float a_v0 = 0, float a_v1 = 1, float a_round = 0,
			 float a_jag0 = 0, float a_jag1 = 0, float a_u0 = 0, float a_u1 = 1);
		void  CardFace(const Pose& a_pose, float a_h, const Card& a_card, bool a_play, ImU32 a_tint = IM_COL32_WHITE);
		void  CardBack(const Pose& a_pose, float a_h, const CardSet& a_set, float a_light, ImU32 a_tint = IM_COL32_WHITE);
		void  Pack(const Pose& a_pose, float a_h, bool a_front, float a_v0, float a_v1, float a_light, float a_alpha = 1, float a_u0 = 0, float a_u1 = 1);
		void  Glow(ImVec2 a_a, ImVec2 a_b, float a_out, ImU32 a_col);
		void  Rays(ImVec2 a_c, float a_r, ImU32 a_col, float a_turn, int a_n);
		void  Star(ImVec2 a_c, float a_r, float a_rot, ImU32 a_col);
		void  Burst(ImVec2 a_c, float a_w, float a_h, int a_n, ImU32 a_col, float a_speed);
		void  Sparkles(float a_dt);
		float Text(ImFont* a_f, float a_px, ImVec2 a_p, ImU32 a_col, const std::string& a_t, float a_align = 0, float a_space = 0, float a_max = 0);
		float Width(ImFont* a_f, float a_px, const std::string& a_t, float a_space = 0) const;
		ImFont* Face(float a_px, bool a_bold = true) const;
		bool  Button(ImVec2 a_a, ImVec2 a_b, const std::string& a_t, bool a_main, float a_px = 24, bool a_on = true);
		void  Badge(ImVec2 a_p, Rarity a_r, float a_px, float a_align = 0);
		bool  Hover(ImVec2 a_a, ImVec2 a_b) const;
		ImU32 Accent(float a_a = 1) const;

		void DrawOpening(float a_dt);
		void DrawSummary();
		void DrawCollection(float a_dt);
		void DrawPreview(float a_dt);
		void Go(StepId a_s);
		void Shine(Rarity a_r, ImVec2 a_c, float a_w, float a_h);
		void TurnCard();
		[[nodiscard]] const Card& Pulled(int a_i) const { return _set.cards[static_cast<std::size_t>(_pull[static_cast<std::size_t>(a_i)])]; }

		// this frame's
		ImDrawList*       _dl = nullptr;
		ImVec2            _size{};
		float             _u = 1;  // a pixel of the 1080 high design
		In                _in;
		float             _dt = 0;
		Host*             _host = nullptr;
		Fonts             _fonts;
		Look              _look;
		const Library*    _lib = nullptr;
		const Collection* _col = nullptr;
		bool              _ate = false;  // this frame's press landed on something

		Screen           _screen = Screen::Closed;
		float            _time = 0;
		std::vector<Bit> _bits;
		std::mt19937     _rng{ 5 };
		ImVec2           _tilt{ 0, 0 };  // the thing in hand leans to the mouse

		// opening
		CardSet                    _set;  // a copy: the library may be read again meanwhile
		std::vector<int>           _pull;
		std::vector<char>          _new;
		std::vector<std::uint32_t> _count;
		StepId                     _step = StepId::Enter;
		float                      _t = 0;     // time in this step
		int                        _at = 0;    // cards already turned and put away
		float                      _flip = 0;  // the one in the middle: 0 face down, 1 face up
		bool                       _turning = false;
		float                      _faceAt = 0;   // how long it's been face up
		float                      _away = -1;    // it's leaving for its place in the row: 0 to 1
		int                        _pick = 0;     // summary: the one shown big
		float                      _pickAt = 0;
		bool                       _asked = false;  // another pack: asked for, not here yet
		float                      _askedAt = 0;

		// collection
		std::string _folder;      // the set shown
		int         _filter = -1;  // a rarity, or all
		bool        _onlyFound = false;
		float       _scroll = 0, _scrollTo = 0;
		float       _side = 0, _sideTo = 0;  // the list of sets
		bool        _barHeld = false;
		float       _barGrab = 0;
		int         _sel = -1;  // keyboard / controller
		bool        _selShown = false;
		std::string _view;  // the card shown big, over it
		float       _viewAt = 0;
		float       _enterAt = 0;
	};
}
