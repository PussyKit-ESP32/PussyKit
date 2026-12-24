# Build, modify and relink

Existing build configuration: PlatformIO espressif32 6.0.1; Arduino ESP32 2.0.6 package 3.20006.221224; ESP-IDF 4.4.3; Xtensa ESP32-S3 GCC 8.4.0+2021r2-patch5; environment esp32s3box. SOURCE_DATE_EPOCH for the recorded build: 1798014109. Packaging reuses the recorded validated .75 build; it does not compile another firmware.

Use firmware/platformio.ini and its original tools/build-firmware.ps1, or install the pinned PlatformIO platform and run `python -m platformio run --project-dir firmware -e esp32s3box`. The existing extra_script applies the exact version-bound PHY backport. The dependency source is included locally; use that actual modified source rather than replace it with a clean submodule checkout. The old checkout/workstation aliases are not installation requirements.

To modify LGPL components: replace the IRremoteESP8266 or Arduino source in the supplied tree/package, retain notices, rebuild that component and relink the application using the pinned original configuration. The accompanying relink-materials archive contains the unchanged application and library .o/.a files, the SDK/toolchain static archives referenced by the recorded build and linker scripts, each hashed. It is not a private flash dump. Replace the relevant LGPL object/archive when relinking; do not link both the original and modified component copies. The existing build recipe supplies the linker options and image generation. The framework package can be populated from the delivered used-source archive; PlatformIO supplies pinned toolchain/SDK distributions and their own notices.

No new signing key, account secret, pairing key or user data is required to rebuild the app. Existing optional signed SD-app contracts are unchanged; their private signing keys are not distributed. Build/install instructions authorize no physical write here. Full-device restore is unavailable in this beta; ordinary app installation requires the published compatible profile and user approval.

The package provides source/build/relink materials, not a newly executed proof that every independent SDK/codec right is resolved. Existing package URLs/versions: https://github.com/espressif/arduino-esp32/tree/2.0.6 and https://github.com/espressif/esp-idf/tree/v4.4.3 . Their original conditions remain. No host compiler executable is bundled.

Release-only download: https://github.com/PussyKit-ESP32/PussyKit/releases/download/v0.5.2-beta/PussyKit-v0.4.75-relink-materials.zip
