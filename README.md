# Second Reality — 4K Unreal Engine 5.8 Remake

A faithful 4K Unreal Engine 5.8 C++ & Vulkan remake of Future Crew's legendary 1993 PC demoscene masterpiece **Second Reality**, built for Linux.

## Branches
- **`AIs-first-attempt`** — Initial complete working Unreal Engine 5.8 port & 4K Linux Shipping build. Somewhat amusing and enlightening if you want to see the slop.
- **`main`** — Ongoing refinements (exact audio-visual timing sync, horizon-growing Praxis shockwave explosion, high-resolution bitmap & text restoration, and scene-by-scene visual polish).

## Features
- **Authentic Music**: Decrypted directly from Future Crew's public-domain `MUSIC0.S3M` and `MUSIC1.S3M` (Skaven & Purple Motion) and rendered at 48 kHz stereo via `libopenmpt` with sample-accurate streaming playback and real-time beat/bass energy analysis.
- **Original 3D Geometry & Animations**: Parses Future Crew's actual 1993 `U2A` (space fleet attack) and `U2E` (57-object 3D vector city flythrough) binary meshes and camera keyframes into Unreal Engine 5.8 PBR meshes with smooth frame interpolation.
- **All 21 Classic Parts in Native 4K**: Alku intro & scrolling horizon, U2A 3D fleet, PAM Praxis explosion, Second Reality title, Glenz translucent 3D crystals, Tunneli 3D neon dot tunnel, Techno moire & kaleidoscope, Panic curtain fakeout, Forest mountain scroller, Chromatic crystal magnifying Lens, Infinite 4K Rotozoomer, HDR Plasma, 3D Plasma Cube, Mini Vector Balls, Water mirror spheres & flaming sword reflection, Comanche 3D sinus landscape, Ice Kingdom Jelly drop, U2E 3D City, Future Crew hex nuts finale, all 21 authentic Credit cards, and the complete 380-line Assembly '93 End Scroller.

## Running the Packaged Linux Build
```bash
./run_second_reality_4k.sh
```

### Controls
- `Space` — Pause / Resume
- `Right` / `Left` (or `N` / `P`) — Next / Previous scene
- `H` — Toggle on-screen HUD
- `R` — Restart from 00:00
- `F11` — Toggle Fullscreen / Windowed
- `Esc` — Quit

## License
Original Second Reality source code, graphics, 3D data, and S3M music by Future Crew (1993) were released into the public domain ([Unlicense](https://github.com/mtuomi/SecondReality)).
