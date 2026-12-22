// Which of PCSX2's controller slots each player is in, without the multitaps
// and with them, and the pad settings PCSX2 is given for that. The one
// table both sides of the wire go by: the host's pads, guitars, settings and
// motors (CabinetPS2Pad.cpp, CabinetPS2Bridge.cpp, CabinetPS2Host.cpp), and
// the frontend's rumble and its self-test (frontend/src/ps2.cpp). No PCSX2 in
// it, so the frontend can include it.
//
// PCSX2's UNIFIED SLOTS (SIO/Sio.cpp, sioConvertPortAndSlotToPad, at our pin
// v2.8.2): 0 and 1 are ports 1 and 2; 2 to 4 are port 1's multitap B to D; 5
// to 7 are port 2's. Slots 2 to 7 are forced NotConnected while their tap is
// off (PCSX2's Pad::LoadConfig).
//
// - WITHOUT THE TAPS: players 1 and 2 in slots 0 and 1, exactly as before
//   four players (frontend/src/multitap.h). Players 3 and 4 have no slot.
// - WITH THEM, A TAP IN EACH PORT ([Pad] MultitapPort1 and MultitapPort2),
//   AND PLAYERS 2 TO 4 IN BOTH. PlayStation 2 games do not agree on the port:
//   WWE SmackDown! Here Comes the Pain takes four players only from a tap in
//   port 1 (1A to 1D), Def Jam: Fight for NY only from player 1 in port 1
//   and a tap in port 2 (2A to 2C); each hears one player with the other's
//   layout (headless on the A9, 2026-12-04). So player 1 is in 1A, and
//   players 2 to 4 are in 1B to 1D and, the same pad again, in 2A to 2C:
//   slots 2, 3, 4 and their mirrors 1, 5, 6. One rule, no list of games.

#pragma once

#include <string>
#include <vector>

namespace CabinetPS2
{
	constexpr unsigned kPlayers = 4;
	constexpr unsigned kSlots = 8;
	constexpr unsigned kNoSlot = kSlots;

	// How many players the game hears: 2, or 4 with the tap.
	constexpr unsigned PlayerCount(bool multitap)
	{
		return multitap ? 4u : 2u;
	}

	// Player `player`'s unified slot (0 is player 1), or kNoSlot.
	constexpr unsigned SlotOf(unsigned player, bool multitap)
	{
		constexpr unsigned plain[kPlayers] = {0, 1, kNoSlot, kNoSlot};
		constexpr unsigned tapped[kPlayers] = {0, 2, 3, 4};
		return player >= kPlayers ? kNoSlot : multitap ? tapped[player] : plain[player];
	}

	// The second slot the same player is also in, with the taps: players 2 to
	// 4 in port 2's tap as well. kNoSlot for player 1 and without the taps.
	constexpr unsigned MirrorOf(unsigned player, bool multitap)
	{
		constexpr unsigned mirror[kPlayers] = {kNoSlot, 1, 5, 6};
		return player >= kPlayers || !multitap ? kNoSlot : mirror[player];
	}

	// One pad setting: `text` for a string, or `flag` for a boolean.
	struct PadSetting
	{
		std::string section;
		std::string key;
		bool boolean = false;
		std::string text;
		bool flag = false;
	};

	// THE PAD SETTINGS FOR A GAME, laid over PCSX2's defaults, which leave
	// the tap off, slot 0 a DualShock 2 and every other slot NotConnected.
	// Each player's slot, and its mirror, is a DualShock 2 in analog mode, or
	// the guitar when that player holds one (`guitarType`, PCSX2's name for
	// it). With the taps, [Pad] MultitapPort1 and MultitapPort2 are on.
	// Without them, these are the settings of before four players, key for
	// key.
	inline std::vector<PadSetting> PadSettings(
		bool multitap, const bool guitar[kPlayers], const std::string& guitarType)
	{
		std::vector<PadSetting> out;
		auto text = [&out](const std::string& section, const char* key, const std::string& value) {
			PadSetting s;
			s.section = section;
			s.key = key;
			s.text = value;
			out.push_back(s);
		};
		auto flag = [&out](const std::string& section, const char* key, bool value) {
			PadSetting s;
			s.section = section;
			s.key = key;
			s.boolean = true;
			s.flag = value;
			out.push_back(s);
		};
		if (multitap)
		{
			flag("Pad", "MultitapPort1", true);
			flag("Pad", "MultitapPort2", true);
		}
		for (unsigned player = 0; player < PlayerCount(multitap); player++)
		{
			for (const unsigned slot : {SlotOf(player, multitap), MirrorOf(player, multitap)})
			{
				if (slot == kNoSlot)
					continue;
				const std::string section = "Pad" + std::to_string(slot + 1);
				if (guitar[player])
				{
					text(section, "Type", guitarType);
					continue;
				}
				text(section, "Type", "DualShock2");
				flag(section, "AnalogLight", true);
				flag(section, "AnalogAuto", true);
			}
		}
		return out;
	}
} // namespace CabinetPS2
