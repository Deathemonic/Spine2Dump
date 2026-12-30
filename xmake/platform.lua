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
	})
else
	target("spine2dump", {
		syslinks = { "EGL", "GL" },
		rpathdirs = "$ORIGIN",
	})

	if has_config("static") then
		target("spine2dump", { ldflags = { "-static-libgcc", { force = true } } })
	end
end

target("spine2dump", {
	on_config = function(target)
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
