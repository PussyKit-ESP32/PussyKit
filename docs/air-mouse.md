# Air Mouse

IMU cursor control, clicks and touch-scroll over BLE HID.

## Quick Guide

- Connect a host that supports BLE HID and select Air Mouse.

- Use IMU movement for cursor control and the existing click/touch-scroll controls.

- Disconnect or exit when finished; test against a non-sensitive host window.

## Availability and Equipment

MeowKit IMU and a compatible BLE HID host.

Included in the v0.5.0 Beta firmware bundle (runtime v0.4.69-dev).

- MeowKit; app-specific USB/BLE/SD requirements

## What It Does

- IMU cursor control, clicks and touch-scroll over BLE HID.

## Settings and Controls

- BLE HID sends cursor movement, click actions and touch scrolling to a paired host; the BMI270 supplies movement. Hold B exits.

## Logging and Export

- No additional export format or automatic logging is claimed for this entry.

## Known Limits

- Requires host BLE HID support. Radio connection and host permissions can affect control.

## Technical Details

Included in build · hardware acceptance open. Historical acceptance applies only to the stated version and scenario. No new hardware test is claimed by this website update.

### Source Reference

[src/app/app_06/air_mouse.h](https://github.com/PussyKit-ESP32/PussyKit/tree/main/source/firmware/src/app/app_06/air_mouse.h)
