# MQTT and Post-Quantum Cryptography Benchmarks

Firmware and CSV results for standalone cryptography and MQTT transport
experiments on three microcontroller platforms. Each board has a PlatformIO
project; the projects share the first-party `measurement_common` module.

## Projects

| Directory | Target | PlatformIO environment |
| --- | --- | --- |
| `ESP-32 MQTT PQC tests/` | ESP32 | `esp32dev` |
| `ESP12E MQTT PQC project/` | ESP8266 / NodeMCU | `nodemcuv2` |
| `Arduino UNO R4 Wifi/` | Arduino UNO R4 WiFi | `uno_r4_wifi` |
| `measurement_common/` | Shared timing, heap/stack measurements and build metadata | Used by all three projects |

The board folders contain `src/`, `include/`, `platformio.ini` and dated
`results/` directories. First-party build helpers and regression tests are
included where present. The UNO project also contains a small `serial_probe/`
diagnostic. Directory names are preserved because build scripts and dependency
paths refer to them.

## Experiments

Select the experiment through `build_flags` in the board's `platformio.ini`:

| Setting | Experiment |
| --- | --- |
| `EXPERIMENT_MODE=1` | Standalone crypto benchmarks: enabled KEMs and classical X25519; available algorithms depend on the board and build flags |
| `EXPERIMENT_MODE=2` | MQTT publish/subscribe loopback over the selected transport |
| `MQTT_EXPERIMENT_TRANSPORT=0` | Alternate between the three MQTT transport modes |
| `MQTT_EXPERIMENT_TRANSPORT=1` | TLS 1.3 with X25519 + ML-KEM-768 hybrid key exchange |
| `MQTT_EXPERIMENT_TRANSPORT=2` | TLS 1.3 with classical X25519 key exchange |
| `MQTT_EXPERIMENT_TRANSPORT=3` | Plain MQTT |

Crypto build options include ML-KEM-512, HQC-1, NTRU-HPS-2048-509 and
FrodoKEM-640-SHAKE. A source option does not establish that a board can run the
algorithm successfully; inspect the selected flags, memory constraints and
recorded outcomes. Standalone ML-KEM-512 and hybrid TLS ML-KEM-768 are different
configurations and should be reported separately.

## Build and run

The repository contains experiment code and data, rather than bundled
third-party library distributions. Before building:

1. Install PlatformIO and the toolchain for the selected board.
2. Restore compatible external dependencies at the paths referenced by its
   `platformio.ini`: a sibling `wolfssl/` checkout at the repository root,
   board-specific liboqs headers/archives under the board's `lib/` directory,
   and Monocypher where required by the selected crypto configuration.
   PubSubClient and `measurement_common` are also declared in `lib_deps`.
   The UNO `scripts/build_liboqs.ps1` and `cmake/` files provide build support;
   external library sources and compiled archives are deliberately untracked.
3. From the selected board's directory, copy the placeholder header and edit
   the copy with your Wi-Fi credentials and MQTT broker address:

   ```powershell
   Copy-Item include/local_network_config.example.h include/local_network_config.h
   ```

   Set `WIFI_SSID`, `WIFI_PASSWORD` and `MQTT_BROKER_HOST` in
   `include/local_network_config.h`. This populated header is ignored by Git;
   commit only `local_network_config.example.h`. Create a local header in
   each board project you build. Existing build-flag definitions still take
   precedence over the header defaults.
4. Provide a reachable MQTT broker. The current transport defaults use port
   1883 for plain MQTT and 8883 for TLS. Hybrid mode requires a broker/TLS stack
   supporting the configured hybrid key exchange.
5. Select the experiment, enabled algorithms and measurement mode, then build
   and upload from the board's directory. For example:

```powershell
cd "ESP-32 MQTT PQC tests"
pio run -e esp32dev
pio run -e esp32dev -t upload
pio device monitor -b 115200
```

