# Backup / Restore

Existing SD settings backup and restore.

## Quick Guide

- Use the existing SD settings backup action with writable SD.

- Restore only a trusted compatible settings backup and read the confirmation first. This is not a full-device flash restore.

## Availability and Equipment

Writable SD and a trusted compatible settings backup.

Included in the v0.5.0 Beta firmware bundle (runtime v0.4.69-dev).

- App-specific device and storage requirements

## What It Does

- Existing SD settings backup and restore.

## Settings and Controls

Settings > Backup offers backup and explicit restore scopes: all, Wi-Fi only or settings only. The existing SD backup path is /config/meowkit.cfg. Empty Wi-Fi settings do not automatically consent to restore.

- Settings > Backup offers backup and explicit restore scopes: all, Wi-Fi only or settings only. The existing SD backup path is /config/meowkit.cfg. Empty Wi-Fi settings do not automatically consent to restore.

## Logging and Export

- No additional export format or automatic logging is claimed for this entry.

## Known Limits

- The settings backup may contain plaintext Wi-Fi credentials: keep the SD private. Settings restore is not a complete firmware/partition recovery. Read restart confirmations before restoring.

- Not a separate public download.

## Technical Details

Software tested · hardware review open. Historical acceptance applies only to the stated version and scenario. No new hardware test is claimed by this website update.

### Source Reference

[src/system/config_sd.cpp](https://github.com/PussyKit-ESP32/PussyKit/tree/main/source/firmware/src/system/config_sd.cpp)
