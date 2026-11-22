# Tiny Arcane

Standalone assistant for the M5Stack Core S3 stacked with the Module LLM. This build is the boot splash only. The roadmap is in [ROADMAP.md](ROADMAP.md).

## Flash the splash

```bash
pio run -t upload
```

The Core S3 should show a black screen, a white-and-grey Akita that settles into place, a white ring and a grey ring, the words **Tiny Arcane**, and a loading bar that fills and stays full. **Tap** then appears. Tap the screen. The home stage should open on spinning cyan, violet, and rose rings. The top strip shows the battery percent and nothing else while idle. Listening..., Thinking..., and Speaking... appear there when those states run. The Module LLM does not need to be awake, and a microSD card is not required.

Serial log at 115200 baud prints `power hold:`, then `splash step 0` through `splash step 3`, then `splash hold`. The screen stays on from the battery and while the USB cable is plugged into the laptop. The Module LLM light should come on with the Core S3: red while it boots, green when it is ready. A four-second hold of the side button still powers the board off.

When the module is stacked and ready, serial prints `voice: ready, say HELLO`. Say HELLO, then a short question. The top strip should show **Listening...**, **Thinking...**, and **Speaking...**, and the module's speaker plays the reply. The rings speed up with those states.
