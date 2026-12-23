// What Dolphin needs before a GameCube, Wii or Triforce game boots: its
// configuration, a path it will open, one shader cache per console, the Balance
// Board's slot, and a Triforce board's BIOS and patch codes; and the RetroArch cheat files it once
// wrote, removed at start-up. Moved out of main.cpp in the restructure (#398).

#pragma once

#include <string>

void shareDolphinCache(const std::string& saveDir);
void clearDolphinCheats();
std::string dolphinReadablePath(const std::string& romPath, int romId);
void writeDolphinConfig(const std::string& saveDir);
void prepareBalanceBoard(const std::string& saveDir, bool paired);
// WiimoteNew.ini's text with the board's slot on or off, the rest kept.
std::string withBoardSlot(const std::string& ini, bool on);
void prepareTriforce(const std::string& saveDir);
