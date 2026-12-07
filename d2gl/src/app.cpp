/*
	D2GL: Diablo 2 LoD Glide/DDraw to OpenGL Wrapper.
	Copyright (C) 2023  Bayaraa

	This program is free software: you can redistribute it and/or modify
	it under the terms of the GNU General Public License as published by
	the Free Software Foundation, either version 3 of the License, or
	(at your option) any later version.

	This program is distributed in the hope that it will be useful,
	but WITHOUT ANY WARRANTY; without even the implied warranty of
	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
	GNU General Public License for more details.

	You should have received a copy of the GNU General Public License
	along with this program.  If not, see <https://www.gnu.org/licenses/>.
*/

#include "pch.h"
#include "d2/common.h"
#include "helpers.h"
#include "option/ini.h"
#include "win32.h"

namespace d2gl {

D2GLApp App;

enum class VideoMode {
	Unknown,
	Glide,
	DDraw,
	Direct3D,
	Gdi,
};

void checkCompatibilityMode()
{
	char buffer[1024] = { 0 };
	if (GetEnvironmentVariableA("__COMPAT_LAYER", buffer, sizeof(buffer))) {
		std::string compat_str(buffer);
		helpers::strToLower(compat_str);
		if (compat_str.find("win95") != std::string::npos || compat_str.find("win98") != std::string::npos || compat_str.find("nt4sp5") != std::string::npos) {
			MessageBoxA(NULL, "Please disable compatibility mode for game executable and then try to start the game again.", "Compatibility mode detected!", MB_OK | MB_ICONWARNING);
			error_log("Compatibility mode '%s' detected!", buffer);
			exit(1);
		}
	}
}

DWORD RegQueryValueDWORD(HKEY hKey, LPCSTR szSubKey, LPCSTR szValueName, DWORD nDefault)
{
	HKEY phkResult = 0;
	if (RegOpenKeyExA(hKey, szSubKey, 0, KEY_QUERY_VALUE, &phkResult) != ERROR_SUCCESS)
		return nDefault;

	DWORD value = nDefault;
	DWORD type = 0;
	DWORD cbData = sizeof(value);
	if (RegQueryValueExA(phkResult, szValueName, 0, &type, (LPBYTE)&value, &cbData) != ERROR_SUCCESS || type != REG_DWORD)
		value = nDefault;

	RegCloseKey(phkResult);
	return value;
}

static std::vector<std::string> commandLineArguments(const std::string& command_line)
{
	std::vector<std::string> arguments;
	std::string argument;
	bool quoted = false;
	for (const char c : command_line) {
		if (c == '"')
			quoted = !quoted;
		else if ((c == ' ' || c == '\t') && !quoted) {
			if (!argument.empty())
				arguments.push_back(argument);
			argument.clear();
		} else
			argument += c;
	}
	if (!argument.empty())
		arguments.push_back(argument);

	return arguments;
}

static bool hasArgument(const std::string& command_line, const char* name)
{
	const auto arguments = commandLineArguments(command_line);
	return std::find(arguments.begin(), arguments.end(), name) != arguments.end();
}

static VideoMode videoModeFromCommandLine(const std::string& command_line)
{
	VideoMode video_mode = VideoMode::Unknown;
	for (const auto& argument : commandLineArguments(command_line)) {
		if (argument == "-3dfx" || argument == "-glide" || argument == "-opengl")
			video_mode = VideoMode::Glide;
		else if (argument == "-d3d")
			video_mode = VideoMode::Direct3D;
		else if (argument == "-ddraw")
			video_mode = VideoMode::DDraw;
	}

	if (video_mode != VideoMode::Glide && hasArgument(command_line, "-w"))
		return VideoMode::Gdi;

	return video_mode;
}

void dllAttach(HMODULE hmodule)
{
	std::string command_line = GetCommandLineA();
	helpers::strToLower(command_line);

	if (command_line.find("d2vidtst") != std::string::npos) {
		App.video_test = true;
		return;
	}

	static char acPath[MAX_PATH] = { 0 };
	GetModuleFileNameA(hmodule, acPath, sizeof(acPath));
	const char* module_name = strrchr(acPath, '\\');
	module_name = module_name ? module_name + 1 : acPath;
	const bool is_ddraw_dll = !_stricmp(module_name, "ddraw.dll");
	const bool is_glide_dll = !_stricmp(module_name, "glide3x.dll");

	// The renderer the game starts with. The command line decides, as in the game: the last of -3dfx, -glide, -opengl
	// (Glide), -d3d and -ddraw wins, and -w without a Glide switch is GDI. Reign of Shadow's RoS.dll and D2Glide.dll
	// load glide3x.dll in every video mode: hooking the game for Glide while it draws with DirectDraw, Direct3D or GDI
	// broke these modes. Only without a video switch the registry decides, as D2SE writes it there.
	const VideoMode video_mode = videoModeFromCommandLine(command_line);
	switch (video_mode) {
		case VideoMode::Glide: App.api = Api::Glide; break;
		case VideoMode::DDraw: App.api = Api::DDraw; break;
		case VideoMode::Direct3D:
		case VideoMode::Gdi: return;
		case VideoMode::Unknown: {
			const DWORD render = RegQueryValueDWORD(HKEY_CURRENT_USER, "Software\\Blizzard Entertainment\\Diablo II\\VideoConfig", "Render", 3);
			if (render == 3)
				App.api = Api::Glide;
			else if (render == 0)
				App.api = Api::DDraw;
			else
				return; // Direct3D
			break;
		}
	}

	// Only the wrapper of the renderer in use hooks the game
	if ((App.api == Api::Glide && is_ddraw_dll) || (App.api == Api::DDraw && is_glide_dll))
		return;

	if (hasArgument(command_line, "-w")) {
		if (App.api == Api::Glide) {
			MessageBoxA(NULL, "D2GL Glide wrapper is not compatible with \"-w\" flag.\nRemove \"-w\" flag and run game again.", "Unsupported argument detected!", MB_OK | MB_ICONWARNING);
			exit(1);
		}
		return;
	}

	App.log = command_line.find("-log") != std::string::npos;
	App.direct = command_line.find("-direct") != std::string::npos;

	logInit();
	trace_log("Renderer Api: %s", App.api == Api::Glide ? "Glide" : "DDraw");

	auto ini_pos = command_line.find("-config ");
	if (ini_pos != std::string::npos) {
		std::string custom_ini = "";
		for (size_t i = ini_pos + 8; i < command_line.length(); i++) {
			if (command_line.at(i) == ' ')
				break;
			custom_ini += command_line.at(i);
		}
		custom_ini.erase(std::remove(custom_ini.begin(), custom_ini.end(), ' '), custom_ini.end());
		if (custom_ini.length() > 0) {
			App.ini_file = "d2gl_" + custom_ini + ".ini";
			trace_log("Custom config file: %s", App.ini_file.c_str());
		}
	}

	if (helpers::getVersion() == Version::Unknown) {
		MessageBoxA(NULL, "Game version is not supported!", "Unsupported version!", MB_OK | MB_ICONERROR);
		error_log("Game version is not supported!");
		exit(1);
	}
	trace_log("Diablo 2 LoD (%s) version %s detected.", helpers::getLangString().c_str(), helpers::getVersionString().c_str());

	checkCompatibilityMode();
	timeBeginPeriod(1);
	win32::setDPIAwareness();
	App.hmodule = hmodule;

	option::loadIni();
	helpers::loadDlls(App.dlls_early);

	d2::initHooks();
	win32::initHooks();
}

void dllDetach()
{
	if (App.hmodule) {
		win32::destroyHooks();
		d2::destroyHooks();
		timeEndPeriod(1);
		exit(EXIT_SUCCESS);
	}
}

}