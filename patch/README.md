<!-- SPDX-License-Identifier: MPL-2.0 -->

# Patch status

Last audited on 2026-11-03 against Zephyr 4.5.0 and the Rust revision pinned in
[`west.yml`](../west.yml):

- Zephyr `41d10b59730406bbab4ca9f1fbbe9e96aafb4966` (`v4.5.0`)
- Zephyr Rust module `6823b690ed2daf636323cbb8a10447d142752e1f`

Toolchains: Zephyr SDK 1.0.1, Rust 1.97.1, and esp-rs 1.95.0.0. The Dockerfile uses
Zephyr CI image v0.29.4 and installs those Rust versions explicitly.

Every retained patch applies cleanly at those revisions and is exercised by at least one OSKey
build configuration.

| Patch | Why it is still required |
| --- | --- |
| `esp32-virtual-efuse.patch` | Includes the HAL declaration used by Zephyr's virtual-eFuse flash-encryption path. Without it, the documented MCUboot virtual-eFuse configuration fails with an implicit-function-declaration error. |
| `fido/oskey.patch` | Connects Zephyr's FIDO core to OSKey wallet-backed credential creation, validation, signing, authorization context, and reset policy. Zephyr's custom UP, storage, and attestation backends do not provide an equivalent credential-crypto hook. |
| `fido/usb-busy.patch` | Adds per-CID ownership to upstream's active-transport tracking. Keeps a CBOR channel active until core processing completes, rejects concurrent channels, and scopes CANCEL to the active channel. Releases the channel when the receive callback rejects enqueueing. |
| `fido/keepalive.patch` | Runs keepalive work on the HID receive queue when native_sim and USB/IP are enabled. Other builds use the standard system work queue. |
| `usb-dwc2-zlp-cache.patch` | Avoids forwarding a zero-length IN transfer to the cache-maintenance backend. The ESP cache driver still lacks a zero-length guard. |
| `xpt2046-drag.patch` | Samples held contacts every 10 ms and masks conversion interrupts during SPI reads, providing continuous drag coordinates and release events. |
| `rust.patch` | Adds esp-rs Xtensa targets and `build-std`, makes generated configuration usable on 32-bit targets, and routes large Rust allocations to ESP PSRAM while retaining upstream aligned allocation. Allocation and deallocation select the heap using the original layout size. Guards generated GPIO key accessors with `CONFIG_GPIO` so GPIO-disabled builds remain valid. |

Removed patches:

- `tf-psa-threading.patch`: OSKey now selects a TF-PSA user configuration and provides the
  Zephyr synchronization backend in `src/security/psa/`. Custom TF-PSA user configuration
  headers can include `oskey_psa_config.h` to use this backend.
- `fido/change-pin.patch`: upstream commit `13c6f3432012f48dbe90bf8be64954e6f226709e`
  implements CTAP `changePIN` and adds a decrypted PIN-hash length check to the previous
  implementation; use the upstream implementation.
- `lvgl-native-sim-benchmark.patch`: OSKey now supplies LVGL with Zephyr Native Simulator's
  pseudo-host real-time clock through `lv_tick_set_cb()`, so LVGL itself needs no modification.
- `video-rgb565x-bpp.patch`: OSKey's GC0308 driver sets its RGB565X pitch and buffer size directly;
  the project does not rely on Zephyr's generic bits-per-pixel helper for this capture path.

## Reproduce the workspace

OSKey's manifest imports all dependencies from the pinned stable Zephyr revision and overrides
the Rust module with its separately validated upstream revision. This preserves the newer
Rust build APIs, panic crate, aligned allocator, and mutex soundness fixes. Do not update
individual HAL or crypto modules to unrelated branch heads.

With west and its Python environment installed, create a workspace:

```sh
mkdir zephyr-project
cd zephyr-project
git clone --recursive https://github.com/butterfly-community/oskey-firmware oskey
west init -l oskey
west config manifest.group-filter -- +optional
west update
west blobs fetch hal_espressif
python3 oskey/patch/apply.py "$PWD"
```

For an existing workspace, preserve local changes before updating. Remove the current patches
with `python3 patch/apply.py "$ZEPHYR_WORKSPACE" --reverse`, using the script and patches from
the current version of OSKey, before switching to a new OSKey revision. For older checkouts
without this helper, save tracked and untracked changes in both `zephyr` and `modules/lang/rust`
(for example with `git stash push -u`) before upgrading. Do not restore the old patch stack
over the new one: some changes are now upstream.

Set `ZEPHYR_WORKSPACE` to the workspace directory and run from the updated OSKey source directory
after loading the development environment:

```sh
west config manifest.path "$(realpath --relative-to="$ZEPHYR_WORKSPACE" "$PWD")"
west config manifest.file west.yml
west config manifest.group-filter -- +optional
west update
west blobs fetch hal_espressif
python3 patch/apply.py "$ZEPHYR_WORKSPACE"
```

The script verifies both pinned revisions before modifying files and skips patches already in
the requested state. Once the workspace matches the pinned revisions, repeating `west update`
does not require removing the patches.

The Rust patch retains upstream's aligned allocator and mutex fixes alongside OSKey's Xtensa
and PSRAM support. The application links the separate `zephyr-panic` crate, implements the
FIDO user-presence reset callback, and selects LVGL colors through `LV_COLOR_FORMAT_DEFAULT`.

## Validation

- All 72 active west projects match their manifest revisions.
- Patch application, repeated application, removal, and reapplication succeed.
- ESP32-S3 and native_sim builds cover NXP enabled and disabled; additional builds cover
  FIDO/USB, MCUboot virtual eFuses, and the display/audio/camera/IMU configuration.
- ARM `nucleo_f401re` builds with GPIO disabled, exercising the Rust devicetree guard.
- The complete `build.ts` release matrix passes: all 14 ESP32, ESP32-S3, STM32, and nRF52840
  configurations build successfully.
- NXP: 5 C suites pass normally and with ASan/UBSan; Rust adapter: 1 test passes.
- PSA action tests: 46 pass with `--test-threads=1`; integration runner: 2 tests pass.
- Input regressions cover XPT2046 movement, release, repeated contacts, SPI recovery, and
  conversion interrupt edges. Product keyboard tests verify held input, layout switches,
  separate taps, and single-action backspace through LVGL pointer events.
- native_sim UART: 20 wallet/protocol tests pass with NXP disabled; 7 protocol tests pass
  with NXP enabled and another 7 pass with the FIDO/USB/display configuration.

Run the driver regressions after loading the development environment:

```sh
west twister -T src/tests/input -p native_sim/native/64 \
  --outdir build/test-input --inline-logs
```
