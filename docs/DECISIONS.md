# Tiny Arcane decisions

Decisions for this device. The laptop Arcane repo is a design reference only.

## D-001 — Standalone device (2026-11-22)

Tiny Arcane never calls the laptop Arcane. It does not pair with it, proxy tools to it, or share its data folder. `arcane-ai-assistant` stays untouched.

## D-002 — What stays in common (2026-11-22)

Keep the near-black stage, warm off-white type, muted grey, one Akita, and the four states idle, listen, think, and speak. Dark and light themes come later.

The Core S3 screen is 320×240 and has no useful GPU path for this UI. Screens here are simpler than the laptop: no full-screen blur, no per-frame photo filters, no dense settings pages. Navigation uses the touch screen and three large bottom touch zones. The side power button is the only mechanical button.

The iPhone page, when it exists, is a different layout with larger type and the on-screen keyboard. Same colors and same states.

## D-003 — Who does what (2026-11-22)

The Module LLM already runs Ubuntu and StackFlow. That Linux stays. Wake word, speech-to-text, the language model, and speech synthesis run on the AX630C.

The Core S3 runs the screen, touch, Wi-Fi, the phone page, and local tools (clock, lists, reminders, memory, settings). The ESP32-S3 does not run the language model.

## D-004 — Storage (2026-11-22)

- Core S3 microSD: settings, memory, lists, and logs. This is the card the ESP32 can read.
- Module eMMC: Ubuntu, StackFlow, and the model that is loaded.
- Module TF card: extra Qwen packs for a later swap.

A missing Core S3 card must not stop the splash.

## D-005 — No personas (2026-11-22)

One Arcane personality. No Jason, NetMaster, Doc, Cody, or Pixel screens, and no persona settings.

## D-006 — Tools that fit (2026-11-22)

Later tools are talk, clock, lists, reminders, short memory, and weather when online, plus the settings those need: Wi-Fi, voice, display theme, location, and model pick.

Left out because they need the laptop: Gmail, calendar, desktop, terminal, network scanners, movies, and markets.

## D-007 — Qwen packs for this chip (2026-11-22)

Only models M5Stack ships for the AX630C. Chosen later, not in the splash build. One pack loaded at a time.

- Default voice: `qwen3-0.6B-ax630c` (about 10 tokens/s, 128-token window).
- Quality: `qwen2.5-1.5B-int4-ax630c` (about 4.6 tokens/s, too slow for always-on voice).
- Longer turn: `qwen2.5-0.5B` with the 1024-token window (about 9.8 tokens/s).

Qwen2.5-3B and Qwen3-VL-2B do not run on this module.

## D-008 — Splash renderer (2026-11-22)

The boot splash is an M5GFX sprite in PSRAM, not LVGL and not a frame video. LVGL can wait until there are real menus. A video would spend flash and could not track startup.

Stack for this firmware: PlatformIO espressif32 8.0.0, M5Unified 0.3.0, M5GFX 0.3.0, release optimization. The Module LLM library is not linked until the voice phase. Landscape is the M5GFX 0.3.0 startup orientation, so the splash does not call `setRotation(1)`.

## D-009 — How this repo uses RULES.md (2026-11-22)

`RULES.md` still governs how we work: options before a build, a green light, small steps, and a decision in this file. The laptop packaging rules (Python, npm, the Mac data folder, dual page/prompt tools) do not apply to this firmware. A device change is checked by building, flashing, and looking at the panel.

## D-010 — Home center stage (2026-11-22)

After the splash, a tap opens the home stage. The default center look is Arcane's Rings: cyan, violet, and rose arcs with the same spin directions and the same idle, listen, think, and speak speeds. The other look is the Akita portrait, named Arcane. Plasma, Voice, Particles, and the rest of the laptop looks are not ported.

Rings is the default. The settings screen that switches the two looks comes with the settings phase. Until then the firmware stays on Rings.

Listen, think, and speak are states the device enters. They are not buttons. The only home control for now is Voice, in the top strip. Voice off holds Idle. Voice on holds Listen, until the voice phase can move the stage into Think and Speak.

The Core S3 draws this as arcs on a sprite at 30 fps. That is within the ESP32-S3. The laptop's blur is a solid core glow here.

## D-011 — Stay on while on battery (2026-11-22)

The firmware does not sleep. On battery the AXP2101 was still cutting the rails when the system voltage dipped (USB from the laptop going idle, or the module pulling the cell down). The screen went black, USB dropped, and the side button was a cold boot, so the splash played again.

After `M5.begin()` the firmware turns the PMIC watchdog off, refuses PMIC sleep, and sets the battery cutoff to 2.6 V. A dip browns the ESP32 out and it restarts. It does not latch the board off. A four-second hold of the side button still powers off. The first serial line after boot names the previous power-off cause.

While USB is plugged in, the laptop already feeds the 5 V bus. The boost is parked so it does not fight that port, and the charger draws at most 500 mA. Unplugging restores the boost. Battery-only running is unchanged apart from the cutoff above.

## D-012 — Home strip (2026-11-22)

The top strip does not say Arcane, and it has no Voice control. That label was using the only free space on the 320×240 panel. The strip shows the battery percent, and the state when the device is not idle: Listening..., Thinking..., or Speaking.... Idle leaves that side blank. Listen, think, and speak are still automatic (D-010). The control that turns voice on comes with the voice phase.
