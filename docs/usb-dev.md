# USB Dev

A developer interface for observing and controlling supported workflows through USB.

## Quick Guide

- Open USB Dev on MeowKit and physically enable a session.

- Use documented HELLO/CAPS to identify the device and supported capabilities.

- For trusted Windows control, use existing pairing and CLAIM. Browser one-time physical approval is a separate path.

- Observe screen/appstate and logs to verify a permitted action independently; close the lease when finished.

## Availability and Equipment

Included in the v0.5.0 Beta firmware bundle (runtime v0.4.69-dev).

- USB data cable

- Physical dev-session enable; trusted pairing for active control

- Existing Windows controller for supported actions

## What It Does

- Runtime identification, supported screen/state observations, logs/exports and bounded policy-controlled input.

- Physical enable, trusted sessions and app-specific policy. Some apps, including PussyInk, may refuse remote input.

## Settings and Controls

- Physical session enable, documented pairing/CLAIM and one-time browser confirmation. No arbitrary device shell.

## Logging and Export

- Use documented device-derived status, screenshots and logs; an acknowledgement alone is not action verification. Remove secrets and private identifiers before sharing.

## Known Limits

- Not every application allows remote input.

- No arbitrary device shell or automatic flash permission.

- USB Dev enable does not authorize firmwarewrite or erase. Preserve Flashguard and explicit physical confirmation. Concurrent serial agents can conflict.

## Technical Details

Historical v0.4.52 control evidence · .65 review open. Historical acceptance applies only to the stated version and scenario. No new hardware test is claimed by this website update.

### Code and Further Reading

- [src/system/devlink/devlink.cpp](https://github.com/PussyKit-ESP32/PussyKit/tree/main/source/firmware/src/system/devlink/devlink.cpp)

- [Developer Center](developer-center.md)
