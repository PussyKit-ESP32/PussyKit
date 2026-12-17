# Bad USB

Local DuckyScript execution through USB HID or BLE keyboard.

## Quick Guide

- Use only a host you own or are authorized to control.

- Review the local DuckyScript before selecting the existing USB HID or BLE keyboard route.

- Run only a known harmless script; leave the app when finished.

## Availability and Equipment

A compatible authorized USB HID or BLE host; reviewed local scripts.

Included in the v0.5.0 Beta firmware bundle (runtime v0.4.69-dev).

- MeowKit; app-specific USB/BLE/SD requirements

## What It Does

- Local DuckyScript execution through USB HID or BLE keyboard.

## Settings and Controls

- The existing local DuckyScript workflow controls the selected USB HID or BLE keyboard route. Review scripts before execution and choose the intended authorized host.

## Logging and Export

- No additional export format or automatic logging is claimed for this entry.

## Known Limits

- Scripts type into the host and may perform consequential actions. A transmitted keystroke is not independent proof of a host-side result.

## Technical Details

Included in build · hardware acceptance open. Historical acceptance applies only to the stated version and scenario. No new hardware test is claimed by this website update.

### Source Reference

[src/app/app_08/badusb.cpp](https://github.com/PussyKit-ESP32/PussyKit/tree/main/source/firmware/src/app/app_08/badusb.cpp)
