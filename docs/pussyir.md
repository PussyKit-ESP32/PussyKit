# PussyIR

Your own remotes, ready when you need them. PussyIR turns MeowKit into a native IR remote manager with graphical controls, learning and an optional offline database. PO functionally accepted on hardware with v0.4.75-dev.

## Quick Guide
1. Open Home → Infrared → PussyIR. Touch a tile or use directions and A; B returns.
2. **My Remotes** opens saved remotes. **Favorites** and **Last Used Remote** take you back quickly.
3. **IR Database** browses SD profiles. **Find Remote** filters by device type, manufacturer and model; choose your own appliance, point MeowKit at it and start a bounded search. Pause/STOP when it responds. No automatic unlimited sweep.
4. **Learn Remote → Auto detect**: point the original remote at MeowKit and press one button briefly. Choose RAW when necessary. Point MeowKit at your appliance and select **Test signal** before saving.
5. Save a new remote with a name, room and type, or append a uniquely named button to an existing remote. Separate On and Off commands are supported.
6. In the remote manager, rename, move room/type, mark a favorite or confirm deletion. Reopen through Favorites to check your saved choice.

## Optional IR database
[Download PussyIR SD Data Pack V1.1](https://github.com/PussyKit-ESP32/PussyKit/releases/download/pussyir-sd-v1.1/PussyIR-SD-DataPack-v1.1.zip) separately from firmware. [Release, SHA256, credits and provenance](https://github.com/PussyKit-ESP32/PussyKit/releases/tag/pussyir-sd-v1.1). It contains 4,924 profiles, 3,354 multi-button profiles, 99,078 commands, 1,117 brand names and 40 categories. Model/profile IDs are upstream catalog entries, not individual hardware certifications.

Extract at the SD root to `/infrared/database/PussyIR-DataPack-v1.1/`. Choose Skip on conflicts. Keep `/config.txt`, `/infrared/remote`, apps, Loot and logs. Archive only the old data-pack folder elsewhere to avoid duplicate versions. Never format the card. [Full installation and maintenance guide](pussyir-data-packs.md).

## Technical Details
PussyIR reuses IRremoteESP8266 and MeowKit's existing IR pins. Offline standard Flipper `.ir` parsed/RAW files are streamed; the whole database is not loaded into RAM. Saved remotes live under `/infrared/remote/<room>/<type>/<name>.ir`. General settings remain in the central SD-root `/config.txt`, section `[PussyIR]`, with database-path, remotes-path, search-interval-ms and last-remote. Keep other sections and private values intact.

TV controls include actual saved Power, volume, channel, mute, directions, OK, Home/Menu/Back and Input commands. AC controls replay complete captured/saved states where supported; temperature/mode/fan/swing appear only when stored commands exist. No actual appliance temperature, power or mode is inferred. Unknown button names use the generic keys view.

Supported parsed families include NEC/NECext, Samsung32, RC5/RC5X, RC6, Sony SIRC12/15/20, LG and JVC. Unsupported parsed protocols are refused; supported native/RAW captures can be learned instead. RAW capture assumes 38 kHz / 33% carrier; actual carrier is not measured. Limits: 128 displayed keys per profile, 1 MiB per file, 1,024 RAW durations and 2 seconds per RAW frame; native state up to 128 bytes. Find uses at most 32 Power/On candidate profiles per explicit run, with bounded spacing and Pause/STOP. Protocol-mandated minimum repeat frames still apply.

Use your own equipment. Save only after observing the appliance response. No network or firmware tracking is part of PussyIR. All database rights and origins are provided with the optional Data Pack.
