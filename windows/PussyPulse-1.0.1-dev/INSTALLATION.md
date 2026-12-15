# Installation and removal

To run: extract this ZIP, connect a MeowKit, open PussyPulse on the device and
double-click PussyPulse.exe. No command, Python environment or startup script is needed.
Manual startup is the default.

Optional installation: click Install for this user in the app. It copies the EXE to
%LOCALAPPDATA%/PussyKit/PussyPulse/Client/PussyPulse.exe, independently of firmware versions.
This alone does not enable autostart.

Optional login startup: check Start at Windows login and confirm the explicit
migration/install prompt. Uncheck to remove only this app's own startup entry.
Existing administrator-owned legacy tasks may require a separate explicit cleanup;
the application does not bypass access checks or elevate automatically.

To remove: disable this app's startup if enabled, Exit, then remove its EXE/folder.
Config.ini is preserved unless you explicitly remove it yourself.
Read README.md for source selection, sensor limits and troubleshooting.

No firmware flash or reset is performed by installing or running this application.
