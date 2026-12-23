# Every list glides as it scrolls

- **Decided:** a list longer than its window glides a row as focus moves past its end, over the focus's 0.18 s, eased out, and the rows sliding past the window's ends are cut at them. The lists that jumped a whole row at once now glide too: a panel opened over a screen (choice.cpp: Wi-Fi networks, the dark hours, credits, removing an account, changing a disc), Downloads, and first-time setup's lists. Each keeps its first row as before and eases a copy of it (design::Animated), as Settings, the Library, Search, LinkUp and the achievements list already did; no new shared helper, since the primitive is already shared. A list that opens, or whose answers change, starts where it is. First-time setup's list stays where it is while focus is on its buttons; it went back to its top.
- **Date:** 2026-12-05
- **Why:** MMagTech asked which lists scroll smoothly and which jump. An audit of the code found seven that glide and three that jumped, each its own code. He asked whether it was worth doing; the answer was yes, only just: it is polish, cheap, and the Wi-Fi list is the first long list a new player scrolls.
- **Numbers:** none (decided with MMagTech 2026-12-05, after the achievements list's rows were cut at its edges on the same branch).
- **Replaces:** none.
