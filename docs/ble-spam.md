# BLE Spam

BLE advertisement testing in an authorized environment.

## Quick Guide

- Use only an explicitly authorized isolated test environment.

- Review the existing advertisement mode before starting; stop the app when finished.

## Availability and Equipment

An explicitly authorized BLE test environment and compatible test receiver.

Included in the v0.5.0 Beta firmware bundle (runtime v0.4.69-dev).

- MeowKit; app-specific USB/BLE/SD requirements

## What It Does

- BLE advertisement testing in an authorized environment.

## Settings and Controls

- Existing selectable advertisement presets cover name/advertisement tests and Apple, Android, Samsung and Windows-style pairing notifications. Review the selected preset and ACTIVE/IDLE state; stop deliberately.

## Logging and Export

- No additional export format or automatic logging is claimed for this entry.

## Known Limits

- This transmits BLE advertisements and can disrupt nearby devices. Preset labels are not a guarantee of effects on every OS version. No delivery receipt is claimed.

## Technical Details

Included in build · hardware acceptance open. Historical acceptance applies only to the stated version and scenario. No new hardware test is claimed by this website update.

### Source Reference

[src/app/app_07/ble_spam.cpp](https://github.com/PussyKit-ESP32/PussyKit/tree/main/source/firmware/src/app/app_07/ble_spam.cpp)
