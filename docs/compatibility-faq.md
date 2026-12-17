# Compatibility & FAQ

## Which hardware?

MeowKit ESP32-S3 N16R8 with the approved partition layout. Other boards, flash sizes and wiring are not automatically compatible.

## Why does my device show v0.4.69-dev?

v0.5.0 Beta is the public release bundle; v0.4.69-dev is the actual unchanged firmware inside it.

## Is the browserinstaller available?

Yes, on the official HTTPS website. It offers guarded First Installation, Update and approved Recovery routes with physical confirmation and compatibility checks. Full-device restore is excluded. This local website review does not itself perform or prove an installation.

## Does every app have current hardware acceptance?

No. Each [application guide](application-guides.md) separates implemented behavior, historical evidence and remaining limits. Software tests and host renders are not hardware acceptance.

## Does PussyInk work with every printer?

No. Canon TS5050 SD-TXT/IPP/PWG Raster output was physically confirmed on v0.4.64-dev. Other printers and the bundled runtime need scenario-specific evidence. An open port does not prove document-format support. USB continuity and final IPP-job observability remain open.

## Does PussyFox measure distance or direction?

No. It displays measured RSSI, freshness and trends, affected by walls, interference and orientation.

## Why is a PussyPulse sensor N/A?

Windows may not provide that sensor, or permissions/hardware may not expose it. Missing acknowledgements are not proof of receipt or non-receipt.

## Are screenshots real hardware?

Each image has a provenance label. Existing host renders are shown for local design review, not current hardware evidence. No substitute UI images are generated when a capture is missing.

## Where do I ask for help?

Use the [official MeowKit Discord](https://discord.com/invite/jSKvJXFmMM) and [PussyKit Discussions](https://github.com/PussyKit-ESP32/PussyKit/discussions). Bugs and feature requests belong in Issues. Read the [security policy](security.md) before reporting sensitive findings.
