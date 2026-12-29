# A focused tile grows as it is, words included

- **Decided:** a tile or cover that grows on focus is the same tile, bigger: its words are laid out once at the resting size and drawn with the zoom, never laid out again at the grown size. While it grows, the letters are made once at the focused size and shrunk (`TextRenderer::drawZoomed`); at rest and once it is up they are made at their real size. Applies to the Library's tiles and a made-up cover's name on Home, in a grid and in Search.
- **Date:** 2026-12-15
- **Why:** laid out at the grown size, "Master System" jumped from two lines to one partway through focus and the game count moved up (MMagTech: "it should look exactly as it was before you went on it, just bigger"). Made fresh at each size, letters step through whole pixel sizes and their shapes and spacing change at each step, which showed on the TV as a flicker; stretching the drawn tile instead would blur text on a 4K panel (text.h). Shrinking by at most the focus zoom stays sharp, and was judged on the TV.
- **Numbers:** none, decided at the TV.
- **Replaces:** none.
