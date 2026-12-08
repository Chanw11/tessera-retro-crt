# Retro CRT for Tessera

An on-device screensaver collection for the **Guition ESP32-S3-4848S040** 4-inch, 480 × 480 touchscreen. The plugin draws while Tessera is in standby. A tap wakes the usual Home Assistant dashboard.

![Frames rendered by Retro CRT showing an oscilloscope, Relay Desk and a 3D brick maze](store.png)

## This project is 100% vibecoded

## Set up


1. In Tessera Screen Manager, open the Guition screen's **Plugins** tab. Select **Add with a link → Test a branch**. Enter `https://github.com/Chanw11/tessera-retro-crt` and branch `main`. Choose the Guition, add the plugin as a test and install it from the build tray. Tessera rebuilds and updates that screen's firmware. Use a Tessera version with plugin API 0.29 or later and a build environment with ESPHome 2026.11.1 or later. [Tessera plugin installation](https://tessera-maxgramser.on-forge.com/docs/plugins#add-with-a-link)
2. Open **Screen settings → Standby & night**. Turn on **Auto standby** and **Show in standby**, and set **Standby brightness** above 0%. In the screensaver's **Clock** step, set **Face → Retro CRT**. Move Clock above Music, Camera and Photos if you want Retro CRT to take priority. [Tessera standby settings](https://tessera-maxgramser.on-forge.com/docs/screensaver)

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

## Credits

The original ESP32 CRT Monitor graphics and several VGA animations were written by chrismaddahl. The Tessera adapter and new scenes are maintained by Chanw11. See [Attribution](ATTRIBUTION.md) and the [MIT license](LICENSE).
