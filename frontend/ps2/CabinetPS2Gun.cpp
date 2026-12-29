// The light gun's half of CabinetOS's host layer for PCSX2: a Sinden gun as
// the PlayStation 2's GunCon 2 (#575). The frontend says which games are gun
// games (CabinetPS2::IsGunGame), which USB ports hold a gun as a game starts
// (Config::gun), when one comes mid-game (PlugGun) and each gun's state once a
// frame (SetGun); this file hands that to PCSX2's own GunCon 2 on its CPU
// thread, between frames, as CabinetPS2Pad.cpp hands it the pads.
//
// WHAT PCSX2's GUNCON 2 IS, at our pin (pcsx2/USB/usb-lightgun/guncon2.cpp):
// a USB device, `Type = guncon2` in the section `USB1` or `USB2`. It is aimed
// by one of two things, chosen per port: the host's one pointer, which both
// ports would share, or four half axes of its own (RelativeLeft, Right, Up,
// Down) whenever a key of that name exists for the port. So each port with a
// gun gets the four keys, with nothing bound to them, and its aim is set
// through USB::SetDeviceBindValue: two guns, two aims. PCSX2 then takes the
// aim as a place in its window, finds it on the picture it drew there
// (GSTranslateWindowToDisplayCoordinates, which knows the bars beside a 4:3
// picture), and scales it to the game's own numbers from its table of GunCon
// 2 games by disc code. Off the picture the gun reports 0,0, which is how a
// real GunCon 2 says it sees no screen.
//
// THE AIM ARRIVES AS A PLACE ON PCSX2's PICTURE, 0 to 1 across and down, as
// the console works it out for every emulator (frontend/src/lightgun.h,
// onPicture). Here it goes back into PCSX2's window through where PCSX2 put
// the picture, which PCSX2 itself answers: two calls of its own translation,
// at the window's middle and a step from it, give the picture's size and
// place, so nothing of PCSX2's layout rule is copied here.
//
// THE BUTTONS (#575 rule 10, and lightgun.h): the trigger is the GunCon's
// trigger; off the picture it is PCSX2's ShootOffscreen instead, the trigger
// with a 0,0 report, so a game that reloads on a shot off the screen does so
// whatever the picture's shape. The pump and the front left button are A, the
// front right button B, the rear left Start, and the D-pad the GunCon's own
// D-pad. THE REAR RIGHT BUTTON IS PCSX2's CALIBRATION SHOT, not Select: Time
// Crisis II, 3 and Crisis Zone, Ninja Assault, Dino Stalker and Dead Aim open
// a GunCon 2 calibration at start-up ("Aim and shoot the center crosshair",
// their US manuals), which waits for the gun to see a black frame after the
// shot. A shot of PCSX2's never does: its GunCon reports where it aims. Its
// calibration shot fires, then reports 0,0 for a moment, as the real gun did
// over the black frame (guncon2.cpp), and is the only way past that screen
// (measured headless with Time Crisis II on 2026-11-28: the trigger, A and
// Start leave it where it is, the calibration shot passes it with the sight
// on the centre). Select does nothing in those games' manuals but skip Dino
// Stalker's demos. The GunCon's C has no gun button. Bind numbers are looked
// up by PCSX2's own names for them, so a pin that renumbers them changes
// nothing here, and one that renames one is said in the log.
//
// NO CROSSHAIR (docs/decisions/2026-11-28-no-crosshair-in-light-gun-games.md):
// PCSX2 draws one only for a port given a cursor image (`guncon2_cursor_path`),
// and the settings layer is cleared before every game, so none is.

#include "CabinetPS2Gun.h"

#include "CabinetPS2Host.h"

#include <array>
#include <atomic>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <string_view>

#include "common/SettingsInterface.h"

#include "pcsx2/PrecompiledHeader.h"
#include "pcsx2/GS/GS.h"
#include "pcsx2/Host.h"
#include "pcsx2/ImGui/ImGuiManager.h"
#include "pcsx2/USB/USB.h"
#include "pcsx2/VMManager.h"

namespace
{
	// PCSX2's GunCon 2 TABLE, ITS OWN LIST OF GAMES THAT TAKE ONE: every disc
	// code in guncon2.cpp's s_game_config at our pin, written by compile.sh
	// into the build folder from the source being built. One quoted code per
	// line.
	constexpr const char* kGunGames[] = {
#include "CabinetPS2GunGames.inc"
	};

	constexpr const char* kDevice = "guncon2";

