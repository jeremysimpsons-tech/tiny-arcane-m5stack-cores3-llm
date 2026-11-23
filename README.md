# Tiny Arcane

Standalone assistant for the M5Stack Core S3 stacked with the Module LLM. The roadmap is in [ROADMAP.md](ROADMAP.md).

## Flash the splash

```bash
pio run -t upload
```

The Core S3 should show a black screen, a white-and-grey Akita that settles into place, a white ring and a grey ring, and the words **Tiny Arcane**. The rings keep moving and the loading bar keeps filling, with a live percent on its right, while the Module LLM starts. That cold start is about a minute. When setup finishes the bar reads **100%** and **Tap** appears. Tap the screen. The home stage should open on spinning cyan, violet, and rose rings. A finger moving right to left carries the icon page with it. Tap Settings. The top strip shows the battery percent and nothing else while idle. Listening..., Thinking..., and Speaking... appear there when those states run. A microSD card is not required. Settings are kept in the Core S3's own flash.

Serial log at 115200 baud prints each debug line with a date and time. The lines are `power hold:`, then `splash step 0` through `splash step 3`, then one `voice:` line for each module step (waiting, reset, audio, wake words, speech to text, model, speech), then the ready line and `splash hold`. The clock starts at the time this firmware was built and runs forward while the board is on. The screen stays on from the battery and while the USB cable is plugged into the laptop. The Module LLM light should come on with the Core S3: red while it boots, green when it is ready. A four-second hold of the side button still powers the board off.

Say Tiny Arcane, Hey Tiny, Hi Tiny, Hey Arcane, or Hi Arcane, then a short question. The top strip should show **Listening...**, **Thinking...**, and **Speaking...**. The speaker plays the answer only. A thinking block is kept back. The rings speed up with those states. A square beside that status word stops the turn. The speaker goes quiet, the strip goes blank, and the next wake phrase still works.

On wake, the selected voice says **Hi**, then the strip stays on Listening. The wait is Settings, Voice, Listen, and it starts at 5 seconds. Ask in that time. After the answer, Listening opens again for the same wait, so a follow-up needs no wake phrase. She keeps the conversation, and when it fills most of the model's window she pauses, keeps a few words, and continues. Silence or Stop forgets it. Settings, Voice lists the female speakers American, British, and Neutral, then the male speaker Australian. A change is used on the next reply. Scroll to Test, under Listen. It says "Hi. This is Tiny Arcane." in the voice that is selected. Volume applies to the module speaker. Minus lowers it and plus raises it. Listen uses the same pair. A bar at the bottom of Settings fills while a voice, recognizer, or text model pack loads, and it reads Ready when that pack is on. Models lists Qwen3 0.6B and Qwen2.5 0.5B, then the recognizer: Whisper small, Whisper base, and Whisper tiny. Small is the default. A recognizer change is used on the next quiet moment. The text model still switches when nothing is being said.
