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

While USB is plugged in, the charger draws at most 500 mA and the Core S3 does not source 5 V out of its USB plug. The M-Bus 5 V rail stays on. The Module LLM is powered from that rail, and turning it off leaves the module dark and silent.

## D-012 — Home strip (2026-11-22)

The top strip does not say Arcane, and it has no Voice control. That label was using the only free space on the 320×240 panel. The strip shows the battery percent, and the state when the device is not idle: Listening..., Thinking..., or Speaking.... Idle leaves that side blank. Listen, think, and speak are still automatic (D-010). The control that turns voice on comes with the voice phase.

## D-013 — First spoken turn (2026-11-22)

Voice is the Module LLM's own chain: wake word, speech-to-text, the model, and speech output. The Core S3 does not run that work. It opens UART port C (GPIO 18 receive, GPIO 17 transmit, 115200) and keeps drawing.

The wake word is HELLO. That is the English keyword the module's wake model ships with. After it, the strip shows Listening..., then Thinking... until the first reply token, then Speaking... while the module plays the audio. The rings follow those same speeds. Idle is blank again after the reply.

The requested model is `qwen3-0.6B-ax630c` (D-007). If that pack is not installed, the firmware asks for the factory `qwen2.5-0.5B-prefill-20e`. Replies are capped at 48 tokens and thinking mode is left off so a turn fits the small context and stays speakable. The module's speaker plays the reply.

Speech output tries the English packs the module may already have, in this order: `melotts-en-us`, `melotts-en-default`, `single-speaker-english-fast`, `single_speaker_english_fast`. The first one that starts is the one that speaks.

## D-014 — Update StackFlow in place (2026-11-22)

The module stays on its Ubuntu image. StackFlow was updated from the M5 package repo, and `qwen3-0.6B-ax630c` 0.4 was installed on the module eMMC (932 MB under `/opt/m5stack/data/qwen3-0.6B-ax630c`). The factory `qwen2.5-0.5B-prefill-20e` pack remains as the fallback (D-007, D-013).

Installed units: lib-llm 1.10, llm-sys 1.6, llm-audio 1.9, llm-asr 1.11, llm-kws 1.13, llm-llm 1.12, llm-melotts 1.11.

## D-015 — Stricter wake word (2026-11-22)

HELLO was triggering on ordinary noise, including a door closing. The module's own trigger level is 0.25. Raising it to 0.5, then to 0.35, stopped a spoken HELLO as well. The level is back at the module default until a finer test. The strip shows Listening..., Thinking..., and Speaking... from the module's wake, speech, and reply messages, in off-white, and keeps the word up long enough to read.

## D-016 — Splash waits for the module (2026-11-22)

The splash rings and the loading bar stay up for the whole Module LLM startup: waiting for Linux, reset, audio, wake word, speech to text, the model, and speech output. Tap appears only after the module is ready. A failed setup shows "Voice failed" and then allows a tap, so the panel is not stuck. A cold start of about a minute is the module booting and loading those models.

## D-017 — Percent, stamped logs, American voice, new wake words (2026-11-22)

The loading bar shows a live percent on its right. The frame that freezes at `splash hold` is drawn again after setup has finished, so that frame reads 100%.

The same debug lines stay in the monitor. Each one now starts with a date and time. The Core S3 has no network clock yet, so a boot starts at the time this firmware was compiled and the clock runs forward while the board stays on.

Kokoro is not a speech pack for this AX630C module. That voice is built for the larger AX650. Speech output uses the American MeloTTS pack `melotts-en-us`. If that pack will not start, it tries `melotts-en-default`. The older fast single-speaker voice is no longer used.

HELLO is replaced by five phrases: Mini Arcane, Hey Mini, Hi Mini, Hey Arcane, and Hi Arcane. The module receives them in uppercase, one phrase per line. The trigger level stays at the module default.
