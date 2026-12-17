# PussyPulse

Bring your Windows measurements to a small, dedicated MeowKit dashboard.

## Quick Guide

- Download the Windows Companion ZIP from GitHub Releases and verify its checksum. Extract it to a stable location.

- Close an older serial agent, connect MeowKit with a data cable, then double-click PussyPulse.exe. No Python runtime is required.

- Open PussyPulse on MeowKit. Check current measurements and N/A for unavailable sensors.

- Use the application exit action when finished. Enable optional Windows autostart only if you choose it.

## Availability and Equipment

Included in the v0.5.0 Beta firmware bundle (runtime v0.4.69-dev).

- Windows x64 Companion

- Compatible USB protocol/capabilities and data cable

## What It Does

- Windows x64 standalone Companion 1.0.1-dev sends CPU, RAM, GPU, disk and network measurements; temperatures, fans and battery depend on available sensor sources.

- Two-second scheduling, five-minute history, automatic detection/reconnect and protection against duplicate agents. Compatibility follows protocol/capabilities rather than a firmware-version allowlist.

## Settings and Controls

- Manual launch is the default. Optional autostart is off; use a stable extraction location. Avoid a simultaneous USB Dev serial controller.

## Logging and Export

- Sampling and device acknowledgements are separate measurements. Historical acknowledgements were partial; reconnect support is not a promise of loss-free delivery.

## Known Limits

- Unavailable temperatures, fans or other sensors show N/A.

- Historical Windows sampling passed; USB delivery acknowledgements were partial.

- Autostart is optional and off by default.

- No invented sensor values: unavailable data is N/A. Windows sensors and permissions vary; other operating systems and future incompatible protocols are not automatically supported.

## Technical Details

Windows/runtime partial acceptance · USB delivery finding open. Historical acceptance applies only to the stated version and scenario. No new hardware test is claimed by this website update.

- [Windows installation and compatibility](windows-companion.md)
