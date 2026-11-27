# Tiny Arcane

Status legend: `[ ]` not started, `[~]` in progress, `[x]` done.

Decisions are `D-xxx` in [docs/DECISIONS.md](docs/DECISIONS.md). Working rules: [RULES.md](RULES.md). Firmware checks are build, flash, and what the panel shows (D-009).

Tiny Arcane is a standalone assistant for M5Stack Core S3 stacked with the Module LLM (AX630C). It does not call the laptop Arcane (D-001).

The module already runs Ubuntu and StackFlow. Models, wake word, speech-to-text, and speech synthesis stay there (D-003). The Core S3 draws the UI and runs the small local tools. Personas and specialist screens are out (D-005).

## Phase 1 — Boot splash `[x]`

Animated splash only. No menu, no Wi-Fi, no model, no SD card required (D-004, D-008).

- [x] Roadmap and decisions
- [x] PlatformIO project on espressif32 8.0.0, M5Unified 0.3.0, M5GFX 0.3.0
- [x] White/grey Akita mark from the Arcane light portrait
- [x] Neon splash: mark settles, two rings, name fades in, bar follows startup, then holds
- [x] Confirm on a Core S3 panel

Flash with `pio run -t upload`. The grey-white Akita should settle, **Tiny Arcane** should fade in, and the bar should fill and stay full. The Module LLM does not need to be awake.

## Phase 2 — Home stage `[x]`

Splash, then a tap. Home opens on Arcane's Rings look (D-010). Voice in the top strip switches Idle and Listen. Think and Speak use the same timings and show when the voice phase drives them. The Akita center look waits for settings. Still no model.

- [x] Rings motion, colors, and phase speeds from Arcane
- [x] Tap the finished splash to open home
- [x] Voice toggle, battery, state word
- [x] Confirm on a Core S3 panel. On battery the screen stays on (D-011).

## Phase 3 — Voice `[x]`

UART to the module on Core S3 pins 18 and 17, the StackFlow wiring. Wake phrases are Tiny Arcane, Hey Tiny, Hi Tiny, Hey Arcane, and Hi Arcane, then Listening, Thinking, and Speaking (D-013, D-017). Model `qwen3-0.6B-ax630c`, or the factory 0.5B pack if that one is not installed (D-007). Speech is the American MeloTTS voice.

- [x] UART and the module's wake, speech, model, and speech-output chain
- [x] Strip and rings follow the turn
- [x] Confirm a spoken turn on the Core S3 with the module

## Phase 4 — Handheld tools `[ ]`

Clock, lists, reminders, short memory, weather when online (D-006). Large type, list screens, touch zones for back, home, and listen.

## Phase 5 — Settings and home pages `[~]`

Rings stay page one. Swipe to an icon page, six apps at most, Settings first (D-018). The top strip stays put, and voice keeps running on every screen (D-019). Settings tabs are Display, Voice, System, and Models. What the Core S3 can apply itself is saved in its own flash. The phone page is the typing path; an on-screen keyboard waits until a field needs typing and no phone is paired.

- [~] Swipe between the rings and the icon page, and open Settings
- [~] Brightness, appearance, center look, CPU speed, and Stealth apply immediately
- [x] Voice, volume, and the model pick change what the module is running
- [ ] Phone page for typing
- [x] Spoken replies skip the thinking block
- [x] After an answer, Listening stays open and the conversation is kept until silence, Stop, or a new wake
- [ ] The thoughts stay available on a screen

## Phase 6 — iPhone window `[~]`

The Core S3 serves its own page. Settings chooses Simple or Rich (D-028). The phone and Tiny Arcane share a network either on Tiny Arcane's own Wi-Fi or on a house network, and both ways still require the QR and the short code. Pairing does not involve the laptop (D-001, D-002).

- [~] Wi-Fi icon, nearby list, shared-code scan, hotspot settings, and the pairing page

