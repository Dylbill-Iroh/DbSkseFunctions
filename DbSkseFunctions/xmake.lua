
 -- Add CTRE and Xbyak package dependencies from xmake-repo
add_requires("ctre")
add_requires("xbyak")
add_requires("jsoncpp")
add_requires("zlib")

-- for SetFormDescription, hooking GetDescription.
add_requires("microsoft-detours")

-- include subprojects
-- includes("lib/commonlibsse-ng")

-- include CommonLibSSE-NG: use the shared copy from the CommonLibSSE_PATH environment variable if it's set,
-- otherwise fall back to the local submodule
local commonlib_dir = os.getenv("CommonLibSSE_PATH")
if commonlib_dir and os.isfile(path.join(commonlib_dir, "xmake.lua")) then
    includes(commonlib_dir)
else
    if commonlib_dir then
        print("${yellow}CommonLibSSE_PATH (%s) has no xmake.lua, using lib/commonlibsse-ng", commonlib_dir)
    end
    includes("lib/commonlibsse-ng")
end

-- set project constants
set_project("DbSkseFunctions")
set_version("0.0.1")
set_license("GPL-3.0")
set_languages("c++23")
set_warnings("all")

-- add common rules
add_rules("mode.debug", "mode.releasedbg")
add_rules("plugin.vsxmake.autoupdate")
add_rules("plugin.compile_commands.autoupdate", { outputdir = "." })

-- =====================================================================================================================
-- How to configure full_array_conversions
-- first time build:
-- xmake f -c -y -p windows -a x64 -m releasedbg --full_array_conversions=y --toolchain=msvc

-- xmake f --full_array_conversions=y    # release
-- xmake -r

-- xmake f --full_array_conversions=n    # daily development
-- xmake -r

-- with releasedbg
-- xmake f -m releasedbg --full_array_conversions=y
-- xmake -r

-- xmake f -m releasedbg --full_array_conversions=n
-- xmake -r

-- check options
-- xmake f --menu

-- update intellisence
-- xmake project -k compile_commands 
-- reset clangd language server

option("full_array_conversions", function()
    set_default(true)
    set_description("Generate the full N x N ArrayAs conversion matrix. Slow to compile; enable for release builds.")
    add_defines("DB_FULL_ARRAY_CONVERSIONS=1")
end)
-- =====================================================================================================================

-- define targets
target("DbSkseFunctions")
    add_rules("commonlibsse-ng.plugin", {
        name = "DbSkseFunctions",
        author = "Dylbill",
        description = "SKSE functions plugin migrated to CommonLibSSE-NG"
    })

    -- Link the managed CTRE and Xbyak packages into this target
    add_packages("ctre", "xbyak")
	add_packages("jsoncpp")
	add_packages("microsoft-detours")
	add_packages("zlib")
	
    -- Windows SDK headers define ANSI/Unicode macro pairs that collide with
    -- this project's function names:
    --   winspool.h : AddForm -> AddFormA   (also DeleteForm/GetForm/SetForm/EnumForms)
    --   mmsystem.h : PlaySound -> PlaySoundA
    -- windows.h only pulls those headers in when WIN32_LEAN_AND_MEAN is absent.
    -- The old CMake/vcpkg build got these defines from the CommonLibSSE target's
    -- usage requirements; xmake does not set them, so set them here.
    -- add_defines("WIN32_LEAN_AND_MEAN", "NOMINMAX")

    -- 1. Source files: Track root plugin.cpp AND any fallback src files
    add_files("plugin.cpp")
    add_files("src/**.cpp")
    
    -- 2. Include paths and header monitoring
    add_headerfiles("PCH.h")
    add_headerfiles("src/**.h")
    add_headerfiles("include/**.h")
    
    -- Add root folder, src, and include to the compiler scan path
    add_includedirs(".", "src", "include")

    -- 3. Precompiled Header updated to root path location
    set_pcxxheader("PCH.h")

	add_cxxflags("/bigobj", {force = true})
	
	add_options("full_array_conversions");
	
    -- Custom deployment step: Copies a config folder to your output directory if it exists
    after_build(function (target)
        import("core.base.option")
        local src_config_folder = path.join(os.projectdir(), "config")
        
        -- Check if you have a local config folder to deploy
        if os.isdir(src_config_folder) then
            local targetdir = target:targetdir()
            local dll_folder = path.join(targetdir, "SKSE", "Plugins")
            local dest_config_folder = path.join(dll_folder, "Template_Plugin")
            
            os.mkdir(dest_config_folder)
            os.copydir(src_config_folder, dest_config_folder)
            cprint("${green}[deploy]: Config directory copied to output successfully!")
        end
		
		-- Copy the .dll and .pdb into each game's SKSE\Plugins folder after every build.
        -- Use forward slashes (or doubled backslashes) in these paths.
        local deploy_folders = {
			"C:/Program Files (x86)/Steam/steamapps/common/Skyrim Special Edition AE 1-7-104/Data/SKSE/Plugins",
			"C:/Program Files (x86)/Steam/steamapps/common/Skyrim Special Edition SE 1-5-97/Data/SKSE/Plugins",
			"C:/MODS/My Mods/DbMiscFunctions/DbMiscFunctions/Releases/DbMiscFunctions/SKSE/Plugins"
        }

        local dll = target:targetfile()
        local pdb = target:symbolfile()

        for _, folder in ipairs(deploy_folders) do
            -- Skip a game folder that doesn't exist, e.g. on another PC
            local data_folder = path.directory(path.directory(folder))
            if os.isdir(data_folder) then
                os.mkdir(folder)
                os.cp(dll, folder)
                if pdb and os.isfile(pdb) then
                    os.cp(pdb, folder)
                end
                cprint("${green}[deploy]: copied %s to %s", path.filename(dll), folder)
            else
                cprint("${yellow}[deploy]: skipped, folder not found: %s", data_folder)
            end
        end
    end)
	