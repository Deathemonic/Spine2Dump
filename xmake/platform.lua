if is_plat("windows", "mingw", "msys") then
	target("spine2dump", {
		syslinks = { "opengl32", "gdi32", "user32", "ws2_32", "iphlpapi", "userenv" },
	})

	if has_config("static") then
		target("spine2dump", { ldflags = { "-static", { force = true } } })
	end
elseif is_plat("macosx") then
	target("spine2dump", {
		frameworks = "OpenGL",
		rpathdirs = "@executable_path",
		ldflags = { "-Wl,-headerpad_max_install_names", { force = true } },
		after_install = function(target)
			import("bundle", { rootdir = path.join(os.projectdir(), "xmake", "scripts") })(target)
		end,
	})
else
	target("spine2dump", {
		syslinks = { "EGL", "GL", "pthread", "dl", "m" },
		rpathdirs = "$ORIGIN",
	})

	if is_plat("linux") and (is_mode("release") or has_config("static")) then
		target("spine2dump", {
			ldflags = { "-static-libgcc", { force = true } },
			after_install = function(target)
				local libs = os.iorunv("ldd", { target:targetfile() })
				local name, source = libs:match("(libomp%.so[%d%.]*)%s+=>%s+(/%S+)")
				assert(source and os.isfile(source), "Cannot resolve the OpenMP runtime")
				os.cp(source, path.join(target:bindir(), name))
			end,
		})
	end
end

target("spine2dump", {
	on_config = function(target)
		local compiler, name = target:tool("cc")
		target:set("toolset.ld", name .. "@" .. compiler)

		if not has_config("static") then
			return
		end

		if target:is_plat("macosx") then
			raise("static=y is unsupported on macOS: Apple's linker cannot produce fully static executables")
		end

		if target:is_plat("linux") then
			local machine = os.iorunv(target:tool("cc"), { "-dumpmachine" })

			if not (machine and machine:find("musl", 1, true)) then
				raise("static=y on Linux expects a musl compiler target, got '%s'", (machine or "unknown"):trim())
			end
		end
	end,
})
