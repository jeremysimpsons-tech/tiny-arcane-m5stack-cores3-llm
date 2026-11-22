# Tiny Arcane

Standalone assistant for the M5Stack Core S3 stacked with the Module LLM. The roadmap is in [ROADMAP.md](ROADMAP.md).

## Flash the splash

```bash
pio run -t upload
```

The Core S3 should show a black screen, a white-and-grey Akita that settles into place, a white ring and a grey ring, and the words **Tiny Arcane**. The rings keep moving and the loading bar keeps filling, with a live percent on its right, while the Module LLM starts. That cold start is about a minute. When setup finishes the bar reads **100%** and **Tap** appears. Tap the screen. The home stage should open on spinning cyan, violet, and rose rings. A finger moving right to left carries the icon page with it. Tap Settings. The top strip shows the battery percent and nothing else while idle. Listening..., Thinking..., and Speaking... appear there when those states run. A microSD card is not required. Settings are kept in the Core S3's own flash.

Serial log at 115200 baud prints each debug line with a date and time. The lines are `power hold:`, then `splash step 0` through `splash step 3`, then one `voice:` line for each module step (waiting, reset, audio, wake words, speech to text, model, American speech), then the ready line and `splash hold`. The clock starts at the time this firmware was built and runs forward while the board is on. The screen stays on from the battery and while the USB cable is plugged into the laptop. The Module LLM light should come on with the Core S3: red while it boots, green when it is ready. A four-second hold of the side button still powers the board off.

Say Tiny Arcane, Hey Tiny, Hi Tiny, Hey Arcane, or Hi Arcane, then a short question. The top strip should show **Listening...**, **Thinking...**, and **Speaking...**, and the module's speaker plays the reply in the American MeloTTS voice. The rings speed up with those states. A square beside that status word stops the turn. The speaker goes quiet, the strip goes blank, and the next wake phrase still works.
