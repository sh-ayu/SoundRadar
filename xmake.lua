set_xmakever("3.0.0")
add_rules("mode.release", "mode.debug")
add_repositories("levimc-repo https://github.com/LiteLDev/xmake-repo.git")

option("target_type")
    set_default("client")
    set_values("client")
option_end()

option("with_mod")
    set_default(true)
    set_showmenu(true)
    set_description("Build the LeviLamina client mod")
option_end()

option("ll_src")
    set_showmenu(true)
    set_description("Local LeviLamina 26.60.10 source tree, used with ll_libdir")
option_end()

option("ll_libdir")
    set_showmenu(true)
    set_description("Directory containing the matching LeviLamina.lib")
option_end()

if has_config("with_mod") then
    add_requires("levibuildscript 0.6.2", "magic_enum v0.9.7", "nlohmann_json v3.12.0")
    if has_config("ll_src") then
        add_requires("entt v4.0.0", "expected-lite v0.8.0", "fmt 11.2.0", "gsl v4.2.0", "glm 1.0.1")
        add_requires("leveldb 1.23", "type_safe v0.2.4", "pcg_cpp v1.0.0", "pfr 2.1.1")
        add_requires("symbolprovider v1.3.0", "parallel-hashmap v2.0.0", "concurrentqueue v1.0.4")
        add_requires("stb 2025.03.14", "ctre 3.8.1", "demangler v17.0.7", "rapidjson 2025.02.05")
        add_requires("bedrockdata v26.60.5-client.18", "prelink")
    else
        add_requires("levilamina 26.60.10", {configs = {target_type = "client"}})
    end

    target("JavaSubtitles")
        set_kind("shared")
        set_languages("c++20")
        set_toolchains("clang-cl")
        set_runtimes("MD")
        set_symbols("debug")
        add_defines("NOMINMAX", "UNICODE", "_HAS_CXX23=1", "LL_PLAT_C")
        add_cxflags("/utf-8")
        add_shflags("/PDBALTPATH:%_PDB%", {force = true})
        add_includedirs("src")
        add_files("src/MemoryOperators.cpp", "src/core/*.cpp", "src/mod/*.cpp")
        add_packages("magic_enum", "nlohmann_json")
        add_rules("@levibuildscript/linkrule")
        add_rules("@levibuildscript/modpacker", {
            modName = "JavaSubtitles", modFile = "JavaSubtitles.dll", modVersion = "1.0.5", modPlatform = "client"
        })
        if has_config("ll_src") then
            assert(has_config("ll_libdir"), "ll_src requires ll_libdir for the matching LeviLamina.lib")
            add_includedirs(path.join(get_config("ll_src"), "src"), path.join(get_config("ll_src"), "src-client"))
            add_linkdirs(get_config("ll_libdir"))
            add_links("LeviLamina")
            add_packages(
                "entt", "expected-lite", "fmt", "gsl", "glm", "leveldb", "type_safe", "pcg_cpp", "pfr",
                "symbolprovider", "parallel-hashmap", "concurrentqueue", "stb", "ctre", "demangler", "rapidjson",
                "bedrockdata", "prelink"
            )
            add_defines("ENTT_PACKED_PAGE=128", "ENTT_SPARSE_PAGE=4096", "ENTT_NO_MIXIN", "FMT_USE_FULL_CACHE_DRAGONBOX=1")
        else
            add_packages("levilamina")
        end

        after_build(function (target)
            import("utils.archive")
            local bin = path.join(os.projectdir(), "bin")
            local mod = path.join(bin, "JavaSubtitles")
            local files = {"JavaSubtitles/JavaSubtitles.dll", "JavaSubtitles/manifest.json", "JavaSubtitles/modmenu.json"}
            os.mkdir(mod)
            os.cp(target:targetfile(), path.join(mod, "JavaSubtitles.dll"))
            os.cp(path.join(os.projectdir(), "manifest.json"), mod)
            os.cp(path.join(os.projectdir(), "modmenu.json"), mod)
            for _, asset in ipairs({"assets/icon.png", "LICENSE", "THIRD_PARTY_NOTICES.md"}) do
                local source = path.join(os.projectdir(), asset)
                if os.isfile(source) then
                    local name = path.filename(asset)
                    os.cp(source, path.join(mod, name))
                    table.insert(files, "JavaSubtitles/" .. name)
                end
            end
            local licenses = path.join(os.projectdir(), "licenses")
            for _, source in ipairs(os.files(path.join(licenses, "**"))) do
                local relative = path.relative(source, licenses)
                local destination = path.join(mod, "licenses", relative)
                os.mkdir(path.directory(destination))
                os.cp(source, destination)
                table.insert(files, path.join("JavaSubtitles", "licenses", relative))
            end
            local zip = path.join(bin, "JavaSubtitles-client-windows-x64.zip")
            if os.isfile(zip) then os.rm(zip) end
            archive.archive(zip, files, {curdir = bin})
        end)
end

for _, suite in ipairs({
    {"soundradar_tests", {"src/core/Radar.cpp"}, "tests/RadarTest.cpp"},
    {"classifier_tests", {"src/core/Classifier.cpp"}, "tests/ClassifierTest.cpp"},
    {"subtitle_tests", {"src/core/Radar.cpp", "src/core/Subtitles.cpp", "src/core/Caption.cpp"}, "tests/SubtitleTest.cpp"}
}) do
    target(suite[1])
        set_default(false)
        set_kind("binary")
        set_languages("c++20")
        set_toolchains("clang-cl")
        set_runtimes("MD")
        add_cxflags("/utf-8")
        add_undefines("NDEBUG")
        add_includedirs("src")
        add_files(table.unpack(suite[2]))
        add_files(suite[3])
        add_tests("default")
end
