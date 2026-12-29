// Card Collector - collectible card packs for Fallout 4
// Copyright (C) 2026 evodube
//
// This program is free software: you can redistribute it and/or modify it under the terms of the GNU General Public
// License as published by the Free Software Foundation, either version 3 of the License, or (at your option) any later
// version. It is distributed WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR
// A PARTICULAR PURPOSE. See LICENSE.txt. Additional permissions: the Modding Exception and the GPL-3.0 Linking
// Exception from CommonLibF4 apply (EXCEPTIONS.txt).

#pragma once

// CommonLibF4 must come before any Windows API header (it checks for this).
#pragma warning(push)
#include "F4SE/F4SE.h"
#include "RE/Fallout.h"
#include "REX/REX.h"
#pragma warning(pop)

#include <spdlog/spdlog.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <cctype>
#include <cfloat>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cwctype>
#include <deque>
#include <filesystem>
#include <format>
#include <fstream>
#include <functional>
#include <limits>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <random>
#include <set>
#include <span>
#include <sstream>
#include <string>
#include <string_view>
#include <thread>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#include <Windows.h>
#include <ShlObj.h>
#include <d3d11.h>
#include <dxgi.h>
#include <mfapi.h>
#include <mferror.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <wrl/client.h>
#include <xaudio2.h>

// wingdi.h defines ERROR, which collides with REX::ERROR
#ifdef ERROR
#	undef ERROR
#endif

using namespace std::literals;
using Microsoft::WRL::ComPtr;

// Real Videos' player (Media.cpp, Audio.cpp) logs through this
namespace fv::log
{
	template <class... Args>
	void info(std::format_string<Args...> a_fmt, Args&&... a_args)
	{
		spdlog::info("{}", std::format(a_fmt, std::forward<Args>(a_args)...));
	}
	template <class... Args>
	void warn(std::format_string<Args...> a_fmt, Args&&... a_args)
	{
		spdlog::warn("{}", std::format(a_fmt, std::forward<Args>(a_args)...));
	}
	template <class... Args>
	void error(std::format_string<Args...> a_fmt, Args&&... a_args)
	{
		spdlog::error("{}", std::format(a_fmt, std::forward<Args>(a_args)...));
	}
	template <class... Args>
	void debug(std::format_string<Args...> a_fmt, Args&&... a_args)
	{
		spdlog::debug("{}", std::format(a_fmt, std::forward<Args>(a_args)...));
	}
}
