# Light-gun games are drawn flat

- **Decided:** in a light-gun game with a gun in (the condition that puts the
  border up), any screen look that bends the picture is drawn with its curve
  at zero: its scanlines, mask and glow stay, and its bulge and rounded
  corners go. Each look that bends carries the parameters that draw it flat
  beside its definition, so the rule covers every curved look, today's and
  later ones, and names no game. Every other game, and a light-gun game with
  no gun in, is drawn as the chosen look always draws it.
- **Date:** 2026-11-28
- **Why:** the gun's aim is laid on the flat rectangle the picture is drawn
  in, while a curved look bulges the picture inside it, so shots land away
  from where the gun points, pulled toward the middle. Measured at 4K on the
  reference console with its arcade look, crt-geom: up to about 50 px 5% in
  from a corner (Lethal Justice 54 px, Point Blank 51 px), 15 px at the
  middle of the left edge, 3 to 5 px in the middle. Of the looks offered, only
  crt-geom and crt-lottes curve. Bending the aim through each shader's curve
  instead would keep the bulge but copy every curved shader's geometry into
  the console and keep it in step; the plain picture would lose the CRT look
  altogether.
- **Numbers:** #575, "Sinden light guns: plug in and play gun games (waiting
  on the guns)".
- **Replaces:** none.
