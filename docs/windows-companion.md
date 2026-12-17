# PussyPulse Windows Companion
Prepared version: **1.0.1-dev**, standalone Windows x64. [Download the Windows Companion ZIP](https://github.com/PussyKit-ESP32/PussyKit/releases/download/v0.5.0-beta/PussyPulse-Windows-1.0.1-dev.zip).
## Installation
- Download the released package and verify its published checksum.
- Extract to a stable location and double-click PussyPulse.exe.
- Connect a compatible MeowKit/data cable. Detection and reconnect use protocol/capability support, not a hard firmware-version allowlist.
- No separate Python installation or version-bound startup script is required by the product.
- Optional Windows autostart is off by default; enable only by explicit choice.
## Avoid conflicts
Only one active serial agent. Close an older agent before starting the Companion; avoid simultaneous active USB Dev control. This site kills no processes, changes no autostart and installs no drivers.
## Measurements and evidence
Existing scheduling targets two seconds and five-minute history. CPU/RAM/GPU/disks/network and available temperatures/fans/battery depend on actual sources; missing values are N/A.
Historical sampling, software reconnect and clean exit passed, but device delivery ACKs were partial. Other Windows versions and physical cable/driver interruption are not automatically accepted.
