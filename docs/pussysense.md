# PussySense

Read the signals. Keep the evidence. A passive observation workspace for your MeowKit.

## Quick Guide

- Open PussySense and select Wi-Fi, BLE or IR. Allow several listening windows before interpreting a pattern.

- Open an observation to inspect its evidence, confidence and age. Filter rules or media to focus the list.

- Pause before saving a baseline. Mark expected items, acknowledge alerts or snooze when appropriate.

- Use the existing export action with an available SD card; choose anonymous sharing when publishing evidence.

## Availability and Equipment

Included in the v0.5.0 Beta firmware bundle (runtime v0.4.69-dev).

- MeowKit ESP32-S3

- SD card for stored evidence

## What It Does

- Wi-Fi: advertised security conflicts, saved-baseline changes, grouped deauthentication/disassociation, probe bursts, many-name activity, rapid name changes, sustained beacon bursts, correlated Karma-like replies, rogue-AP combinations and repeated spoofable PwnGrid advertisements.

- BLE: manufacturer pairing-pattern hints, Find My-like payloads and Flipper-like advertised names. Names and payload patterns are spoofable; an ordinary tracker or name hint alone does not qualify as a Cat Alarm.

- IR: decoded supported protocol, code, bit count and repeat information. A remote-control signal does not identify a malicious device.

- Cat Alarm requires a recent, enabled alert rule and eligible notification episode. Expected, acknowledged or silent states suppress it; the per-rule cooldown is 10 seconds. Busy, stale and low-battery outcomes can prevent playback.

- Beacon-burst evidence requires at least 40 beacons/second in two listening windows. A Karma-like confirmed pattern matches three requested names across at least two client addresses; benign misconfiguration remains possible.

## Settings and Controls

- Medium and rule filters; pause/resume; baseline save; expected/acknowledged/snoozed state; alarm sound and volume.

## Logging and Export

- Bounded evidence retention and JSON export under /pussysense. Anonymous-share and local-details exports have different privacy implications. Missing/busy SD and dropped/overwritten observations remain visible limitations.

## Known Limits

- Signals are evidence, not proof of a specific tool or attacker.

- No proof of attacker identity, portal content, precise location or all-channel coverage. A silent device cannot be detected from absent radio traffic.

## Technical Details

Software tested · hardware review open. Historical acceptance applies only to the stated version and scenario. No new hardware test is claimed by this website update.

### Code and Further Reading

- [src/system/pussysense/sense_model.cpp](https://github.com/PussyKit-ESP32/PussyKit/tree/main/source/firmware/src/system/pussysense/sense_model.cpp)

- [src/system/pussysense/alarm_policy.cpp](https://github.com/PussyKit-ESP32/PussyKit/tree/main/source/firmware/src/system/pussysense/alarm_policy.cpp)

- [src/app/pussysense/pussysense.cpp](https://github.com/PussyKit-ESP32/PussyKit/tree/main/source/firmware/src/app/pussysense/pussysense.cpp)
