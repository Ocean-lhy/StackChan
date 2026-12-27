# StackChan GrokBot OTA

The Xiaozhi service endpoint remains responsible for activation, time and
MQTT/WebSocket configuration. The firmware ignores its `firmware` object.

Firmware OTA uses `stackchan-grokbot.json` on the `main` branch. The manifest
points to the app-only image (`stackchan-grokbot-app.bin`) attached to a GitHub
Release. The app-only image is flashed to the inactive OTA slot; the full image
(`stackchan-grokbot-full.bin`) is only for factory flashing and M5Burner.

After publishing a new GitHub Release, update the manifest version and URL in
`ota/stackchan-grokbot.json`. Keep the version monotonically increasing
(for example `1.6.2.1`, `1.6.2.2`) because the firmware compares dot-separated
decimal segments.
