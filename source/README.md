# Full firmware source and separate Windows source

firmware/ contains every archived application source file from v0.4.74-dev, used vendored dependencies, partition/build configuration, original build scripts and exact framework backport. The source manifest records all files. Five generated-font workstation-path comments are redacted only in this distribution copy; all glyph tables and executable source remain unchanged. The recorded .74 development build passed its targeted tests and hardware acceptance. No independent bit-for-bit rebuild result is claimed.

Arduino-ESP32-2.0.6-used-sources.zip supplies the used Arduino core/library source, including the actual PHY correction. The exact object/archive materials are in the v0.5.1 Beta release; they are associated with the verified .74 ELF. See BUILD-AND-RELINK.md. The complete matching separate PussyPulse source/build helper is windows/PussyPulse-1.0.1-dev/source.zip.

Original copyright/license headers are preserved. Read licenses/DISTRIBUTION-SCOPE.md and its frozen uncertainties before any public release. The PO's preparation instruction is not represented as a new third-party grant.

Release-only download: https://github.com/PussyKit-ESP32/PussyKit/releases/download/v0.5.0-beta/Arduino-ESP32-2.0.6-used-sources.zip
