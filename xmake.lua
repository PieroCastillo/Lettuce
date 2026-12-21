set_languages("c++latest")

includes("rules/*.lua")
add_rules("mode.debug", "mode.release")
add_rules("plugin.compile_commands.autoupdate", {outputdir = ".vscode"})

option("san")
    set_default("none")
    set_values("none", "asan", "tsan", "ubsan")
    set_showmenu(true)
option_end()

if is_mode("debug") then
    -- Debug STL / CRT checks
    if is_plat("windows") and not is_config("toolchain", "mingw", "clang", "llvm") then
        add_defines("_ITERATOR_DEBUG_LEVEL=2", "_CRTDBG_MAP_ALLOC")
    elseif is_config("toolchain", "gcc", "mingw", "clang", "llvm") then
        add_defines("_GLIBCXX_DEBUG", "_GLIBCXX_DEBUG_PEDANTIC")
    end

    local san = get_config("san")

    if san == "asan" then
        set_policy("build.sanitizer.address", true)
    elseif san == "tsan" then
        set_policy("build.sanitizer.thread", true)
    elseif san == "ubsan" then
        set_policy("build.sanitizer.undefined", true)
    end
end

add_requires("vulkansdk")
add_requires("vulkan-memory-allocator")
add_requires("volk")
add_requires("glm")
add_requires("fastgltf >=1.0.1")
add_requires("imgui")
add_requires("ktx", { configs={ vulkan=true, ktx2=true, decoder=true}})
add_requires("meshoptimizer")
add_requires("freetype", { system = use_system })
add_requires("tetgen")
add_requires("libigl")

if is_plat("windows") then
    add_requires("glfw", { system = false })
    add_requires("harfbuzz ~13.1.1", { system = false })
elseif is_plat("linux") then
    add_requires("harfbuzz", { system = true })
    add_requires("glfw", { system = true, configs = {wayland = true, x11 = false}})
end

local v = ("0.0.1.0"):split("%.")
add_defines("VARIANT_VERSION=" .. (v[1] or 0),
            "MAJOR_VERSION="   .. (v[2] or 0),
            "MINOR_VERSION="   .. (v[3] or 0),
            "PATCH_VERSION="   .. (v[4] or 0))

if is_plat("windows") then
    add_links("user32", "gdi32", "kernel32")
    add_defines("VK_USE_PLATFORM_WIN32_KHR", "_WIN32", "NOMINMAX", "NOGDI", "WIN32_LEAN_AND_MEAN", { public=true })
elseif is_plat("linux") then
    add_syslinks("stdc++exp")
    add_defines("VK_USE_PLATFORM_WAYLAND_KHR", {public=true})
end

target("Lettuce")
    set_kind("shared")
    add_defines("VK_NO_PROTOTYPES", {public = true})
    add_defines("VMA_STATIC_VULKAN_FUNCTIONS=0", "VMA_DYNAMIC_VULKAN_FUNCTIONS=0")
    add_includedirs("include/", "external/include")
    add_headerfiles("include/Lettuce/**.hpp")
    add_files("src/**.cpp")
    add_packages("volk", "ktx", "glm", "fastgltf", "meshoptimizer", "vulkan-memory-allocator", "freetype", "harfbuzz")
    add_rules("utils.symbols.export_all", {export_classes = true})
    local slangFiles = os.files("src/**.slang")
    if #slangFiles > 0 then
        add_files(slangFiles, {rule = "slang"})
    end

local samples = {
    "asyncRecord",
    "deferredPlusDemo",
    "deferredSpheres",
    "fem",
    "helloTriangle",
    "helloTriangleMesh",
    "indirectDrawing",
    "loadModel",
    "movingSquares",
    "simpleUIOverlay",
    "textureLoad",
    "uniform",
}

for _, name in ipairs(samples) do 
    target(name)
        set_kind("binary")
        add_deps("Lettuce")
        add_includedirs("include", "samples/include", "external/include")
        add_files("samples/" .. name .. "/app.cpp")
        add_packages("glfw", "glm", "imgui", "fastgltf", "slang", "meshoptimizer", "freetype", "harfbuzz", "tetgen", "libigl")
        local slangFiles = os.files("samples/" .. name .. "/**.slang")
        if #slangFiles > 0 then
            add_files(slangFiles, {rule = "slang"})
        end
end

local apps = {
}

for _, name in ipairs(apps) do 
    target(name)
        set_kind("binary")
        add_deps("Lettuce")
        add_includedirs("include")
        add_includedirs("apps/" .. name .. "/include")
        add_files("apps/" .. name .. "/src/**.cpp")
        add_packages("volk", "glfw", "glm", "fastgltf", "slang", "meshoptimizer")
        local slangFiles = os.files("samples/" .. name .. "/**.slang")
        if #slangFiles > 0 then
            add_files(slangFiles, {rule = "slang"})
        end
end