	// What the frontend last handed over, and which ports hold a GunCon 2.
	// The frontend writes whenever it likes; the CPU thread reads between
	// frames.
	std::mutex s_lock;
	CabinetPS2::Gun s_guns[2];
	bool s_in_port[2] = {false, false};
	std::atomic<unsigned> s_plug{0};

	// Where PCSX2 drew its picture in its window, as a share of the window,
	// from the CPU thread's last look; valid false while it has drawn none.
	bool s_picture_valid = false;
	float s_picture[4] = {0, 0, 0, 0};

	// PCSX2's bind numbers, by its names for them (guncon2.cpp, Bindings).
	enum Bind
	{
		kTrigger,
		kOffscreen,
		kA,
		kB,
		kStart,
		kCalibrate,
		kUp,
		kDown,
		kLeft,
		kRight,
		kRelLeft,
		kRelRight,
		kRelUp,
		kRelDown,
		kBinds
	};
	constexpr const char* kBindNames[kBinds] = {"Trigger", "ShootOffscreen", "A", "B", "Start",
		"Recalibrate", "Up", "Down", "Left", "Right", "RelativeLeft", "RelativeRight", "RelativeUp",
		"RelativeDown"};
	// -1 for a name PCSX2 no longer has.
	std::array<int, kBinds> s_bind{};
	bool s_binds_known = false;

	void LearnBinds()
	{
		if (s_binds_known)
			return;
		s_binds_known = true;
		for (int i = 0; i < kBinds; i++)
		{
			s_bind[i] = -1;
			for (const InputBindingInfo& bi : USB::GetDeviceBindings(kDevice, 0))
				if (bi.name && std::strcmp(bi.name, kBindNames[i]) == 0)
					s_bind[i] = static_cast<int>(bi.bind_index);
			if (s_bind[i] < 0)
				std::fprintf(stderr, "[ps2] PCSX2's GunCon 2 has no input named %s\n", kBindNames[i]);
		}
	}

	void Set(u32 port, Bind b, float value)
	{
		if (s_bind[b] >= 0)
			USB::SetDeviceBindValue(port, static_cast<u32>(s_bind[b]), value);
	}

	void WriteGun(SettingsInterface& si, u32 port)
	{
		const std::string section = USB::GetConfigSection(static_cast<int>(port));
		USB::SetConfigDevice(si, port, kDevice);
		// Their presence is what matters (guncon2.cpp, has_relative_binds);
		// empty, they bind nothing of PCSX2's input, which is off anyway.
		for (const char* key : {"RelativeLeft", "RelativeRight", "RelativeUp", "RelativeDown"})
			si.SetStringValue(section.c_str(), USB::GetConfigSubKey(kDevice, key).c_str(), "");
	}

	// Where PCSX2 put its picture in its window, in the window's pixels, from
	// its own translation of two places in the window to places on the
	// picture: the middle, which is always on it, and a step from there.
	bool PictureInWindow(float window_w, float window_h, float* x, float* y, float* w, float* h)
	{
		if (window_w <= 0.0f || window_h <= 0.0f)
			return false;
		constexpr float kStep = 32.0f;
		const float cx = window_w * 0.5f, cy = window_h * 0.5f;
		float ax, ay, bx, by;
		GSTranslateWindowToDisplayCoordinates(cx, cy, &ax, &ay);
		GSTranslateWindowToDisplayCoordinates(cx + kStep, cy + kStep, &bx, &by);
		if (ax < 0.0f || ay < 0.0f || bx <= ax || by <= ay)
			return false;
		*w = kStep / (bx - ax);
		*h = kStep / (by - ay);
		*x = cx - ax * *w;
		*y = cy - ay * *h;
		return true;
	}

	// A share of the window, 0 to 1, as PCSX2's two half axes for one
	// direction: the low half on `low`, the high half on `high`, each 0 to 1,
	// the middle both 0 (guncon2.cpp, GetAbsolutePositionFromRelativeAxes).
	void SetAxis(u32 port, Bind low, Bind high, float share)
	{
		share = share < 0.0f ? 0.0f : share > 1.0f ? 1.0f : share;
		Set(port, low, share < 0.5f ? 1.0f - 2.0f * share : 0.0f);
		Set(port, high, share > 0.5f ? 2.0f * share - 1.0f : 0.0f);
	}
} // namespace

bool CabinetPS2::IsGunGame(const std::string& serial)
{
	if (serial.empty())
		return false;
	for (const char* code : kGunGames)
		if (serial == code)
			return true;
	return false;
}

void CabinetPS2::SetGun(unsigned port, const Gun& gun)
{
	if (port >= 2)
		return;
	std::lock_guard<std::mutex> lock(s_lock);
	s_guns[port] = gun;
}