## Phase 7 — Model shelf `[ ]`

Two text models for the voice chain, one loaded at a time (D-020). Spare packs can sit on the module TF card. A camera question uses a vision model in its own mode later, then the voice model loads again.

## Releases

- v0.8.0 — A phone pairs on the house network or the hotspot. Wi-Fi and Settings use drawn buttons. Back returns to the icons, and Home returns to the rings. After pairing, the phone opens the conversation and speaks the reply.
- v0.7.1 — The home Settings mark is a gear sized for six apps, and a missed finger-up no longer leaves taps dead.
- v0.7.0 — After Hi and after each answer, Listening stays open for a saved wait. A follow-up keeps the conversation until silence, Stop, or a new wake.
- v0.6.0 — Settings chooses the English voice, the speaker level, and which Whisper and text model are loaded. The speaker says the answer only. Test plays the selected voice.
- v0.5.2 — Wake phrases are Tiny Arcane, Hey Tiny, Hi Tiny, Hey Arcane, and Hi Arcane. A square beside the status stops the turn.
- v0.5.1 — Opening Settings no longer flashes the home page while the panel slides in.
- v0.5.0 — Home pages follow the finger into Settings. Display, look, and system choices stay in the Core S3 flash. Wake phrases are heard again.
- v0.4.0 — Splash reads 100% when voice is ready. Wake phrases are Mini Arcane, Hey Mini, Hi Mini, Hey Arcane, and Hi Arcane. Speech is American MeloTTS. The module startup chime is off.
- v0.3.1 — StackFlow is updated on the module and qwen3-0.6B is installed.
- v0.3.0 — Say HELLO. The module answers on its speaker, and the strip follows Listening, Thinking, and Speaking.
- v0.2.1 — Home strip shows battery and the state words. The board stays on while USB is plugged in.
- v0.2.0 — Home stage on Rings, and the panel stays on while running from the battery.
- v0.1.0 — Boot splash on the Core S3: white/grey Akita, name, and loading bar.

## Changelog

