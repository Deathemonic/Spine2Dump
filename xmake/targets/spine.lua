local versions = { "3.5", "3.6", "3.7", "3.8", "4.0", "4.1", "4.2", "4.3" }
local sources = {
	"$(projectdir)/src/spine/runtime.c",
	"$(projectdir)/src/spine/animation.c",
	"$(projectdir)/src/spine/expression.c",
	"$(projectdir)/src/render/cpu/renderer.c",
	"$(projectdir)/src/render/gpu/renderer.c",
	"$(projectdir)/src/render/slots.c",
}

local symbols = {
	"slot_name_at",
	"list_expressions",
	"dump_animations",
	"dump_expressions",
	"cpu_render",
	"gpu_render",
	"walk_slots",
}

target("spine2dump")
	for _, source in ipairs(sources) do
		remove_files(source)
	end
target_end()

for _, version in ipairs(versions) do
	local major, minor = version:match("(%d+)%.(%d+)")
	local tag = major .. "_" .. minor
	local prefix = "sp" .. major .. minor
	local name = "spine2dump-" .. tag
	local defines = {
		'RUNTIME_VERSION="' .. version .. '"',
		"RUNTIME_MAJOR=" .. major,
		"RUNTIME_MINOR=" .. minor,
		"SPINE_BACKEND=" .. prefix .. "_backend",
	}

	for _, symbol in ipairs(symbols) do
		table.insert(defines, symbol .. "=" .. prefix .. "_" .. symbol)
	end

	local binding = version == "4.3"
	if binding then
		add_requires("spine43 4.3", { alias = prefix })
	else
		add_requires("spine_runtime " .. version, { alias = prefix })
	end

	target(name, {
		kind = "object",
		rules = "spine.compiler",
		files = sources,
		includedirs = "$(projectdir)/includes",
		packages = { prefix, "zf_log" },
		forceincludes = not binding and ("spine_prefix_" .. tag .. ".h") or nil,
		defines = defines,
	})

	if binding and not is_plat("windows") then
		target("spine2dump", { syslinks = is_plat("macosx") and "c++" or "stdc++" })
	end

	target("spine2dump", { deps = name, packages = prefix })
end
