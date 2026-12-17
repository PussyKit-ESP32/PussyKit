# PussySnatcher

Inspect an authorized lab portal and run a controlled sequence of fictitious form submissions.

## Quick Guide

- Use only your own or explicitly authorized test portal. Scan, select the intended AP and verify its BSSID before connecting.

- Inspect its HTTP form, check the selected method/endpoint and review the fictitious fields before START SPAM.

- Choose 1, 2, 5, 10, 20 or 40 submissions. Watch LIVE ACTIVITY; STOP cancels remaining work.

- Check response/error counters and export CSV/JSON. Confirm server-side processing independently where available; disconnect before changing targets.

## Availability and Equipment

Included in the v0.5.0 Beta firmware bundle (runtime v0.4.69-dev).

- Explicitly authorized lab portal

- Compatible HTTP form or endpoint; SD for exports

## What It Does

- HTTP GET and POST URL-encoded form workflows with target binding, bounded sequences and response/error accounting.

- Default fictitious values are gotcha@pussykit.com and You've been PUSSYSNATCHED!; the preview is the place to verify what will be sent.

- NEMO, ESP EvilPortal/Evil-Cardputer and ESP32 Marauder are investigated lab portal families, not a guarantee of support for every firmware version or page. SSID alone cannot identify firmware.

## Settings and Controls

- Select the AP/BSSID, inspect the offered form, review endpoint/method and payload, choose a bounded count, START SPAM, observe and STOP. Existing rate and safety limits apply.

## Logging and Export

- LIVE ACTIVITY distinguishes sent, acknowledged and failed requests. CSV/JSON preserves session results; HTTP success alone does not prove stored server-side records.

## Known Limits

- Historical v0.4.53 manual tests: three routes passed; Marauder was partial.

- No claim of universal portal support or four-portal acceptance.

- Historical v0.4.53 manual acceptance covered NEMO and the named Wifi Punt/Wifi_Spots routes; the firmware identity of all named routes was not established. Marauder received one submission before error, not a complete accepted series.

- The bundled v0.4.69-dev has no newly accepted four-portal run and does not include the experimental v0.4.57 Marauder static profile. JavaScript-driven pages, complex authentication, incomplete HTTP responses or unrecognized forms can block a sequence.

## Technical Details

Historical portal results · current hardware review open. Historical acceptance applies only to the stated version and scenario. No new hardware test is claimed by this website update.

### Code and Further Reading

- [src/app/snatcher/snatcher_app.cpp](https://github.com/PussyKit-ESP32/PussyKit/tree/main/source/firmware/src/app/snatcher/snatcher_app.cpp)
