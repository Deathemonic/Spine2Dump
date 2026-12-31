includes("packages/libfort.lua", "packages/spine_runtime.lua", "packages/zf_log.lua")
if is_plat("windows", "mingw", "msys") then
	includes("packages/libuv.lua")
end

if is_mode("release") then
	add_requireconfs("*", "**.zlib", "**.x264", { system = false, configs = { shared = false } })
end

add_requires("argtable3", "libfort v0.4.2", "zf_log master")
add_requires("libspng 0.7.4", "libuv 1.52.1", "yyjson 0.12.0")

add_requires("sokol b9e459bed80f8a741568a67330c46fb480a377ae")

if has_config("ffmpeg") then
	includes("packages/ffmpeg.lua")
	add_requires("ffmpeg 9.0.2", { configs = { gpl = has_config("gpl") } })
end
