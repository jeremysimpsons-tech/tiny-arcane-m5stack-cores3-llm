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

HELLO is replaced by five phrases: Tiny Arcane, Hey Tiny, Hi Tiny, Hey Arcane, and Hi Arcane. The assistant's name is Tiny Arcane. They are sent as one newline-separated list through the module library, which is the setup that heard them. A later JSON array with boost and threshold marks did not.

## D-018 — Home pages and settings (2026-11-22)

The rings stay the first home page. A finger moving across the screen carries the next page with it, and the page finishes the move when the finger lifts. Each later page holds up to six icons. The top strip stays on every page after the splash. Tapping Settings opens it. Back returns to the icons. A sideways move inside Settings carries the next tab with the finger. The icon rail and the detail page scroll with the finger too.

Settings has four tabs: Display, Voice, System, and Models. A change is written to the Core S3's own flash immediately, and it is still there after a reboot. Brightness, dark or light, and Rings or Akita apply at once, including on the next boot. CPU speed and Stealth apply when they are changed on the settings screen. Boot leaves the CPU clock and the radios as the chip started them, because changing the clock before the module UART is up stopped the wake phrases. Stealth turns the Core S3 radios off. The wire to the module stays on. Dark colors follow Jason's editor palette from the laptop Arcane UI. Light colors follow the paper palette. The ring colors stay cyan, violet, and rose.

Voice choice, speaker volume, and the model pick are saved here. Applying them on the module is D-022.

## D-019 — Thoughts stay off the speaker (2026-11-22)

Tiny Arcane does not speak its thinking. The laptop Arcane is the same, including while Jason is the specialist: thoughts are not said aloud. On this device the thinking block will be kept and shown on its own screen later. Changing screen does not stop the voice. Settings can be open while a turn is still going.

## D-020 — Vision stays a separate mode (2026-11-22)

The voice chain keeps two text models, one loaded at a time: `qwen3-0.6B` and the factory `qwen2.5-0.5B`. A vision-language model can answer text as well as a picture. The one M5 ships for this module's camera demo is InternVL 2.5 1B, through the vision unit, not the voice model. StackChan takes a Core S3 photo, sends that frame to a vision model, and speaks the description. That is a separate load from the always-on voice chain. There is no mixture-of-experts pack here that does pictures and conversation at the same time. Camera questions come later, as their own mode: unload the voice model, answer from the camera, then load the voice model again.

## D-021 — Stop ends the current turn (2026-11-22)

While Listening, Thinking, or Speaking, a square sits just to the right of that word. It is on every screen after the splash. A tap ends the turn and returns to idle. The next wake phrase still works. The tap tells the module to drop the playback queue and to pause speech recognition. The next wake opens recognition again. On this module the model accepts pause, and the speech voice has no pause or resume action, so Stop does not call those missing actions.

## D-022 — Voice, volume, and the answer (2026-11-22)

The module no longer speaks the model's raw stream. Speech listens for text from the Core S3. The Core S3 keeps a `<think>` block and sends only the words after it. A reply with no thinking block is the answer. Markdown marks are left out so the speaker does not read them. The thinking text is kept for a later screen. The reply may run to 96 tokens so a short thought and one sentence both fit.

Speaker volume on the slider is 0 to 100. This module's audio unit rejects a "work" command. The level is a playback setup, field `volume`, on a 0.0 to 1.0 scale, so 100 is full. The saved level is sent again at boot.

A voice change is used on the next reply, not in the middle of the one already speaking. The pack loads while the device is idle, so the wake greeting does not wait on it. Plus and equals in an answer are spoken as words. Volume and brightness use a minus and a plus, and a load bar shows while a pack is changing (D-025). Test, under Volume, speaks "Hi. This is Tiny Arcane." in the selected voice immediately. The English speakers on this module are American `melotts-en-us`, British `melotts-en-br`, and Neutral `melotts-en-default`, which are female, plus Australian `melotts-en-au`, which is male. The old fast English voice is not installed. Indian is not installed. A pack that is not installed is logged, and a reply still uses the last voice that started. Test does not play that stand-in.

The module's own wake sound is off. That file is a male "Hi". On wake, the selected voice says "Hi" instead. Listening for the question after that greeting is D-023. The question is then sent to the model with thinking turned off for that turn, and only the answer is spoken.

The text model changes when the device is idle, so the next wake uses it. A change during a turn waits until that turn ends. The two packs are still `qwen3-0.6B-ax630c` and `qwen2.5-0.5B-prefill-20e`. The recognizer choice is D-024.

## D-025 — Settings load bar and steppers (2026-11-22)

Volume was a number on the right of the row. A tap on that number only raised it. Minus and plus are both drawn, and each one has its own tap. Brightness uses the same pair.

