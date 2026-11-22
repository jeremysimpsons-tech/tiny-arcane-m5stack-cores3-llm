# System changes

Changes made on the computers and devices used to build Tiny Arcane.

## 2026-11-22 — Module LLM StackFlow

On the Module LLM (Ubuntu 22.04, AX630C), StackFlow was updated in place from the M5 package repo. Ubuntu was not rewritten.

- lib-llm 1.8 → 1.10
- llm-audio 1.6 → 1.9
- llm-asr 1.10 → 1.11
- llm-kws 1.9 → 1.13
- llm-llm 1.9 → 1.12
- llm-melotts 1.9 → 1.11
- llm-sys stayed 1.6
- Installed llm-model-qwen3-0.6b-ax630c 0.4 (932 MB at `/opt/m5stack/data/qwen3-0.6B-ax630c`)

The apt source file is `/etc/apt/sources.list.d/StackFlow.list`. The module has no network of its own, so the packages were downloaded on the Mac and installed with `dpkg`.

## 2026-11-22 — Module LLM startup chime off

In `/usr/local/m5stack/startup-script.sh` the boot sound line is commented out:

`#tinyplay -D0 -d1 /usr/local/m5stack/logo.wav`

The green LED lines in that script are unchanged. Spoken replies still use the module speaker. The chime stays off across reboots because the script lives on the module eMMC.

## 2026-11-22 — English voices on the module

Installed `llm-model-melotts-en-au` 0.6 from the StackFlow repo. British, American, and Neutral were already installed. Indian was not installed.

Removed `llm-single-speaker-english-fast` 0.2. That is the old fast English voice with the Chinese accent. The Chinese-language packs were left in place.

## 2026-11-22 — Whisper recognizers on the module

Installed from the StackFlow repo, then removed the deb files from `/opt/upgrade/`:

- llm-whisper 1.8
- llm-vad 1.9
- llm-model-silero-vad 0.4
- llm-model-whisper-tiny 0.4
- llm-model-whisper-base 0.4
- llm-model-whisper-small 0.4

The packs live under `/opt/m5stack/data/whisper-tiny`, `whisper-base`, and `whisper-small`. The firmware loads one at a time. Small is the default.
