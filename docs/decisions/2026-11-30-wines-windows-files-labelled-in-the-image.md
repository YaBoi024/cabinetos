# Wine's Windows files carry a label of their own in the image

- **Decided:** The image labels GE-Proton's Windows files, the files in the folders named `i386-windows` and `x86_64-windows` under its `lib/wine` (Wine's own, DXVK's and vkd3d-proton's), `textrel_shlib_t`, by a file context rule written in `build_files/install-windowsarcadeloader.sh`. Nothing else in the image is relabelled, no SELinux permission is added, and Wine is not copied out of the image: every console builds its Windows setup from the Wine in `/usr`.
- **Date:** 2026-11-30
- **Why:** Wine fixes a Windows file's addresses in place as it loads it, which SELinux calls execmod. A file in the image's composefs `/usr` is checked a second time with the mount's credentials, `kernel_t`, which the image's policy lets do execmod on `textrel_shlib_t` and not on `lib_t`, `/usr/lib`'s label; so no 32-bit Windows file loaded and no console could build a Windows setup. The other way, copying Wine into each console's own storage at its first Windows setup, worked too but costs 1.6 GB on every console that plays a Windows game and must be copied again whenever the image's Wine changes. Letting `kernel_t` do execmod on `lib_t` was never an option: it would let any file in `/usr` be loaded that way.
- **Numbers:** #772, "Windows Arcade: a console with no Windows setup can't build one".
- **Replaces:** none.
