# Retro CRT for Tessera

An on-device screensaver collection for the **Guition ESP32-S3-4848S040** 4-inch, 480 × 480 touchscreen. The plugin draws while Tessera is in standby. A tap wakes the usual Home Assistant dashboard.

![Frames rendered by Retro CRT showing an oscilloscope, Relay Desk and a 3D brick maze](store.png)

## Set up

1. Create an empty public GitHub repository named `tessera-retro-crt` under your account. Upload or push this project's files with `tessera-plugin.yaml`, `plugin.yaml`, `components/` and `translations/` at the repository root. Keep `LICENSE` and `ATTRIBUTION.md` with the code. [Create a GitHub repository](https://github.com/new)
2. In Tessera Screen Manager, open the Guition screen's **Plugins** tab. Select **Add with a link → Test a branch**. Enter `https://github.com/Chanw11/tessera-retro-crt` and branch `main`. Choose the Guition, add the plugin as a test and install it from the build tray. Tessera rebuilds and updates that screen's firmware. Use a Tessera version with plugin API 0.29 or later and a build environment with ESPHome 2026.11.1 or later. [Tessera plugin installation](https://tessera-maxgramser.on-forge.com/docs/plugins#add-with-a-link)
3. Open **Screen settings → Standby & night**. Turn on **Auto standby** and **Show in standby**, and set **Standby brightness** above 0%. In the screensaver's **Clock** step, set **Face → Retro CRT**. Move Clock above Music, Camera and Photos if you want Retro CRT to take priority. [Tessera standby settings](https://tessera-maxgramser.on-forge.com/docs/screensaver)
4. For a first test, pick **Single scene** and add **Matrix rain** or **Relay Desk** to its scene list. Let the screen enter standby, then tap once to check that the dashboard wakes without activating a tile.

For private testing, copy this folder to `config/tessera-plugins/retro_crt` in Home Assistant. In Tessera choose **Add with a link → Test a folder → retro_crt**, then continue from step 3. The GitHub link importer fetches public repositories.

## Playback

| Setting | How it works |
|---|---|
| Single scene | Plays the first pick. With both lists empty it plays Matrix rain. |
| In order | Plays the CRT picks, then the color picks. Drag picks to reorder them within each list. Two empty lists mean all 18 scenes. |
| Shuffle | Shuffles the selected scenes and avoids repeating the last scene at the start of the next shuffle. Two empty lists mean all 18 scenes. |
| Time per scene | 30–600 seconds, with 180 seconds by default. |
| Phosphor | Green, amber or white for monochrome modes. Color scenes keep their palettes. |
| CRT effects | Adjustable scanlines, phosphor afterglow, subtle flicker and a CRT collapse between scenes. |
| Frame rate limit | 10–30 fps, with a 20 fps default. Actual frame rate depends on the screen and the scene. |
| Resume last scene | Starts the same scene again after a wake and return to standby. This setting lasts through standby cycles until the screen restarts. |

**CRT scenes** include Matrix rain, a seven-segment clock, a simulated terminal, Starfield, Conway's Game of Life, Oscilloscope, automatic Pong and Snake, and a simulated BIOS boot. The clock uses Tessera's time and time zone.

**Color scenes** include the faux desktop **Relay Desk**, VGA Fire, Plasma, Geometric Trails, 3D Pipes, Color Tunnel, Lava Lamp, 3D Brick Maze, and Flying Kettles and Toast. The desktop and games play automatically while the screen is idle.

## First hardware test

- Try **Single scene**, then **In order** with a pair of scenes and a 30-second interval. Check for a clean collapse between scenes and a single-tap return from each.
- Try Relay Desk and the heavier scenes, particularly 3D Pipes, Color Tunnel, and the maze. If any feel choppy, try 15 fps and record which scene showed the issue.
- Check repeated standby and wake cycles, night brightness, and dashboard responsiveness. If you hit a build error, export the log from the screen's **Plugins** tab. To turn the saver off, change the Clock face. To uninstall the code, remove Retro CRT in **Plugins** and apply the build.

## Credits

The original ESP32 CRT Monitor graphics and several VGA animations were written by chrismaddahl. The Tessera adapter and new scenes are maintained by Chanw11. See [Attribution](ATTRIBUTION.md) and the [MIT license](LICENSE).
