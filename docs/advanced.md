# Technical setup and compatibility notes

This technical guide covers stable ESPHome 1.1. Use the [root README](../README.md) for the complete installation example.

# PalPulse for ESPHome

An independent **Powerpal BLE** external component for ESPHome and Home Assistant.
Runs locally on ESP32 with **ESP-IDF**. No Powerpal cloud dependency.

**Status: stable 1.1.** Promoted from the tested 1.1b3 component without runtime changes. Live readings and historical replay have been exercised on a physical meter. Other hardware and outage scenarios still require verification. Keep a backup of working firmware and the existing NVS checkpoint.

## Features

- Direct Powerpal BLE pairing, characteristic discovery and notifications
- Timestamp-correct watts, native-minute historical replay and live pulse watts
- Versioned per-meter NVS checkpoint with backwards-compatible v1 recovery
- Duplicate/out-of-order rejection, bounded catch-up and conservative daily totals
- Cumulative energy, daily energy, battery and watts as ordinary ESPHome sensors
- C++ unit tests, sanitizers and an ESPHome 2026.12.2 ESP-IDF build workflow

## Configuration

Keep the same `esphome.name` and the same sensor names as the existing device
to preserve Home Assistant entity IDs. Do **not** run two BLE bridges against
the meter simultaneously.

```yaml
external_components:
  - source: github://iamhasantan/palpulse-esphome@1.1
    components: [powerpal_ble]
    refresh: 0s

esp32_ble_tracker:

ble_client:
  - id: powerpal_client
    mac_address: !secret powerpal_mac_address

time:
  - platform: homeassistant
    id: ha_time

sensor:
  - platform: powerpal_ble
    ble_client_id: powerpal_client
    pairing_code: !secret powerpal_pairing_code
    notification_interval: 5
    pulses_per_kwh: 3200  # replace with your meter's calibration
    time_id: ha_time
    live_power: true
    power:
      name: "Powerpal Power"
    energy:
      name: "Powerpal Total Energy"
    daily_energy:
      name: "Powerpal Daily Energy"
    battery_level:
      name: "Powerpal Battery"
```

This fragment requires the normal `esphome:`, `esp32:`, `wifi:`,
`logger:` and `api:` blocks. Set `esp32.framework.type: esp-idf`.
`ci-powerpal.yaml` has an example using **fake** credentials and device
values. It is exclusively for validation, not direct installation.

Replace the branch ref with a reviewed commit SHA when testing firmware.

## HACS companion: timestamped historical energy

The optional [PalPulse Home Assistant](https://github.com/iamhasantan/palpulse-homeassistant)
HACS integration can import complete native-minute record sequences as correctly
timestamped, hourly **external** energy statistics. It does not overwrite the
ordinary Total Energy sensor or Home Assistant recorder history.

To enable reliable historical delivery, add to the **existing** YAML blocks:

```yaml
api:
  homeassistant_services: true  # retain your existing encryption and reboot options
  custom_services: true

sensor:
  - platform: powerpal_ble
    history_events: true        # retain all your existing sensor options
    reliable_history: true
```

Within the Home Assistant ESPHome device's configuration, enable
**Allow the device to perform Home Assistant actions** or events will not arrive.
The event name is `esphome.palpulse_record`. Each event contains
`meter`, original `timestamp`, `pulses`, `total_pulses`, and
`pulses_per_kwh`. No pairing code or cloud API key is transmitted.

History events are opt-in. Reliable history keeps a separate persisted acknowledgement cursor and retains unacknowledged records for replay from the meter buffer. Best-effort history without reliable mode is not acknowledged. The matching companion can also request bounded historical ranges without moving the live counter or ACK cursor; status events report acceptance, reading, batch emission and completion or failure. A completed firmware stream does not guarantee receipt by Home Assistant. The integration never invents missing electricity readings.

Do **not** select both existing Powerpal Total Energy and the new external
statistic as two grid consumption sources. Test the new external statistic
independently before switching your Energy dashboard.

## Compatibility

Existing `powerpal_ble` YAML configuration keys remain supported:
`pairing_code`, `pulses_per_kwh`, `notification_interval`, `time_id`,
`live_power`, `power`, `energy`, `daily_energy`, `battery_level`.
The old `log_api_key: true` option is intentionally rejected: cloud
API credentials must never be printed by the component.

### NVS checkpoint compatibility

PalPulse retains the existing NVS namespace and `checkpoint` key along with
the 40-byte v1 checkpoint format. These on-device identifiers remain unchanged
to protect previously recorded energy totals. It validates meter identity,
calibration, magic and schema version. If a checkpoint is incompatible, it
leaves the existing NVS data untouched and **withholds updated total energy**.

On empty NVS, only the most recent meter batch is used as the initial baseline,
not an invented lifetime offset. Do not erase NVS during an upgrade or test.

Total energy is only published after the corresponding cursor and pulse count
have been durably checkpointed. Daily energy is withheld during historical
catch-up and when a trustworthy local day is unavailable. Home Assistant's
historical statistics database is never directly modified.

### Current limitations

Hardware connection timing, clock setting after power loss, battery updates,
midnight rollover and reconnect/replay need on-device testing. Failed or
timed-out stream requests are retried. At most 30 native-minute records are
requested per stream. Advanced diagnostics, cloud-history import and other
forks' extra sensor types are intentionally out of scope.

## Build and test

```sh
make test
python -m pip install "esphome==2026.12.2"
esphome config ci-powerpal.yaml
esphome compile ci-powerpal.yaml
```

See [test plan](TEST_PLAN.md), [source provenance](PROVENANCE.md)
and [changelog](../CHANGELOG.md).

## Credit and licence

PalPulse's BLE client, ESPHome integration and history-event sender were
implemented independently for this project, not copied from third-party BLE
integrations. Measurement and checkpoint algorithms were developed as original
work in an earlier prototype and refined here. Their development history is
recorded in [PROVENANCE.md](PROVENANCE.md), alongside appropriate credit
for publicly documented Powerpal protocol research.

Source is offered under [MIT](../LICENSE). Compiled ESPHome firmware also contains
third-party runtime dependencies and may have additional GPL obligations.
