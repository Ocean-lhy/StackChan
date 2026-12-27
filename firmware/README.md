# StackChan Firmware

The factory firmware now uses the GrokBot expression atlas for the main AI avatar.

## GrokBot avatar

- 53 GrokBot states are baked into `main/assets/assets_bin/grokbot.atlas`.
- Frames are 200x200, 4-bit grayscale, XOR-delta encoded and zlib compressed.
- LVGL renders the packed I4 image directly with a palette; frames are not
  expanded to a full RGB565 copy.
- The image is invalidated as a full frame to prevent residual pixels when a
  large expression shrinks. The LCD path uses a 20-line double buffer so
  rendering and SPI transfer can overlap; animation buffers stay in PSRAM so
  Wi-Fi and audio retain enough internal RAM.
- Playback uses exact reverse playback for smooth ping-pong loops.
- AI emotions and assistant states map to matching expression groups.
- Idle mode randomly rotates through calm, active, reactive and rare brand states.
- The atlas lives in the `assets` partition; the partition is expanded to
  `0x5F0000` so dual OTA slots and the factory applications remain available.
- If the atlas is missing or invalid at runtime, the firmware falls back to the
  original vector avatar.

The avatar is image-backed rather than LVGL-vector-backed. It keeps the existing
speech bubble and touch-to-talk behavior. Head-pet reactions and idle servo
motion remain enabled; the original eye/mouth blink modifiers are skipped for
the GrokBot avatar.

## Self-hosted OTA

The shared Xiaozhi OTA service is still queried for device activation, server time
and MQTT/WebSocket configuration. Its `firmware` object is deliberately ignored so
an upstream release cannot replace this customized StackChan GrokBot build.

Firmware updates are checked separately from
`https://cdn.jsdelivr.net/gh/Ocean-lhy/StackChan@main/ota/stackchan-grokbot.json`.
The manifest points to the app-only image attached to this repository's GitHub
Release. The full factory image is for M5Burner/manual flashing; the app-only
image is installed into the inactive OTA slot. Override
`CONFIG_STACKCHAN_OTA_MANIFEST_URL` in `sdkconfig.defaults.local` to use another
manifest, or set it to an empty string to disable firmware OTA entirely.

## Build

### Fetch dependencies

```bash
python3 ./fetch_repos.py
```

### Toolchain

