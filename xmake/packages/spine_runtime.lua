package("spine_runtime", {
	urls = { "https://github.com/EsotericSoftware/spine-runtimes.git", { includes = { "spine-c" } } },
	install = function(package)
		local version = package:version_str()
		local tag = version:gsub("%.", "_")
		local prefixfile = "spine_prefix_" .. tag .. ".h"
		os.cd(path.join("spine-c", "spine-c"))

		local prefix = import("prefix", { rootdir = path.join(os.projectdir(), "xmake", "scripts") })
		io.writefile(
			prefixfile,
			prefix("sp" .. version:gsub("%.", ""), table.join(os.files("src/spine/*.c"), os.files("include/spine/*.h")))
		)

		local xmake_lua = table.concat({
			format('target("spine_runtime_%s", {', tag),
			'	kind = "static",',
			'	languages = "c99",',
			'	warnings = "none",',
			'	files = "src/spine/*.c",',
			'	includedirs = {".", "include"},',
			format('	forceincludes = "%s",', prefixfile),
			'	defines = "_GNU_SOURCE",',
			'	cflags = {"-Wno-deprecated-declarations", {force = true}},',
			format('	headerfiles = {"include/(spine/*.h)", "%s"},', prefixfile),
			"})",
			"",
		}, "\n")

		io.writefile("xmake.lua", xmake_lua)
		import("package.tools.xmake").install(package)
	end,
})

-- 4.3 exposes a C API over spine-cpp with its own spine_ symbol namespace.
package("spine43", {
	urls = { "https://github.com/EsotericSoftware/spine-runtimes.git", { includes = { "spine-c", "spine-cpp" } } },
	install = function(package)
		io.writefile("xmake.lua", [[
target("spine43", {
	kind = "static",
	languages = "cxx17",
	warnings = "none",
	files = {"spine-c/src/**.cpp", "spine-cpp/src/spine/*.cpp"},
	includedirs = {"spine-c/include", "spine-c/src", "spine-cpp/include"},
	headerfiles = {"(spine-c/include/*.h)", "(spine-c/src/**.h)"},
})
]])
		import("package.tools.xmake").install(package)
	end,
})
