-- Card Collector: collectible card packs for Fallout 4 (F4SE plugin). One DLL for Old-gen (1.10.163), Next-gen (1.10.984)
-- and Anniversary (1.11.x). Built against Dear-Modding CommonLibF4.
includes("lib/commonlibf4")

set_project("CardCollector")
set_version("0.2.1")
set_license("GPL-3.0")
set_languages("c++23")
set_warnings("allextra")
set_encodings("utf-8")
set_allowedarchs("windows|x64")
set_allowedmodes("debug", "releasedbg")
set_defaultarchs("windows|x64")
set_defaultmode("releasedbg")

add_rules("mode.debug", "mode.releasedbg")

-- REL::ID / REL::Offset initializer slots are [OG, NG, AE].
add_defines("COMMONLIB_RUNTIMECOUNT=3")

add_requires("imgui v1.90", { configs = { dx11 = true } })

local common_cxxflags = {
    "/permissive-",
    "/Zc:preprocessor",
    "/EHsc",
    "/wd4100", -- unreferenced parameter
    "/wd4189", -- local variable initialized but not referenced
    "/wd4244", -- conversion, possible loss of data
    "/wd4267", -- size_t conversion
    "/wd4996", -- deprecated CRT functions
    "/wd5054"  -- enum bitwise ops
}

-- Everything that needs the real Windows headers or no game code at all (keyboard/mouse hooks, picture decoding,
-- the card folders): built on its own, without CommonLib's precompiled header.
target("CardCollectorWin", function()
    set_kind("static")
    set_default(false)
    add_files("src/Input.cpp", "src/Decode.cpp", "src/Cards.cpp", "src/Etch.cpp")
    add_headerfiles("src/Input.h", "src/Decode.h", "src/Cards.h", "src/Etch.h")
    add_includedirs("src")
    add_packages("spdlog")
    add_defines("NOMINMAX", "WIN32_LEAN_AND_MEAN", "_CRT_SECURE_NO_WARNINGS", "_WIN32_WINNT=0x0A00", "WINVER=0x0A00")
    add_cxxflags(common_cxxflags)
    set_runtimes("MD")
    set_symbols("debug")
    set_optimize("fastest")
end)

target("CardCollector", function()
    add_rules("commonlibf4.plugin", {
        name = "CardCollector",
        author = "evodube",
        description = "Collectible card packs for Fallout 4",
        plugin_template = path.join(os.projectdir(), "res/commonlibf4-plugin.cpp.in"),
    })

    -- don't run `xmake install` after every build (CI has no game folder)
    set_values("commonlib.plugin.install", false)

    add_deps("CardCollectorWin")
    add_packages("imgui")

    add_files("src/main.cpp", "src/Overlay.cpp", "src/View.cpp", "src/Wrapper.cpp", "src/Game.cpp", "src/Pictures.cpp", "src/Video.cpp", "src/Media.cpp", "src/Audio.cpp", "src/Sounds.cpp", "src/Settings.cpp", "src/Lang.cpp", "src/LangFile.cpp")
    add_headerfiles("src/*.h", "src/Strings.inc")
    add_includedirs("src")

    add_defines("NOMINMAX", "_CRT_SECURE_NO_WARNINGS", "_WIN32_WINNT=0x0A00", "WINVER=0x0A00")
    add_cxxflags(common_cxxflags)
    add_cxxflags("/Zi")

    add_syslinks("d3d11", "dxgi", "dxguid", "ole32", "oleaut32", "windowscodecs", "shell32", "user32", "kernel32", "uuid", "mfplat", "mfreadwrite", "mfuuid", "xaudio2")

    set_pcxxheader("src/PCH.h")
    set_runtimes("MD")
    set_symbols("debug")
    set_optimize("fastest")
    set_targetdir("build/out/F4SE/Plugins")
end)

-- The packs' textures painted as in the game's first seconds: on threads, with no ImGui context. CI runs it on Windows.
target("PaintTest", function()
    set_kind("binary")
    set_default(false)
    add_deps("CardCollectorWin")
    add_packages("imgui")
    add_files("tests/paint_test.cpp", "src/Wrapper.cpp")
    add_includedirs("src")
    add_defines("NOMINMAX", "_CRT_SECURE_NO_WARNINGS")
    add_cxxflags(common_cxxflags)
    add_syslinks("ole32", "oleaut32", "windowscodecs", "user32", "shell32")
    set_runtimes("MD")
    set_optimize("fastest")
    set_targetdir("build/test")
end)
