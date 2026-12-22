# Light guns are numbered by the controllers' rule

- **Decided:** gun 1 and gun 2 follow the rule the controllers follow,
  with the controllers' own code (`players::Seats`, two seats). Outside a
  game the numbers close up, so the guns plugged in are 1 and 2 in the
  order they came and a lone gun is gun 1. During a game a gun that goes
  keeps its number while the other is in, and gets it back when it returns;
  with both gone, the first back is gun 1. A swap is refused in a game,
  holds while both stay plugged in, and like a pad's is not kept across a
  restart: guns found together as the console starts are numbered by their
  USB ports. A gun back at its port within 3 seconds was never away, in a
  game or not.
- **Date:** 2026-11-28
- **Why:** each gun kept its number by its USB port for as long as the
  console ran, and the order was saved for the next start. After a swap,
  with only the other gun plugged in, the lone gun was gun 2 and did nothing
  in a one-player game (MMagTech at the TV). One rule for every controller
  means a gun behaves as a pad does, and a saved order is something no pad
  has. The 3 seconds are for a drop, not a player: a gun's own USB hub can
  leave the bus for 0.35 s, as when a plug moves in another front port
  (measured on the reference console the same day), and without them two
  players' guns would swap numbers in the menus. A game starting settles a
  gun still away, so one unplugged just before it does not keep its number
  through it.
- **Numbers:** #575, "Sinden light guns: plug in and play gun games
  (waiting on the guns)".
- **Replaces:** none; the numbering by USB port and the saved order
  (`lightgun_order`) built with #575 had no file.
