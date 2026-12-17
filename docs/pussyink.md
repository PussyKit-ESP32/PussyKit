# PussyInk

Select a TXT file on SD and print directly to a compatible network printer. No Windows print server.

## Quick Guide

- Join the same reachable local network as your printer; open PussyInk and choose Scan printers.

- Select a discovered printer, or use Add IP for a known authorized printer. Check validated protocols and document formats.

- Put a small .txt file in /PussyInk on SD, open SD TXT and inspect its preview and pagination.

- Choose a compatible print method and explicitly select PRINT once. Check IPP status and physical paper before retrying an uncertain job.

## Availability and Equipment

Included in the v0.5.0 Beta firmware bundle (runtime v0.4.69-dev).

- SD card with /PussyInk TXT files

- Authorized local Wi-Fi and compatible printer

## What It Does

- Bounded local TCP 9100, 631 and 515 checks plus mDNS/Bonjour service discovery; progress, STOP and directed Add IP.

- Native TXT-to-PWG Raster over IPP; retained PostScript/PCL5 paths only for printers that actually support them. An open RAW port is not a document-language capability.

## Settings and Controls

- Printer selection, directed IP entry, SD file browser, preview and explicit PRINT. Stop a scan before changing network context.

## Logging and Export

- Discovery and IPP diagnostics distinguish reachability, verified capabilities and errors. A successful job response is distinct from confirmed physical output.

## Known Limits

- Other printers and formats are not automatically accepted.

- USB continuity and final IPP-job observability remain open findings.

- Canon TS5050 physical printing was PO-accepted on v0.4.64-dev. This is historical evidence, not a new v0.4.69 printer acceptance. USB continuity and final IPP-job observability remain open stability findings.

- JPEG/URF advertisements do not imply that PussyInk converts TXT to those formats. Never send raw TXT, PostScript or PCL to an unverified printer.

## Technical Details

Physical Canon printing accepted on v0.4.64; no new v0.4.69 printer acceptance. Historical acceptance applies only to the stated version and scenario. No new hardware test is claimed by this website update.

### Code and Further Reading

- [src/app/ink/ink_app.cpp](https://github.com/PussyKit-ESP32/PussyKit/tree/main/source/firmware/src/app/ink/ink_app.cpp)

- [src/app/ink/ink_discovery.h](https://github.com/PussyKit-ESP32/PussyKit/tree/main/source/firmware/src/app/ink/ink_discovery.h)

- [src/app/ink/ink_ipp.h](https://github.com/PussyKit-ESP32/PussyKit/tree/main/source/firmware/src/app/ink/ink_ipp.h)

- [src/app/ink/ink_text.h](https://github.com/PussyKit-ESP32/PussyKit/tree/main/source/firmware/src/app/ink/ink_text.h)
