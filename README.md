# Tiny Arcane

Standalone assistant for the M5Stack Core S3 stacked with the Module LLM. This build is the boot splash only. The roadmap is in [ROADMAP.md](ROADMAP.md).

## Flash the splash

```bash
pio run -t upload
```

The Core S3 should show a black screen, a white-and-grey Akita that settles into place, a white ring and a grey ring, the words **Tiny Arcane**, and a loading bar that fills and stays full. Nothing comes after that. The Module LLM does not need to be awake, and a microSD card is not required.

Serial log at 115200 baud prints `splash step 0` through `splash step 3`, then `splash hold`.
