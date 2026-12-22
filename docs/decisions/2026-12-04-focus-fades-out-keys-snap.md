# What focus leaves fades out; keys snap

- **Decided:** the button, row, pill or card that focus moves off fades back over the focus time on every screen, through one helper (`design::LeftFocus`, motion.h), and the top bar's pills and Home's "Press A" prompt ease both ways. Keys are the one exception: the PIN pad's and the keyboard's snap on and off. The top bar's selected pill, where you are after L1 or R1, is white 40%, up from 30%, under focus's 55%.
- **Date:** 2026-12-04
- **Why:** each list drew only the focused item with its focus animation, which starts again at every move, so the one you left dropped in one frame while the new one eased in; Settings alone faded it out. MMagTech judged the difference subtle and kept it for consistency, one pattern every list shares. Keys snap because you hop round a pad quickly and a key still half lit read as where you were. At 30%, less in Dark, the selected pill could not be seen from the sofa; 40% still reads as second to focus.
- **Numbers:** none, decided at the TV.
- **Replaces:** none; it adds to Settings' fade-out of the row left, from earlier on 2026-12-04.
