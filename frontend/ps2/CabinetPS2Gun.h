// The light gun's half of the host layer (CabinetPS2Gun.cpp), as
// CabinetPS2Host.cpp calls it. Internal to frontend/ps2.

#pragma once

class SettingsInterface;

namespace CabinetPS2
{
	// A GunCon 2 in each USB port `gun` says, for the game about to boot: the
	// port's type and the four keys that give it an aim of its own. On the CPU
	// thread, into the settings layer Run has just cleared, before PCSX2 reads it.
	void PutGunsInPorts(SettingsInterface& si, const bool gun[2]);

	// Hands PCSX2 each gun's aim and buttons, and attaches a GunCon 2 to a port
	// whose gun came mid-game. On PCSX2's CPU thread only, between frames
	// (Host::PumpMessagesOnCPUThread), as the pads are.
	void ApplyGuns();
} // namespace CabinetPS2
