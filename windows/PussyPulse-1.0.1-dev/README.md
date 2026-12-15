# PussyPulse for Windows

Double-click PussyPulse.exe. No Python, PowerShell command or startup script is needed.
Windows 10/11 with .NET Framework 4.8 is required. GPU counters additionally require a
compatible Windows graphics driver. This is Windows application 1.0.0-dev; firmware
compatibility is negotiated using identity/capabilities and Pulse schema 1, not a firmware version.

## Quick start

1. Extract the complete ZIP into a folder.
2. Connect your MeowKit with a USB data cable and open its existing PussyPulse app.
3. Double-click PussyPulse.exe. With one compatible device it is selected automatically.
   With several, choose a device in the selector. A missing pinned device never silently
   switches to another board. Composite USB interfaces resolve to the physical parent identity.
4. View live metrics, their actual source and state. Select a row to view its five-minute history.
5. The status shows identification, connection and device acknowledgements. Local metrics
   continue when the board is absent; Device ACKs increase only after a validated device reply.

Open PussyPulse on MeowKit is required: this client does not bypass device navigation or pairing.
No device flash, reset, SD access, Wi-Fi action, portal action or printer action is performed.

## Everyday controls

- Refresh devices: re-read available runtime devices.
- Pause / resume USB: explicitly release the port for USB Dev, then reconnect automatically.
- Sources: choose a GPU counter adapter, physical disk or network interface. Automatic network
  chooses an available non-filter counter with greatest activity initially and keeps that source;
  it is not an aggregate or a promise to follow the default route.
- Hide to tray: keep running in the background. Double-click the tray icon to show the window.
- Exit, the window close button, or Exit in the tray: stop and release the port.
- Export diagnostics: save current source/state, 150 samples and ACK metadata to a local JSON file.
  It contains PC telemetry/device identity; keep it private if sharing is not intended.

A single per-user-session instance is shared with the legacy agent. Exit an old agent before
starting this application. A second launch cannot create another active background agent.

## Optional stable installation and login startup

Manual portable startup is the default. Start at Windows login is OFF on a clean profile.
Nothing changes just because the application runs.

Install for this user copies only the EXE to:

    %LOCALAPPDATA%/PussyKit/PussyPulse/Client/PussyPulse.exe

This path never includes a firmware version. Config.ini stays in the parent PussyPulse folder.
The existing device preference/configuration is preserved. No installation is required to run.

To enable autostart, explicitly check Start at Windows login and confirm the in-app prompt.
The app installs its EXE at the stable path and registers a per-user Run entry. No administrator
rights or password are needed for a fresh installation. Uncheck it to remove only its own entry.

If the known legacy PussyKit PussyPulse scheduled task exists, enabling startup asks for explicit
migration. Its target is validated before disabling that task. Unexpected targets, unknown state
or Windows access denial stop migration rather than create competing agents or auto-elevate.
If an old administrator task cannot be disabled, remove/disable only that legacy task explicitly
in Task Scheduler, then retry. Existing legacy startup is never changed on an ordinary launch.
A real login-start acceptance still requires the user to enable it and sign in again.

## Measurements and limitations

CPU, RAM and battery use Windows read-only APIs. Disk, network and GPU use bounded bulk PDH
queries with English counter paths, independent of the Windows display language. GPU load is
the busiest engine of the chosen LUID; DXGI associates that LUID with the physical adapter name.
It is not a sum of unrelated GPUs, total GPU memory or an invented temperature.

There are two-second sampling slots and 150 history points (five minutes). Warm-up, stale,
access-denied and provider errors remain distinct. N/A means no valid measurement, not zero.
Provider initialization runs off the UI/USB thread. There is one outstanding job per provider;
no overlapping timeout retries. Overdue results are discarded and completed jobs can recover
with bounded cooldown. Provider duration and errors are visible in the window.

Temperatures, fans and advanced VRAM sensors depend on a supported local provider. No sensor
DLL or kernel driver is bundled or installed. The retained optional legacy provider is disabled
by default. The Sources dialog can explicitly enable it when the documented, independently
cleared OpenHardwareMonitorLib.dll is supplied locally with SHA256:

    c0c0c4b4e0c5958c2d6608b94c32c52107576fb34504820caa9b191f15757414

The actual required hash is documented in source; do not download arbitrary substitutes.
Some hardware/providers need permissions unavailable to the standard client; no automatic
elevation occurs. Missing temperatures/fans stay N/A. Legacy OHM GPU support covers its
NVIDIA/AMD sensor classes; Intel GPU load uses Windows counters instead. Storage temperature
remains unavailable without reliable disk/source correlation.

## Troubleshooting

- No device: check the USB data cable, runtime mode and Device Manager.
- Open PussyPulse on MeowKit: the identity responded, but the display app is not ready.
- COM busy: pause or exit the other USB Dev/serial client, then resume Pulse.
- Incompatible protocol: use a device that supports the negotiated Pulse schema. A newer
  firmware version alone is never rejected. Actual future-firmware compatibility is not
  claimed until tested; protocol fixtures cover compatible and incompatible replies.
- Sensor warming up: allow initial counter collection. Inspect provider durations/errors.
- N/A: inspect State and Source. Do not equate missing data with a broken physical device.
- Source changed: descriptors are rebound through a new verified session; device history
  is cleared to prevent mixing sensors. PC history marks missing states rather than zero.
- Config.ini error: correct the reported file entry and restart; no silent device switch occurs.

## Remove

Disable this application's login startup in its window, then Exit. Delete the extracted folder
or the installed Client EXE when no longer running. Keep or remove your own Config.ini explicitly.
No machine-wide uninstall, registry cleaner or firmware operation is needed.

## License, dependencies and developer source

Derived from koogar/HardwareSerialMonitor (GPL-2.0; source mirror Len-china, commit
5560f0b0ddcb27db3aae6420b3d6247697e48e63). LICENSE.txt and complete used source accompany
this package. Windows/.NET, PDH, DXGI and Configuration Manager are OS components and are not
redistributed. No optional OHM binary/driver or private project history is included.

Developer rebuild (not needed to run): extract source.zip, then run its build-client.py using
Python 3 on Windows with .NET Framework compiler installed. The build executes only offline
fixtures and does not install, start the product, change startup or open serial ports.
For automated local acceptance only, --diagnostics <local JSON path> exports a bounded live
snapshot to that explicit file. Normal double-click use needs no arguments or scripts.

Only 64-bit Windows has been tested. Restart after adding an optional sensor provider.

## 1.0.1 development update

Sampling runs on a separate thread with absolute two-second deadlines. USB ACK
waits do not shift measurement deadlines. Planned, measured, missed, queue-dropped,
failed deliveries and actual device ACKs are separate counters in the local export.
The queue is bounded; expired samples are dropped rather than sent as fresh values.

Hardware trial on a compatible device: 152 planned and measured slots, no missed
slots, median 2000 ms and maximum interval 2020 ms. 140 device ACKs were recorded;
five samples were queue-dropped and five deliveries failed. Complete USB delivery
is not accepted as lossless. Reconnection after a separate 12-second software
interruption passed. No firmware flash or reset was used.
