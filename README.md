# Tiny Arcane

Standalone assistant for the M5Stack Core S3 stacked with the Module LLM. This build is the boot splash only. The roadmap is in [ROADMAP.md](ROADMAP.md).

## Flash the splash

```bash
pio run -t upload
```

The Core S3 should show a black screen, a white-and-grey Akita that settles into place, a white ring and a grey ring, the words **Tiny Arcane**, and a loading bar that fills and stays full. **Tap** then appears. Tap the screen. The home stage should open on spinning cyan, violet, and rose rings, with **Idle** in the top strip. Tap **Voice** at the top right and the word should change to **Listen** while the rings speed up. Tap **Voice** again to return to **Idle**. The Module LLM does not need to be awake, and a microSD card is not required.

Serial log at 115200 baud prints `power hold:`, then `splash step 0` through `splash step 3`, then `splash hold`. Left on battery, the screen stays on. A four-second hold of the side button still powers the board off.