A voice, Whisper size, or text model change loads on the module while the screen stays on Settings. A bar at the bottom of that screen fills until the pack is ready, then shows Ready. The module does not report a real percentage, so the bar advances over the usual load time and completes when the pack answers.

## D-023 — Listen, then a follow-up (2026-11-23)

Settings, Voice, Listen is how long the strip stays on Listening. The default is 5 seconds, and the range is 3 to 15. It is used after Hi, for the first question, and again after every spoken answer, so a follow-up does not need a wake phrase. Silence, or Stop, returns to idle, pauses speech-to-text, and forgets the conversation. The next wake opens a new one.

Each update from the recognizer is the whole phrase so far. The firmware keeps the latest phrase and sends that, with the conversation so far in front of it (D-026). A phrase that is only hi, hey, hello, ah, oh, uh, um, or hmm is not sent to the model. If the listen time is still open, listening continues. Once the question has started, a short pause ends it the way the module already does, about a second of silence. Whisper, which writes the phrase after the question ends, is D-024.

## D-024 — Whisper recognizer (2026-11-22)

The streaming recognizer turned a clear "what is 1+1" into "what's wonderst one". Settings, Models lists three Whisper sizes under the two text models. Whisper small is the default. Base and tiny are the lighter choices. A change is loaded when the device is idle, so the next wake uses it.

Only the selected Whisper is loaded. Speech activity detection starts at the wake word, then tells the firmware that the question has started, so the listen wait does not cut it off while Whisper is still writing the phrase. A result that is only silence is not sent to the model. Listening stays open for another try. If that pack is missing, the firmware tries the other two, then the streaming recognizer. The wake phrases, the selected voice, and the listen wait stay as they are.

## D-026 — Remember the conversation until it is full (2026-11-23)

A follow-up is sent with the questions and spoken answers so far, so "When did she die?" can refer to the person just named. The text models on this module attend to 128 tokens. The Core S3 counts words as a stand-in for tokens. When the next prompt would use about 80% of that window, Listening pauses, the strip shows Thinking, and the model is asked for 5 to 10 words. Those words replace the older turns. They are not spoken. The question that was waiting is then asked, and Listening opens again after the answer.

Stop, a silent listen window, and a new wake phrase each forget the conversation.

## D-027 — Home icons and a gesture that ends (2026-11-23)

The home Settings mark is a gear, drawn on the page with no tile behind it. It is sized for six apps, three across and two down, with space between them. The label under it stays the same size.

A tab swipe can miss its finger-up while the screen is drawing. The gesture then stays open and taps do nothing until the touch chip gives up. A press and a release in the same sample are both handled. A report that sits on one point, or a finger that is already up, ends the gesture. That ending counts once. The touch chip often reports the same spot again a few seconds later, and a second report must not flip a switch back.

## D-029 — Buttons, Back, Home, and the phone conversation (2026-11-23)

A control is a drawn button. The card around it is not a control. A swipe on the card scrolls and does not press the button. This is the pattern for the screens that exist and for screens added later.

Back, on Wi-Fi and on Settings, returns to the app grid. Home, on the app grid, returns to the rings.

After a phone pairs, it shows a short Paired message, then the conversation and the settings that already exist. Thinking stays collapsed until it is opened. The answer streams. The Core S3 shows that turn on the rings. The module stays quiet for a typed turn, and the phone speaks the words.

## D-028 — Phone pages and two ways onto a network (2026-11-23)

The phone page is served by the Core S3. Settings chooses Simple or Rich. Simple is a hand-built page. Rich is a larger JavaScript page, built after Simple works. Both use the laptop phone's colors and the Akita. The thread collapses thinking until it is opened, and the answer streams. A phone-started turn leaves the rings and shows that turn as a stream on the Core S3, kept on the latest line, scrolling with the finger. The speaker for a phone-started turn is a setting, Phone or Device, and Phone is the default. A wake phrase still uses the module speaker. Several phones can be paired, and the device can forget one.

There are two ways for the phone and Tiny Arcane to share a network, and both require the QR and the short code. Joining a network is not pairing.

- Tiny Arcane opens its own Wi-Fi. The Wi-Fi app sets the name, the password, whether it is hidden, and how many phones can join. The channel stays automatic so it can match a house network. It is 2.4 GHz and WPA2.
- Tiny Arcane joins a house network picked from a nearby list, the way a phone lists networks, or from a Wi-Fi QR held up to the Core S3 camera. The phone is already on that network.

A Wi-Fi icon sits beside Settings. The usual path is the house network: Hotspot starts off, House and Pairing start on. Each of those three can be turned off on the Wi-Fi screen. The chip can run the hotspot and the house connection together. They are separate switches so one can be off while the other is in use. A spoken command to join, and a Bluetooth keyboard, come later. The iPhone types on the page once it is on one of those networks.
