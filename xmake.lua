set_project("Spine2Dump")
set_version("1.3.0")
set_xmakever("2.9.0")
set_toolchains("clang")
if get_config("cc") then
	set_toolset("cc", get_config("cc"))
end
set_policy("check.auto_ignore_flags", false)

add_rules("mode.debug", "mode.release")
add_rules("plugin.compile_commands.autoupdate", { lsp = "clangd" })

includes("xmake/options.lua", "xmake/compiler.lua")
includes("xmake/packages.lua")
includes("xmake/targets/app.lua", "xmake/targets/spine.lua")
includes("xmake/platform.lua")
