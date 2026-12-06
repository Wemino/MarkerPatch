<p align="center">
  <img src="assets/MarkerPatch_Logo.png" style="max-width:70%">
</p>

<p align="center">
A patch that fixes various issues and limitations in the PC port of Dead Space 2.
</p>

## How to Install

> [!NOTE]  
> Compatible with all versions of Dead Space 2 (Steam, EA App).
>
> **Download**: [MarkerPatch.zip](https://github.com/Wemino/MarkerPatch/releases/latest/download/MarkerPatch.zip)  
> Extract the contents of the zip file into the game's folder, in the same directory as the `deadspace2.exe` file.

> [!WARNING]
If the game doesn't start on Windows after installing the patch, try updating to the latest Microsoft Visual C++ Redistributable (x86).  
You can download it here: https://aka.ms/vs/17/release/vc_redist.x86.exe

### Steam Deck/Linux Specific Instructions (Windows users can skip this)

DXVK limits the framerate to 60 FPS by default. To increase this limit, add the following to your launch options (example for 120 FPS):  
`DXVK_CONFIG="d3d9.maxFrameRate = 120" %command%`

> [!TIP]
> Locked out of the Steam version by the DRM activation limit? [XTEAther](https://github.com/Wemino/XTEAther) can help restore access to your own copy.

# Features

## Physics Fix

Keeps the physics behaving as they do at 30 FPS at any higher framerate. This fixes dead bodies and severed limbs launching erratically across rooms, and the hair of some characters losing its weight and floating almost horizontally.

## High-Core CPU Fix

Prevents the game from crashing on systems with more than 10 CPU cores. The game's CPU detection code collects information about each core into fixed-size arrays, but these arrays weren't sized to handle more than 10 cores. When more cores are detected, the code overflows these arrays, corrupting memory and causing crashes later during execution. The patch stops the CPU detection loop early to prevent this overflow.

## Thread Affinity Fix

Stops the game from locking its main thread and its render thread to the first CPU core. The game pins both threads to a core number that is never set, so both end up forced onto core 0. They then have to take turns instead of running in parallel, on the core that also handles most of Windows' interrupts, which lowers the framerate and causes stutters.

## Stutter Fixes

Removes several stutters and hitches, mostly while the game loads the next area in the background:
- **Streaming**: The game lets its streaming work use the rest of a 30 FPS frame, stretching frames to 33 ms at high framerates. It's now limited to the actual frame time.
- **Audio**: When the audio of a new area loads, the game waits on the audio mixer several times in a row, freezing a frame for up to 60 ms. The mixer now answers right away, shortening the stutter.
- **Textures**: Textures are only sent to the GPU the first time they're drawn, causing a hitch on the first frame showing a new area. They're now uploaded a few at a time while the area streams in.

## VSync Refresh Rate Fix

Corrects the VSync implementation to use the refresh rate selected in the game's settings instead of locking to 30 FPS. The original implementation ignores your chosen refresh rate and forces 30 FPS when VSync is enabled.

<div align="center">
  <table>
    <tr>
      <td width="50%"><img style="width:100%" src="https://raw.githubusercontent.com/Wemino/MarkerPatch/main/assets/vsyncfix_off.png"></td>
      <td width="50%"><img style="width:100%" src="https://raw.githubusercontent.com/Wemino/MarkerPatch/main/assets/vsyncfix_on.png"></td>
    </tr>
    <tr>
      <td align="center">Vanilla (Locked to 30 FPS)</td>
      <td align="center">MarkerPatch (Uses Selected Rate)</td>
    </tr>
  </table>
</div>

## Automatic Weapon Fire Rate Fix

Stabilizes the fire rate of automatic weapons across all framerates. The game's weapon cooldown system checks more frequently at higher framerates, causing automatic weapons like the Pulse Rifle and Flamethrower to fire progressively faster as FPS increases.

## High Frame Fixes

Fixes several issues that only appear at framerates above 30 FPS:
- **Movement**: At high framerates, Isaac could stop for a moment when turning while moving, as the game recognizes movement from a short history of recent inputs that turning with the mouse fills up in a few milliseconds.
- **Solar Array Elevator**: Fixes the elevator's door becoming stuck in Chapter 7 after a checkpoint is reloaded above 30 FPS, which can leave the player unable to progress. At higher framerates the door's position isn't set correctly before the elevator moves, and this fix sets it properly so the elevator works as intended.
- **Menus**: Makes the menus animate at the same speed at any framerate. The menu lists count their scrolling in frames, and the camera of the menus eases toward the cursor once per frame, so above 30 FPS the save list scrolls almost instantly and the camera jumps to the corners.
- **Explosions**: Explosions that stay active for a moment hit everything in their range on every frame, so above 30 FPS they deal more damage and push bodies harder. This fix keeps those hits at 30 per second, the rate the game was designed around.
- **Effects out of view**: The game stops effects that haven't been drawn for 30 frames, one second at 30 FPS, so above 30 FPS fire, steam and explosions behind the camera stopped after a fraction of a second. This fix counts those frames as time so they keep running for one second.

## Skip Artificial Loading Delay

Removes the artificial minimum duration applied to loading screens. The game holds each loading screen for at least ten seconds even after the level has finished loading, so faster storage never shortens the wait. This fix lets the loading screen end as soon as the actual loading completes.

## Save System Fixes

### Difficulty Reward Tracking
Fixes the tracking of Zealot and Hardcore difficulty completions to properly unlock rewards. 

> **Important**: This fix requires starting a new save with the patch installed. You must keep the patch installed for the entire playthrough for the fix to remain effective.

### Suit ID Conflicts
Resolves item database conflicts where certain DLC suits incorrectly share IDs with other suits:
- **Zealot Suit** was conflicting with the Security Suit.
- **Hacker Suit** was conflicting with the Elite Advanced Suit.

These conflicts would cause one suit to overwrite the other in your inventory, making purchased items disappear.

### String Buffer Overflow Prevention

Prevents crashes that can rarely occur when the game enumerates save files. This happens in two scenarios: when checking for Dead Space 1 saves to grant the DLC bonus for owning the first game, and when listing your Dead Space 2 save files in the load menu. Though these crashes are uncommon, they can be frustrating when they do occur.

## Achievement Support

Adds an in-game achievement overlay that tracks your progress and shows a notification when one is unlocked, using the same achievements as the Xbox 360 and PlayStation 3 versions. Press HOME to open the list at any time.

The key can be changed with `AchievementOverlayKey` in `MarkerPatch.ini`, using its decimal [virtual-key code](https://learn.microsoft.com/en-us/windows/win32/inputdev/virtual-key-codes) (36 = HOME).

<div align="center">
  <table>
    <tr>
      <td width="100%"><img style="width:100%" src="https://raw.githubusercontent.com/Wemino/MarkerPatch/main/assets/achievements_menu.png"></td>
    </tr>
    <tr>
      <td align="center">Achievement List</td>
    </tr>
  </table>
</div>

> **Note**: Can be disabled by setting `AchievementSupport = 0` in `MarkerPatch.ini` if wanted.

## Subtitle Font Scaling

Scales subtitle text appropriately for high resolutions. The game was designed with console limitations in mind and intentionally prevents subtitles from scaling beyond 720p resolution, making them tinier at 1080p and above. This fix removes that limitation and allows proper scaling.

For those who prefer different subtitle sizes, `FontScalingFactor` in `MarkerPatch.ini` allows fine-tuning the subtitle text size to personal preference.

<div align="center">
  <table>
    <tr>
      <td width="50%"><img style="width:100%" src="https://raw.githubusercontent.com/Wemino/MarkerPatch/main/assets/scaling_off.png"></td>
      <td width="50%"><img style="width:100%" src="https://raw.githubusercontent.com/Wemino/MarkerPatch/main/assets/scaling_on.png"></td>
    </tr>
    <tr>
      <td align="center">4K Vanilla</td>
      <td align="center">4K MarkerPatch</td>
    </tr>
  </table>
</div>

## FOV Scaling

Allows adjusting the camera's field of view with `FOVScale` in `MarkerPatch.ini`. Values above 1.0 widen the view and values below 1.0 narrow it.

## Soft Shadow Blur Fix

Restores soft shadow blur intensity at high resolutions. The game applies a fixed number of blur passes to shadows, calibrated for 720p, causing shadows to appear sharp and pixelated at higher resolutions where the same blur covers a smaller portion of the screen. This fix adjusts the blur pass count so shadow edges remain smooth across all resolutions.

<div align="center">
  <table>
    <tr>
      <td width="33%"><img style="width:100%" src="https://raw.githubusercontent.com/Wemino/MarkerPatch/main/assets/shadowblur_720p_vanilla.jpg"></td>
      <td width="33%"><img style="width:100%" src="https://raw.githubusercontent.com/Wemino/MarkerPatch/main/assets/shadowblur_4k_vanilla.jpg"></td>
      <td width="33%"><img style="width:100%" src="https://raw.githubusercontent.com/Wemino/MarkerPatch/main/assets/shadowblur_4k_fix.jpg"></td>
    </tr>
    <tr>
      <td align="center">720p Vanilla</td>
      <td align="center">4K Vanilla</td>
      <td align="center">4K MarkerPatch</td>
    </tr>
  </table>
</div>

## Improved Anti-Aliasing

Makes the in-game Anti-Aliasing option work. The option only controls "EdgeAA", a screen effect that runs when a level effect requests it, so with it enabled the game is still rendered without any anti-aliasing most of the time. The patch replaces it with one of these techniques, selected with `ImprovedAntiAliasingMode` in `MarkerPatch.ini`:

- **FXAA**: Fast edge smoothing, applied to every frame while Anti-Aliasing is enabled in the game's settings.
- **SMAA**: Sharper and more accurate edge smoothing than FXAA ([SMAA](https://github.com/iryoku/smaa) 1x, Ultra preset), applied to every frame while Anti-Aliasing is enabled in the game's settings.
- **SSAA**: Renders the game at a higher resolution and scales it down to the display resolution, which also smooths thin details and shimmering that edge smoothing can't fix. The resolution multiplier is set with `SSAAScale`, 2.0 renders 1920x1080 at 3840x2160 for example. This is very demanding on the GPU.
- **SMAA + SSAA**: SSAA with SMAA applied at the higher resolution before scaling down, which smooths the edges that SSAA alone leaves slightly stepped. SMAA is applied while Anti-Aliasing is enabled in the game's settings, with it disabled only SSAA is used.

## Dynamic Shadow Resolution

Allows increasing the resolution of dynamic shadows when Shadow Quality is set to Very High in-game.

Set `DynamicShadowResolution` higher than 1920 in `MarkerPatch.ini` to enable the override. Higher values improve shadow detail but increase GPU usage.

## Depth of Field Blur Fix

Restores depth of field blur intensity at high resolutions. The game's DOF effect uses a blur radius designed for 720p, causing the effect to appear progressively weaker at higher resolutions and almost vanishing at 4K. This fix scales the blur radius with the screen resolution so the depth of field looks consistent across all resolutions.

<div align="center">
  <table>
    <tr>
      <td width="33%"><img style="width:100%" src="https://raw.githubusercontent.com/Wemino/MarkerPatch/main/assets/dofblur_720p_vanilla.jpg"></td>
      <td width="33%"><img style="width:100%" src="https://raw.githubusercontent.com/Wemino/MarkerPatch/main/assets/dofblur_4k_vanilla.jpg"></td>
      <td width="33%"><img style="width:100%" src="https://raw.githubusercontent.com/Wemino/MarkerPatch/main/assets/dofblur_4k_fix.jpg"></td>
    </tr>
    <tr>
      <td align="center">720p Vanilla</td>
      <td align="center">4K Vanilla</td>
      <td align="center">4K MarkerPatch</td>
    </tr>
  </table>
</div>

## Vertex Normals Fix

Fixes shaders that misread vertex normals. The game stores vertex normals and tangents as unsigned bytes that its shaders convert back into directions, but five vertex shaders in the PC port skip that conversion. Glass reflections come out at skewed angles and repeat across the surface, and the flashlight, mesh particles, motion blur and one more effect shader work with the wrong surface directions. This adds the missing conversion to those shaders so they match the original console appearance.

<div align="center">
  <table>
    <tr>
      <td width="50%"><img style="width:100%" src="https://raw.githubusercontent.com/Wemino/MarkerPatch/main/assets/glassreflection_off.png"></td>
      <td width="50%"><img style="width:100%" src="https://raw.githubusercontent.com/Wemino/MarkerPatch/main/assets/glassreflection_on.png"></td>
    </tr>
    <tr>
      <td align="center">Vanilla</td>
      <td align="center">MarkerPatch</td>
    </tr>
  </table>
</div>

## Flare Occlusion Artifact Fix

Fixes blocky tile-pattern artifacts in lighting and shadow areas that occur on NVIDIA GPUs when flares are enabled while a holographic HUD is present.

<div align="center">
  <table>
    <tr>
      <td width="50%"><img style="width:100%" src="https://raw.githubusercontent.com/Wemino/MarkerPatch/main/assets/flarefix_off.png"></td>
      <td width="50%"><img style="width:100%" src="https://raw.githubusercontent.com/Wemino/MarkerPatch/main/assets/flarefix_on.png"></td>
    </tr>
    <tr>
      <td align="center">Vanilla</td>
      <td align="center">MarkerPatch</td>
    </tr>
  </table>
</div>

## Raw Mouse Input

Implements proper raw mouse input to fix sensitivity issues. This works similarly to the existing "Dead Space 2 Mouse Fix" mod with several improvements:
- Added support for zero-gravity areas. (the original mouse fix didn't work properly in zero-G)
- Sensitivity scaling now matches the in-game sensitivity settings more accurately.
- Does not interfere with controller inputs when switching between mouse and gamepad.

The fix decouples mouse sensitivity from the game's framerate, providing consistent aiming regardless of FPS.

## Extra Mouse Button Binding

Allows the extra mouse buttons (Mouse 4 to Mouse 8) to be assigned to any action in the controls menu. The game only accepts mouse buttons for a few actions and refuses them for all the others, such as reloading, with an "unable to assign that input" message, even though the side buttons make great replacements for keyboard keys.

## Disable Controller Aim Acceleration

Removes the acceleration applied to controller aiming. Normally the camera starts turning slowly and speeds up the longer the stick is held, which makes aiming harder to control. With this option, the turn speed only depends on how far the stick is pushed.

> **Note**: This is an optional feature, disabled by default. Set `DisableControllerAimAcceleration = 1` in `MarkerPatch.ini` to enable it.

## SDL Controller Support

Adds support for PlayStation and Nintendo Switch controllers via SDL3.

### Gyro Aiming

Enables motion-controlled aiming using the controller's gyroscope for supported controllers (DualShock 4, DualSense, Switch Pro Controller).

Enable with `GyroEnabled = 1` in `MarkerPatch.ini`. The gyro direction is set separately from the in-game invert options with `GyroInvertX` and `GyroInvertY`.

> **Note**: If you experience gyro drift, place the controller on a stable surface for a few seconds to calibrate.

## Input Device Filtering

Blocks all DirectInput devices except mouse and keyboard to prevent unwanted camera spinning from devices like racing wheels, flight sticks, and other peripherals. This also removes a slow XInput compatibility check that runs on every connected device during enumeration, significantly improving startup time.

> **Note**: XInput controllers are unaffected and will continue to work normally.

The game initializes various controller and input devices on startup, which can cause the camera to spin uncontrollably when these devices send unintended signals. Additionally, the original code performed an unoptimized XInput compatibility check on every enumerated device, causing noticeable delays during game startup.

## Anisotropic Filtering

Forces anisotropic texture filtering on all textures to improve clarity at oblique viewing angles. The original game already uses anisotropic filtering selectively on specific surfaces where developers determined it had the most visual impact (primarily floors and other large flat surfaces). 

In a [Beyond3D interview](https://beyond3d.com/content/interviews/45/3), a developer explained the approach they took: "I once found an entire room in the game tagged as aniso. Our artists had secretly started using that flag because it looked better. Unfortunately doing an entire room was way too much and we removed it... I've never measured the cost but it doesn't take much to feel its impact on the scene so we only use it on big win items."

This patch overrides the selective approach and applies anisotropic filtering universally to all textures. With modern PC hardware, the performance concerns that led to the original selective implementation are no longer relevant.

Set `MaxAnisotropy` from 2 to 16 (16 recommended) for best results.

<div align="center">
  <table>
    <tr>
      <td width="50%"><img style="width:100%" src="https://raw.githubusercontent.com/Wemino/MarkerPatch/main/assets/aniso_off.png"></td>
      <td width="50%"><img style="width:100%" src="https://raw.githubusercontent.com/Wemino/MarkerPatch/main/assets/aniso_on.png"></td>
    </tr>
    <tr>
      <td align="center">Vanilla (Selective Anisotropic)</td>
      <td align="center">Forced 16x on All Textures</td>
    </tr>
  </table>
</div>

## Disable Online Features

Prevents connection attempts to EA servers at startup and prevents error messages from appearing. Also removes the shop warning that some features might be unavailable due to being disconnected from servers. Since the servers are permanently offline, these messages serve no purpose and only clutter the interface.

<div align="center">
  <table>
    <tr>
      <td width="50%"><img style="width:100%" src="https://raw.githubusercontent.com/Wemino/MarkerPatch/main/assets/offline_1.png"></td>
      <td width="50%"><img style="width:100%" src="https://raw.githubusercontent.com/Wemino/MarkerPatch/main/assets/offline_2.png"></td>
    </tr>
    <tr>
      <td align="center">Boot Error Message (Removed)</td>
      <td align="center">Shop Warning (Removed)</td>
    </tr>
  </table>
</div>

## Entity Persistence

Increases the maximum number of bodies, limbs, and decals that can remain in the environment. The game normally keeps only a limited number of corpses and removes the oldest ones as new enemies are killed, likely a limitation designed for consoles. This patch raises that limit, preventing the immersion-breaking effect of bodies disappearing during combat and giving you adequate time to loot corpses before they're removed.
<div align="center">
  <table>
    <tr>
      <td width="50%"><img style="width:100%" src="https://raw.githubusercontent.com/Wemino/MarkerPatch/main/assets/increasedentity_off.png"></td>
      <td width="50%"><img style="width:100%" src="https://raw.githubusercontent.com/Wemino/MarkerPatch/main/assets/increasedentity_on.png"></td>
    </tr>
    <tr>
      <td align="center">Vanilla (Battle aftermath with few bodies)</td>
      <td align="center">MarkerPatch (All bodies still present)</td>
    </tr>
  </table>
</div>

## Auto Resolution

Automatically sets the game to your screen resolution on first launch instead of defaulting to 1024×768.

## Skip Intro

Bypasses the EA/Visceral Games intro video on launch when `SkipIntro = 1`.

## DLC Management

Control which DLC items appear in the store. Normally, when you reach the first shop, the game automatically floods it with all available DLC items as free purchases, which can be overwhelming and break the intended progression. This patch allows you to selectively enable only the DLC items you want.

Available DLC options (configurable in the `[DLC]` section of `MarkerPatch.ini`):

**Hazard Pack:**
- Hazard Engineering Suit & matching Line Gun.
- Shockpoint Advanced Suit & matching Ripper.
- Triage Security Suit & matching Javelin Gun.

**Martial Law Pack:**
- Bloody Vintage Suit & matching Flamethrower, Force Gun and Javelin Gun.
- EarthGov Security Suit & matching Detonator, Pulse Rifle and Seeker Rifle.

**Supernova Pack:**
- Agility Advanced Suit & matching Plasma Cutter, Rivet Gun and Pulse Rifle.
- Forged Engineering Suit & matching Plasma Cutter, Line Gun and Ripper.
- Heavy-Duty Vintage Suit & matching Contact Beam, Detonator and Line Gun.

**Severed DLC:**
- Patrol Suit (Isaac) & Patrol Seeker Rifle.

**Bonus Content:**
- Rivet Gun DLC (Pre-Order Content).
- Original Plasma Cutter: Granted to players with a Dead Space save.
- Zealot DLC: Zealot Suit & matching Force Gun (Collector's Edition Content).
- Hacker DLC: Hacker Suit & matching Contact Beam (Ignition Rewards). These two items don't belong to a content pack, the store is made to accept them once they are reached.

**Console Bonuses:**
- Ignition Rooms: Opens the sealed conduit rooms containing bonus items, unlocked on console for Dead Space Ignition owners.

> **Note**: All DLC options are disabled by default because automatically granting all DLC items at the first shop of your first playthrough would be poor game design. You can selectively enable the DLC items you want through the configuration file to maintain better pacing. Since the EA servers are offline, ownership verification can no longer be performed for certain DLC items that previously required it.

> **Important**: This only works if the DLC items haven't already been added to the shop, as shop inventory is tied to save data. Items already in your save cannot be removed, so configuring DLC requires starting a new save file if you want different items available.

## Multiplayer Suits

Lets Isaac wear any of the multiplayer suits. Only the look changes, the equipped suit keeps its armor and inventory slots.

> **Note**: This is an optional feature, disabled by default. Set `MultiplayerSuit` to the number of a suit listed in `MarkerPatch.ini` to enable it.

## Always Succeed QTE

Makes every button-mashing QTE succeed on its own, without having to press anything.

> **Note**: This is an optional feature, disabled by default. Set `AlwaysSucceedQTE = 1` in `MarkerPatch.ini` to enable it.

## Skip Hacking Minigame

Skips the hacking minigame. Panels are hacked as soon as Isaac opens them, with the same result as solving the minigame.

> **Note**: This is an optional feature, disabled by default. Set `SkipHackingMinigame = 1` in `MarkerPatch.ini` to enable it.

## ASI Plugin Loading

Loads `.asi` plugins from a `plugins` folder next to the game. Ignored when Ultimate ASI Loader is already loading them.

## Archive Asset Dump

Writes the game's assets into an `archive_dump` folder as they are loaded, using the same paths they have inside the archives.

## Mod File Loading

Replaces game assets with loose files from `mods\<mod name>`, laid out the same way as the dump.

## In-Game Settings Menu

Adds a `markerpatch` entry to the Extras menu to change some of MarkerPatch's settings directly from the game, without editing `MarkerPatch.ini`. It has the DLC, graphics, controller and miscellaneous settings, and can apply the 4GB/LAA patch. 

<div align="center">
  <table>
    <tr>
      <td width="100%"><img style="width:100%" src="https://raw.githubusercontent.com/Wemino/MarkerPatch/main/assets/markerpatch_menu.png"></td>
    </tr>
    <tr>
      <td align="center">MarkerPatch Menu</td>
    </tr>
  </table>
</div>

> **Note**: Can be disabled by setting `MarkerPatchMenu = 0` in `MarkerPatch.ini` if wanted.

## Configuration

All features can be customized via the `MarkerPatch.ini` file. Each setting includes detailed comments explaining its function and acceptable values. The patch uses sensible defaults that work for most users, but allows fine-tuning of every aspect.

# Credits

- [SDL3](https://www.libsdl.org/) for improved controller support.
- [safetyhook](https://github.com/cursey/safetyhook) for hooking.  
- [ImGui](https://github.com/ocornut/imgui) for the achievement window.  
- [mINI](https://github.com/metayeti/mINI) for INI file handling.  
- [SMAA](https://github.com/iryoku/smaa) for the SMAA anti-aliasing.  
- [CRASHARKI](https://github.com/CRASHARKI) for the logo.


## DualSense adaptive triggers (Windows USB)

Build with build-dualsense.cmd. Copy the resulting dinput8.dll and xinput1_3.dll from release/ next to deadspace2.exe. Enable UseSDLControllerInput=1 under [Input] in MarkerPatch.ini and enable in-game vibration. Disable Steam Input for this title when using the SDL path. The optional ds2-dualsense.ini belongs next to the executable.
