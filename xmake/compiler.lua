rule("spine.compiler", {
	on_load = function(target)
		target:set("languages", "c23")
		target:add("defines", "_GNU_SOURCE")
		target:set("warnings", "allextra")

		if has_config("warn_as_err") then
			target:add("warnings", "error")
		end

		target:add("cflags", {
			"-Wpedantic",
			"-Wshadow",
			"-Wconversion",
			"-Wsign-conversion",
			"-Wformat=2",
			"-Wundef",
			"-Wcast-align",
			"-Wstrict-prototypes",
			"-Wmissing-prototypes",
			"-Wold-style-definition",
			"-fopenmp",
		}, { force = true })

		if target:is_binary() then
			target:add("ldflags", "-fopenmp", { force = true })
		end
	end,
})
