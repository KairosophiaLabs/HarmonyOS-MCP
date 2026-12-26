# HarmonyOS-MCP v0.2.3

[中文发行说明](RELEASE_NOTES.zh-CN.md) · [Changelog](CHANGELOG.md) · [Guide](README.md)

This release targets HarmonyOS 7.0 PC. All 47 tools and existing Windows x64 configurations remain available.

## Changes

- Reserve devices across processes, restrict local emulators by name and track session resources. Protect held buttons, sampling jobs, instances and forwarding rules.
- Retry hidden-window checks within the original timeout if the process exits before its window disappears. A missing owner resets the stable-sample count.
- Batch high-frequency loopback `window_trace` queries, retain monotonic timestamps and discard unfinished tail samples at the deadline.
- Recheck for fresh graphics frames when the emulator is busy. Report interval percentiles, duplicate frames, backends and writer wait times.
- Pin local captures to the allowlisted process, select only eligible connected devices and retain protection for uncertain port forwarding changes.
- Report failed manifest writes, pace batched queries, give fresh compositor frames a chance to arrive before a synchronous snapshot and report long intervals.

## Upgrade and use

1. Verify `harmonyos-mcp-0.2.3-windows-x64.zip` or `harmonyos-mcp-0.2.3-source.zip` against `SHA256SUMS.txt`. Extract to a fresh folder. Stop the old server and point the client to the new executable.
2. Check `--version`, `tools/list` and `env_doctor`. Give each client its own process and separate project, cache and instance directories. Optionally set `reservedDevice` for exclusive access or `allowedEmulators` for a local allowlist. Inspect recorded resources with the `list` action of `job_status`.
3. Trace, capture and drag through the same session. Align samples using `startTickMs + tMs`. Inspect `statistics` and `manifest.json` for interval distributions, load and repeated files.

## Limits

Device coordination covers current servers in one Windows login session. Direct HDC clients do not participate. Exiting releases kernel reservations. Manage persistent instances and port rules separately. Heavy load can still produce long intervals. Host arrival times can differ from guest render times. Local BMP capture requires a visible, unminimized emulator window and remains capped at 768 MiB per job. The bundled demo was recorded with v0.2.2.

Candidate validation covers discovery of 47 tools and 46 positive functional checks. For `emulator_image_install` only rejection without confirmation was checked. Tests used an existing image and skipped installation. The eight-hour stability run is deferred. Earlier candidate runs under load recorded window sampling gaps of 987 ms and capture gaps of 648 ms. Fixed sampling rates and hard real-time timing are not guaranteed.

## Distribution

Bundled examples are distributed with this project under GPL-3.0-only. Their development dependencies `@ohos/hypium` 1.0.21 and `@ohos/hamock` 1.0.0 declare Apache-2.0. ohpm retrieves them separately. Neither implementation is bundled. Users supply DevEco Studio, the HarmonyOS SDK, HDC, system images and Windows components under their respective terms. The x64 program statically links the MSVC runtime.

The copyright holders authorized the GPL-3.0-only reissue of historical snapshots. Earlier downloads may retain the original MIT text. Existing grants remain unaffected.
