// `--wii-board-test` (wiiboard.h, dolphinprep.h): a board told from a Remote by
// its name, when one left on is switched off, and Dolphin's board slot turned on
// and off in its file with the rest of the file kept. No board, no Bluetooth.

#include <chrono>
#include <cstdio>

#include "dolphinprep.h"
#include "wiiboard.h"

namespace wiiboard {

int test() {
    int failures = 0;
    auto check = [&](bool ok, const char* what) {
        std::printf("  %s  %s\n", ok ? "ok  " : "FAIL", what);
        if (!ok) ++failures;
    };
    using std::chrono::minutes;
    using std::chrono::seconds;
    using Names = std::vector<std::string>;

    check(isName("Nintendo RVL-WBC-01"), "a Balance Board's name is a board's");
    check(!isName("Nintendo RVL-CNT-01") && !isName("Nintendo RVL-CNT-01-TR") && !isName(""),
          "a Remote's name, a Remote Plus's and no name are not");

    const auto t0 = std::chrono::steady_clock::time_point{} + std::chrono::hours(1);
    const std::string board = "00:11:22:AA:BB:CC", lower = "00:11:22:aa:bb:cc";
    wiiremote::Paired p;
    p.address = board;
    setPaired({p});
    check(anyPaired() && !known()[0].connected, "a paired board that is off reads off");
    check(follow({lower}, false, t0).empty() && known()[0].connected,
          "on, it reads on, whichever case its address is in");
    check(follow({lower}, false, t0 + minutes(5) - seconds(1)).empty(), "not switched off before five minutes");
    check(follow({lower}, false, t0 + minutes(5)) == Names{lower}, "switched off at five minutes");
    check(follow({lower}, false, t0 + minutes(6)).empty(), "and asked once");
    check(follow({}, false, t0 + minutes(7)).empty() && !known()[0].connected, "off, it reads off");
    check(follow({lower}, false, t0 + minutes(8)).empty(), "back on, its time starts again");
    check(follow({lower}, true, t0 + minutes(60)).empty(), "never switched off here in a Wii game");
    check(follow({lower}, false, t0 + minutes(64)).empty(), "its time starts again as the game ends");
    check(follow({lower}, false, t0 + minutes(65)) == Names{lower}, "and runs out five minutes after");
    follow({}, false, t0 + minutes(66));
    setPaired({});
    check(!anyPaired() && known().empty(), "removed, there is none");

    check(stillWaits(true, 0) && stillWaits(true, 599), "a starting game is shown no board for ten seconds");
    check(!stillWaits(true, 600), "then it is");
    check(!stillWaits(false, 0), "and it waits for no game that did not start or has ended");

    const std::string on = "[BalanceBoard]\nSource = 2\n", off = "[BalanceBoard]\nSource = 0\n";
    check(withBoardSlot("", true) == on, "no file yet: the board's slot and nothing else");
    check(withBoardSlot("", false).empty(), "no board and no file: nothing written");
    const std::string remote = "[Wiimote1]\nSource = 1\nDevice = libretro/0/RetroPad\n";
    check(withBoardSlot(remote, false) == remote, "no board: a file that never had one is left as it is");
    check(withBoardSlot(remote, true) == remote + on, "a board: added after what is there, Remote 1's slot untouched");
    check(withBoardSlot(remote + on, false) == remote + off, "its board removed: the slot off again");
    check(withBoardSlot("[BalanceBoard]\nButtons/A = x\n[Wiimote2]\nSource = 1\n", true) ==
              "[BalanceBoard]\nSource = 2\nButtons/A = x\n[Wiimote2]\nSource = 1\n",
          "a section Dolphin wrote keeps its own lines");
    check(withBoardSlot(withBoardSlot(remote, true), true) == remote + on, "asked twice, written once");
    std::printf("%s\n", failures ? "FAILED" : "all passed");
    return failures ? 1 : 0;
}

}  // namespace wiiboard
