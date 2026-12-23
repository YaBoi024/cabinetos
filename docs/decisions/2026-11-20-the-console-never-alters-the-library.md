# The console changes a person's own data, never the library

- **Decided:** The console asks RomM for no write access to games, platforms or firmware (`kScopes`, `frontend/src/romm_pairing.cpp`), and never for `me.write`, which would let it mint tokens and approve pairings. It never lends one person's sign-in to another's play. A design that writes a game's details to RomM is out.
- **Date:** 2026-11-20
- **Why:** Most people on a shared console are regular RomM accounts; a library change made during their play would be someone who is not an admin altering games.
- **Numbers:** none; see also romm-converts-saves and romm-owns-management.
- **Replaces:** none.