Repeat using `nodemcuv2` or `uno_r4_wifi` in the corresponding directory.
Configure the serial port for your machine when necessary. Firmware emits
JSON records on the serial monitor, including build configuration and samples.
This source archive does not include the external libraries needed for an
out-of-the-box build. Match library/toolchain versions and settings to the
recorded build metadata when attempting to reproduce a particular result set.

## Results

The main dated result sets are:

| Board | Directory | Crypto samples | MQTT samples |
| --- | --- | ---: | ---: |
| ESP32 | `ESP-32 MQTT PQC tests/results/esp32_2026-09-23/` | 270 | 180 |
| ESP8266 / NodeMCU | `ESP12E MQTT PQC project/results/nodemcu_2026-09-24/` | 90 | 180 |
| Arduino UNO R4 WiFi | `Arduino UNO R4 Wifi/results/2026-09-25/` | 90 | 120 |

These are retained CSV row counts, not a statement that all rows are successful
or independent repetitions. The UNO MQTT result set contains X25519 TLS and
plain MQTT samples; hybrid rows were excluded from that export. The earlier
UNO `results/2026-09-18/` CSVs and the two board-level `experiment*.csv` files
are preserved as separate captures; do not append them to the later data
without checking for overlap.

| CSV | Contents |
| --- | --- |
| `experiment_1_crypto.csv` | Retained standalone cryptography samples |
| `experiment_2_mqtt.csv` | Retained MQTT samples by transport |
| `build_configurations.csv` | Captured startup/build settings, including nested JSON metadata |
| `summary.csv` | Per-group summaries of successful retained samples |
| `selection_counts.csv` | Input, warm-up, cap/exclusion and retained counts |
| `selection_audit.csv` | Keep/exclude decisions and source references |

The current main exports retain the latest 30 post-warm-up crypto samples per
group and the latest 60 MQTT samples per included transport. Consult the audit
and configuration CSVs for the exact grouping and exclusions. Dated folder names
refer to export organization, not necessarily measurement dates. CSVs preserve
their original units and missing values; blank/null entries are not zero.

Exporter scripts are included as source code, but their original text captures
are excluded from this repository. Rerunning an exporter requires restoring
those local inputs. Do not infer raw observations from the summary CSVs.

## Interpreting measurements

- `_us`, `_ms` and `_b` denote microseconds, milliseconds and bytes.
- `MEASUREMENT_DIAGNOSTICS=0` selects timing runs; `1` enables heap/stack
  instrumentation. The checked-in configurations currently enable diagnostics.
  Keep diagnostic and clean timing runs separate, and disable UNO startup/TLS
  debugging before collecting clean timing baselines.
- Heap/stack values describe the recorded observation method and scope, not
  guaranteed whole-device peaks. UNO measurements cover the main MCU rather
  than the separate Wi-Fi coprocessor.
- `cycles_est` and `energy_uj_est` are estimates. Failed connection attempts,
  invalid cycle counts and unavailable energy measurements must not be treated
  as successful measurements or zero-cost operations.
- Preserve handshake measurement boundaries, build metadata and source groups
  when comparing captures. The current shared module uses measurement schema 2;
  older CSVs are not automatically measurements from the current source revision.
- The current `MQTT_TLS_INSECURE=1` configuration disables peer-certificate
  verification for the laboratory experiments; it is not an authenticated
  production TLS configuration. The hybrid `ss_b` field is preserved as logged
  and should not be interpreted as the combined hybrid shared-secret size.

## Publication contents

The root `.gitignore` uses an allowlist. It keeps first-party firmware, shared
measurement code, build configuration/helpers, tests, result CSVs, exporter
scripts and this README. It excludes downloaded libraries, compiled artifacts,
agent/editor metadata, certificates/private keys, local credentials, documents,
logs and raw text captures. Ignored files remain available locally.

New experiment roots and file types require an explicit allowlist entry.
`.gitignore` does not remove files from existing Git history or hide secrets
embedded in an otherwise included source file. Review `git status --short`
and the staged file list before publishing.