[ESP-IDF v6.1](https://docs.espressif.com/projects/esp-idf/en/v6.1/esp32s3/index.html)

### Build

```bash
idf.py build
```

### Optional AI.AGENT playback trial (StackChan CoreS3)

If streamed replies cut out mid-word but music and local microphone playback are
smooth, the `STACKCHAN_AI_AUDIO_TRIAL` build option can help compare the two
playback configurations. It is disabled by default. In an ESP-IDF v6.1 shell,
run `idf.py menuconfig`, press `/`, search for `STACKCHAN_AI_AUDIO_TRIAL`,
enable it, save and run `idf.py build`. For a fresh build you can also set
`CONFIG_STACKCHAN_AI_AUDIO_TRIAL=y` in `sdkconfig.defaults.local`.

The trial prefers an offered WebSocket and lets its receive callback wait for
room in the decode queue. It keeps the existing MQTT receive behavior when
only MQTT is available. Both CoreS3 I2S rings use eight descriptors instead
of six (80 ms instead of 60 ms at 24 kHz, 240 frames per descriptor). It uses
more internal DMA memory. For comparisons, record time to first audio, missing
syllables during a reply, wake-up, interruption and reconnect behavior.
Public builds have limited StackChan World integration as described in
[issue #134](https://github.com/m5stack/StackChan/issues/134).

#### When the device logs an AES allocation failure

On one CoreS3, the AES driver logged `Failed to allocate memory` just before
a TLS receive error cut off a reply. The [128-byte test profile](tests/ai-audio-128.defaults)
keeps the 80 ms audio rings, 20-row display buffer and dynamic Wi-Fi transmit
buffers. It makes ordinary allocations of 129–512 bytes try PSRAM first,
leaving more internal RAM available for hardware that needs it.

To try the profile, set its three entries in `firmware/sdkconfig.defaults.local`.
Keep any other entries already there. From the firmware directory, use a new
configuration filename so an old value cannot take precedence:

```sh
idf.py -B build-audio-128 -DSDKCONFIG=sdkconfig.audio-128 build
```

Check that the generated configuration contains
`CONFIG_SPIRAM_MALLOC_ALWAYSINTERNAL=128`. For a matched control, build with
512 and the same two audio options. The normal board default is 512.
Before #145, longer stories still sounded choppy on the reporting unit with the 128-byte
profile. See the [reply measurements](tests/ai-audio-device-observations.md)
for the size and frequency of the playback waits.

#### Measuring one reply

Enable `CONFIG_STACKCHAN_AI_AUDIO_METRICS=y` on **both** comparison builds.
It defaults off independently of the playback trial. Keep the voice, model,
volume, network and prompt fixed across trial off/on. Run the comparison
separately in English and Korean. Note the actual reply language and audible
mid-word cuts. For a bilingual voice, repeat with that one voice in both
languages. If the service requires different voices, record both voice names.

The serial console emits one `ReplyAudio` line for each TTS start, once a
stop, close, error or abort has been observed and the software playback queues and
in-flight work drain. An overlapping start ends the previous row as
`superseded`; exclude it from completed-reply comparisons.

| Field | What it measures |
|---|---|
| `rx`, `state_drop` | Reply packets observed after TTS start and before the first end signal. The second count is the subset ignored while the application was outside the speaking state. |
| `seq_missing` | MQTT/UDP forward sequence holes attached to accepted packets. Ignore the gap before the first packet of a reply. `-1` means unavailable (WebSocket or fewer than two observed MQTT packets). |
| `queue_full_drop`, `queue_full_wait` | Full decode queue at admission, with one packet dropped or one producer wait. Stop/reset cancellations and already queued audio cleared on interruption are excluded from the drop count. |
| `writes`, `starvation`, `max_empty_ms` | Completed codec-write calls for tagged reply PCM. Between consecutive writes of the same reply, count empty output-queue waits at least as long as the preceding PCM frame and record the longest empty wait. Initial buffering, idle time after the last frame, and local prompts are excluded. Hardware DMA underruns and audible gaps require separate measurement. |
| `end`, `abort_to_drain_ms` | End reason and milliseconds from the local abort request to observed software drain, or `-1` when unavailable. Buffered sound can continue at the speaker. |

For interruption, trigger the same supported button or wake-word action during
a long reply on each build and record the resulting state and drain time. For
reconnect, close the audio session, open a fresh one, and confirm another
question receives an audible reply. A new session ID without a subsequent reply
only establishes a connection. Repeat this procedure on a second physical unit
when available. Share the numeric lines with build options and listening notes.

The [single-board device observations](tests/ai-audio-device-observations.md)
include per-reply counters, interruption and reconnect results for this trial.

### Host-side tests

The motion coordinate helpers can be tested without ESP-IDF hardware:

```bash
cmake -S tests -B build-host-tests
cmake --build build-host-tests
ctest --test-dir build-host-tests --output-on-failure
```

### Flash

```bash
idf.py flash
```

For a single web-burner/factory image, run this after a successful build.
`idf.py build` also generates and checks the assets image, so no prior flash is required:

```bash
idf.py merge-bin -o build/stackchan-grokbot-full.bin
```

The app-only image used by self-hosted OTA is `build/stack-chan.bin`.

## Regenerate the GrokBot atlas

The baker and the upstream GrokBot player/recipes are included under
`tools/grokbot/` and `third_party/grokbot/`.

```powershell
cd tools/grokbot
npm install
cd ../..
$env:CHROME_BIN = "C:\Program Files\Google\Chrome\Application\chrome.exe"
$env:SIZE = "200"
node tools/grokbot/bake.mjs
```

On macOS/Linux use `CHROME_BIN=/path/to/chrome SIZE=200 node tools/grokbot/bake.mjs`.
The generated file is written to
`firmware/main/assets/assets_bin/grokbot.atlas`. The baker can also use an
existing Playwright installation via
`PLAYWRIGHT_MODULE=/path/to/playwright`.

## Prebuilt firmware

`build/stackchan-grokbot-full.bin` is the merged 16 MB factory image for v1.6.2.1.

- Size: `16,523,791` bytes
- SHA256: `c3236f15449865b114609571ada78d0febded0c3605c64612e844d73c16dc822`
- App-only OTA image: `build/stackchan-grokbot-app.bin` (`3,800,032` bytes)
- App-only SHA256: `c305e33b9746d49444a7a9be4f0716a8fd7fd12db7f83bb989907092de00b7ef`
- Hardware: M5Stack StackChan, ESP32-S3 v0.2, 16 MB Flash
- Runtime verification: 53 clips loaded, audio and camera initialized, no crash.
  Idle playback targets 30 FPS. Listening/speaking use 24 FPS for smoother
  expressions, with the Opus decoder above display priority and a 360 ms playback
  queue. After an underrun, audio output prebuffers about 180 ms before resuming.

Flash the merged image at offset `0x0`:

```powershell
esptool.py --chip esp32s3 --port COMx --baud 460800 write_flash `
  --flash_mode dio --flash_freq 80m --flash_size 16MB `
  0x0 build/stackchan-grokbot-full.bin
```