void CabinetPS2::PlugGun(unsigned port)
{
	if (port < 2)
		s_plug.fetch_or(1u << port);
}

bool CabinetPS2::GunPicture(float* x, float* y, float* w, float* h)
{
	std::lock_guard<std::mutex> lock(s_lock);
	if (!s_picture_valid)
		return false;
	*x = s_picture[0];
	*y = s_picture[1];
	*w = s_picture[2];
	*h = s_picture[3];
	return true;
}

void CabinetPS2::PutGunsInPorts(SettingsInterface& si, const bool gun[2])
{
	s_plug.store(0);
	std::lock_guard<std::mutex> lock(s_lock);
	s_picture_valid = false;
	for (u32 port = 0; port < 2; port++)
	{
		// Nothing held over from the last game's gun.
		s_guns[port] = Gun{};
		s_in_port[port] = gun[port];
		if (!gun[port])
			continue;
		WriteGun(si, port);
		std::fprintf(stderr, "[ps2] USB port %u holds a GunCon 2\n", port + 1);
	}
}

void CabinetPS2::ApplyGuns()
{
	// A GUN THAT CAME MID-GAME: its port is given a GunCon 2 now, as a
	// GunCon 2 plugged into a running PlayStation 2 is found. PCSX2 makes the
	// device when a port's type changes (USB::CheckForConfigChanges, from
	// ApplySettings), which takes the settings lock itself.
	if (const unsigned plug = s_plug.exchange(0))
	{
		bool changed = false;
		{
			auto settings = Host::GetSettingsLock();
			SettingsInterface* si = Host::Internal::GetBaseSettingsLayer();
			std::lock_guard<std::mutex> lock(s_lock);
			for (u32 port = 0; port < 2 && si; port++)
			{
				if (!(plug & (1u << port)) || s_in_port[port])
					continue;
				WriteGun(*si, port);
				s_in_port[port] = true;
				changed = true;
				std::fprintf(stderr, "[ps2] a gun came: USB port %u holds a GunCon 2\n", port + 1);
			}
		}
		if (changed)
			VMManager::ApplySettings();
	}

	Gun guns[2];
	bool in_port[2];
	{
		std::lock_guard<std::mutex> lock(s_lock);
		for (u32 port = 0; port < 2; port++)
		{
			guns[port] = s_guns[port];
			in_port[port] = s_in_port[port];
		}
	}
	if (!in_port[0] && !in_port[1])
		return;
	LearnBinds();

	// The window PCSX2 takes the aim in, and where its picture is in it.
	const float window_w = ImGuiManager::GetWindowWidth();
	const float window_h = ImGuiManager::GetWindowHeight();
	float px = 0, py = 0, pw = 0, ph = 0;
	const bool picture = PictureInWindow(window_w, window_h, &px, &py, &pw, &ph);
	{
		std::lock_guard<std::mutex> lock(s_lock);
		s_picture_valid = picture;
		if (picture)
		{
			s_picture[0] = px / window_w;
			s_picture[1] = py / window_h;
			s_picture[2] = pw / window_w;
			s_picture[3] = ph / window_h;
		}
	}

	for (u32 port = 0; port < 2; port++)
	{
		if (!in_port[port])
			continue;
		const Gun& g = guns[port];
		// A gun that went keeps its port, off the picture with nothing
		// pressed, until it comes back (#575 rule 6).
		const bool on = g.present && g.onPicture && picture;
		// Off the picture: the window's corner, which is in a bar beside or
		// above any picture narrower or flatter than the window.
		SetAxis(port, kRelLeft, kRelRight, on ? (px + g.x * pw) / window_w : 0.0f);
		SetAxis(port, kRelUp, kRelDown, on ? (py + g.y * ph) / window_h : 0.0f);

		const auto down = [&](uint32_t b) { return g.present && (g.buttons & b) ? 1.0f : 0.0f; };
		const float trigger = down(kGunTrigger);
		Set(port, kTrigger, on ? trigger : 0.0f);
		Set(port, kOffscreen, on ? 0.0f : trigger);
		Set(port, kA, down(kGunSecond));
		Set(port, kB, down(kGunThird));
		Set(port, kStart, down(kGunStart));
		Set(port, kCalibrate, down(kGunCoin));
		Set(port, kUp, down(kGunUp));
		Set(port, kDown, down(kGunDown));
		Set(port, kLeft, down(kGunLeft));
		Set(port, kRight, down(kGunRight));
	}
}
