target("spine2dump", {
	kind = "binary",
	rules = "spine.compiler",
	files = "$(projectdir)/src/**.c",
	includedirs = "$(projectdir)/includes",
	packages = { "argtable3", "libfort", "libspng", "libuv", "sokol", "yyjson", "zf_log" },
})

if has_config("ffmpeg") then
	target("spine2dump", { packages = "ffmpeg", defines = "HAVE_FFMPEG=1" })
end
