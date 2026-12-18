# Four players through the adapter during Remote Play too

- **Decided:** the four-player adapter rule holds during a Remote Play stream as it does in the room: three or four players seated as a game starts bring the adapter in, whether their controllers are in the room or on the streaming device. Nothing else in the rule changes. A stream's players are numbered in the order the device's Moonlight app hands its controllers over, which differs from app to app; the console takes that order and does not try to work around it.
- **Date:** 2026-12-17
- **Why:** players who stream to their console asked to play three or four on one device. Remote Play was kept out on 2026-12-04 to keep the change small ("Remote Play untouched"), not for a technical reason: a stream changes only which controllers are the players, and each of four stream controllers reaches its own player through the adapter as one in the room does. One case belongs to streams only: Sunshine keeps a dropped device's controllers until the stream is quit in Moonlight, so a kept one can count as a third player and bring the adapter into a two-player game, as a third controller left on in the room does.
- **Numbers:** the pull request "Remote Play: three or four players through the adapter".
- **Replaces:** "and Remote Play is off" in [four-player-adapters](2026-12-04-four-player-adapters.md).