- 2026-11-23 — Wi-Fi and Settings use drawn buttons on cards. A swipe no longer presses the row. Back returns to the app grid, and Home on the grid returns to the rings. After pairing, the phone opens the conversation and speaks the reply (D-029). Released as v0.8.0.
- 2026-11-23 — Pairing stays on after it is switched on. A second touch report on that row a few seconds later is ignored (D-027). Released as v0.8.0.
- 2026-11-23 — Opening Wi-Fi from the icon page stays open. Hotspot, House, and Pairing are separate switches. House is the one that starts on (D-028). Released as v0.8.0.
- 2026-11-23 — The Wi-Fi icon lists nearby networks, scans a shared Wi-Fi code, and sets Tiny Arcane's own hotspot. A phone pairs with the QR or the short code (D-028). Released as v0.8.0.
- 2026-11-23 — The phone page will be Simple or Rich, chosen in Settings. The phone reaches Tiny Arcane on its own Wi-Fi or on a shared house network, and both ways require pairing (D-028). Released as v0.8.0.
- 2026-11-23 — The home Settings mark is a gear with no tile behind it, sized so six apps fit in two rows of three. The label is unchanged. A Settings gesture that misses finger-up no longer leaves taps dead (D-027). Released as v0.7.1.
- 2026-11-23 — After Hi and after each answer, Listening stays open for the saved wait, 5 seconds by default. A follow-up keeps the conversation. At about 80% of the 128-token window the model keeps a few words and continues. Silence, Stop, or a new wake forgets it (D-023, D-026). Released as v0.7.0.
- 2026-11-22 — Speaker volume uses the audio unit's playback setup. The old command was rejected, and a voice change that cannot unload keeps the voice that is still loaded (D-022). Released as v0.6.0.
- 2026-11-22 — Volume and brightness have minus and plus. Settings shows a bar while a voice or model pack loads (D-025). Released as v0.6.0.
- 2026-11-22 — A voice change loads while idle, so the wake greeting is not held for the pack. Plus and equals are spoken as words (D-022). Released as v0.6.0.
- 2026-11-22 — Whisper no longer answers a silent clip. Speech detection starts at the wake word, and a blank result keeps Listening open (D-024). Released as v0.6.0.
- 2026-11-22 — Settings, Models can select Whisper small, base, or tiny. Small is the default recognizer. The other sizes stay installed and load when idle (D-024). Released as v0.6.0.
- 2026-11-22 — After Hi, Listening stays up for 4 seconds for the question. The phrase sent to the model is the latest recognizer text, not every update pasted together (D-023). Released as v0.6.0.
- 2026-11-22 — Australian English is installed on the module. The old fast English voice, the one with the Chinese accent, is removed. Indian is not installed (D-022). Released as v0.6.0.
- 2026-11-22 — The wake sound is the selected voice saying Hi, not the module's male prompt. A question that was only a thinking block no longer ends in silence. English voices are the three female speakers and Australian (D-022). Released as v0.6.0.
- 2026-11-22 — Voice, volume, and the model pick are sent to the module. A voice change is used on the next reply. Test plays the selected voice. Spoken replies skip the thinking block (D-022). Released as v0.6.0.
- 2026-11-22 — Opening Settings paints the home page and the settings panel in separate strips, so the home page no longer flashes through Settings while the panel slides in. Released as v0.5.1.
- 2026-11-22 — Wake phrases use the assistant's name: Tiny Arcane, Hey Tiny, Hi Tiny, Hey Arcane, and Hi Arcane (D-017). Released as v0.5.2.
- 2026-11-22 — A square beside Listening, Thinking, or Speaking stops that turn. The speaker goes quiet and the next wake phrase still works (D-021). Released as v0.5.2.
- 2026-11-22 — Wake setup is back to the newline phrase list that heard Mini Arcane and Hey Mini. Boot no longer changes the CPU clock before the module UART is up (D-017). Released as v0.5.0.
- 2026-11-22 — Home pages and Settings tabs follow the finger. Settings is an icon rail plus a detail page, in Jason's editor colors. Every control is saved in the Core S3 flash (D-018).
- 2026-11-22 — Splash percent sits beside the bar and reads 100% when setup finishes. Monitor lines keep their debug text and gain a date and time. Speech is American MeloTTS. Wake phrases are Mini Arcane, Hey Mini, Hi Mini, Hey Arcane, and Hi Arcane. The module startup chime is off (D-017). Released as v0.4.0.
- 2026-11-22 — Splash stays up until the module is ready to hear a wake phrase, and each setup step is logged (D-016).
- 2026-11-22 — Wake word ignores a door closing, and the strip shows Listening, Thinking, and Speaking during a turn (D-015).
- 2026-11-22 — Module StackFlow updated in place and `qwen3-0.6B-ax630c` installed (D-014). Released as v0.3.1.
- 2026-11-22 — Phase 3 confirmed: a spoken turn plays from the module speaker (D-013). Released as v0.3.0.
- 2026-11-22 — Phase 3 voice: say HELLO, then the strip follows Listening, Thinking, and Speaking (D-013).
- 2026-11-22 — Home strip is battery percent and the state words. USB no longer leaves the boost fighting the laptop port (D-011, D-012). Released as v0.2.1.
- 2026-11-22 — Phase 2 confirmed on the panel. Battery idle no longer latches the PMIC off (D-011). Released as v0.2.0.
- 2026-11-22 — Phase 2 home stage: Rings center look, tap past the splash, Voice toggle.
- 2026-11-22 — Phase 1 splash confirmed on the panel. Released as v0.1.0.
- 2026-11-22 — Splash mark was drawn with RGB565 bytes reversed. Byte order corrected.
- 2026-11-22 — Phase 1 splash firmware and this roadmap.
