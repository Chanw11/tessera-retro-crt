# Retro CRT for Tessera

22 animated screensavers for the **Guition ESP32-S3-4848S040** 4-inch display. Choose a favorite, play a custom list or rotate through the collection. Everything renders on the screen. One tap wakes the dashboard.

![Frames from Retro CRT showing the brick maze, neon spirograph and 3D pipes](store.png)

## Install or update

- **Already testing the main branch?** Open the screen's **Plugins** tab, choose the Retro CRT update and install the pending build. Check that it says **0.2.0**. If the branch still shows 0.1.0, check that the new files have been committed to main.
- **First install?** Open the screen's **Plugins → Add with a link → Test a branch**. Use [https://github.com/Chanw11/tessera-retro-crt](https://github.com/Chanw11/tessera-retro-crt), branch `main`. Select the Guition, add the test and install it from the build tray. [Tessera installation guide](https://tessera-maxgramser.on-forge.com/docs/plugins#add-with-a-link)
- For a local build, put the plugin in Home Assistant's `config/tessera-plugins/retro_crt` and use **Test a folder** with `retro_crt`. The plugin requires Tessera plugin API 0.29 or later and ESPHome 2026.11.1 or later.

## Set up the new row

In 0.2.0 Retro CRT gets its own row. If you used 0.1.0, set Clock back to a built-in face and reselect any favorites you want to keep. The old two lists do not transfer.

1. After the screen reconnects, open **Screen settings → Standby & night**. Enable **Auto standby**, turn on **Show in standby** and keep the standby brightness above 0%.
2. On **Screensaver**, choose **Add from plugins → Retro CRT**.
3. Click **Choose an entity** and select **Sun** (`sun.sun`) or a weather entity. Tessera requires a source for a separate step. This supplies the small sky icon in Relay Desk and CRT clock. If the source later reports unavailable, the icon disappears and the animations continue.
4. Keep Retro CRT enabled and move it **above Clock**. Drag it to the top if it should take priority over music, photos and the camera. Tessera uses the first available step. [Tessera screensaver guide](https://tessera-maxgramser.on-forge.com/docs/screensaver#steps-from-plugins)
5. For an immediate rotation test, leave **Screensavers** empty, choose **In order**, and set **Time per scene** to 10 seconds. Enter standby. You should see the maze, pipes, then geometric trails. Let it play or tap once to wake.

## Playback

The main controls are **Screensavers**, **Playback**, **Time per scene** and **Resume after waking**. Open **CRT effects and frame rate** for the rest.

| Control | Behavior |
|---|---|
| Screensavers | Leave empty to play all 22. Add up to 16 favorites in any combination using one picker. Drag to reorder. Remove the last pick to restore all. |
| In order | Starts with the first pick, loops after the last. One pick plays continuously. |
| Shuffle | Plays each scene once per round and avoids a repeat at the boundary when there is more than one scene. |
| First only | Stays on the first pick, or the maze with an empty list. |
| Time per scene | 10–600 seconds, default 60. Includes the transition. Applies when rotating two or more scenes. |
| Resume after waking | Keeps the playlist position, shuffle order and remaining time while the dashboard is awake. The animation itself starts fresh. A reboot or changes to the list, playback mode or interval start a new round. |
| CRT transition | Briefly collapses to a beam at each switch. Turn off for a straight cut. |
| Scanlines and flicker | Apply to all scenes. Defaults are 15% scanlines and no flicker. |
| Monochrome color and afterglow | Green, amber or white for the CRT scenes, with optional persistence on moving traces. |
| Frame rate limit | 10–30 fps, default 20. Actual speed depends on the scene and screen load. Try 15 if motion stutters. |

## Collection

- **3D brick maze** explores branching passages with red brick, a blue ceiling and a tiled floor. **3D pipes** builds glossy, jointed pipes inside the display.
- **Geometric trails**, **Neon spirograph**, **Prism ribbons**, **Kaleidoscope** and **Polygon vortex** draw moving patterns in shifting colors.
- **Relay Desk** is an animated desktop with a tiny sound visualizer. **Flying kettles and toast**, **VGA fire**, **VGA plasma**, **Color tunnel** and **Lava lamp** round out the color scenes.
- **Matrix rain**, **CRT clock**, **Retro terminal**, **Starfield**, **Conway's Game of Life**, **Oscilloscope**, **Automatic Pong**, **Automatic Snake** and **BIOS boot** use the monochrome palette. The terminal and boot sequence are simulations.

## Testing and troubleshooting

- If the normal clock appears, check the Retro CRT row's entity and order. If the screen goes dark, check both **Standby brightness** and **Night brightness**. The screen controls these independently of the playlist.
- To stop the animations, switch off the Retro CRT row. To remove the code, remove the plugin and install the resulting build.
- On a computer with a C++17 compiler, run `sh tests/run.sh` to test rotation, timer rollover, resume, shuffle, pipe bounds and motion in every scene. Add `--long` to run the 600-second interval for every scene in simulated time. Firmware compilation and a physical wake test are separate checks.

See [Attribution](ATTRIBUTION.md) and the [MIT license](LICENSE).
