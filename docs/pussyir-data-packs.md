# PussyIR SD Data Pack v1.1

Optional, firmware-independent SD data. [Download ZIP](https://github.com/PussyKit-ESP32/PussyKit/releases/download/pussyir-sd-v1.1/PussyIR-SD-DataPack-v1.1.zip) · [Release, hashes, credits and detailed growth](https://github.com/PussyKit-ESP32/PussyKit/releases/tag/pussyir-sd-v1.1).

## Compatibility and installation
Requires a **PussyIR-capable firmware**, validated against PussyKit v0.4.75-dev. The PO has functionally approved PussyIR .75 on hardware. This pack does not include, install or modify firmware. The current public v0.5.1 Beta firmware remains v0.4.74-dev and does not gain PussyIR by downloading this pack.

Extract the ZIP at an SD-card root. It supplies only:

```text
/infrared/database/PussyIR-DataPack-v1.1/
  Remotes/<category>/<brand>/<upstream-profile-id>.ir
  Universal/<category>/<button>_<signal-hash>.ir
  _resources/INSTALL.txt
  _resources/manifest.json
  _resources/source-registry.json
  _resources/provenance.tsv
  _resources/exclusions.tsv
  _resources/growth.json and growth.tsv
  _resources/CREDITS.txt and CHANGELOG.md
  _resources/licenses/, source/ and tools/
```

Keep `/config.txt`, `/infrared/remote`, apps, Loot and logs. If extraction reports an existing-file conflict, choose **Skip**, never Replace. Do not format the card. Only one versioned data-pack folder should be active under the database root; archive the old **pack folder only** elsewhere to avoid duplicate results. Never remove personal remotes. A customized database-path requires copying this pack folder beneath that configured root; configuration is never rewritten by the package.

## Growth from v1.0

| Metric | v1.0 | v1.1 | Change |
|---|---:|---:|---:|
| Profiles | 2,801 | 4,924 | +2,123 |
| Commands in profiles | 6,570 | 99,078 | +92,508 |
| Multi-button profiles | 200 | 3,354 | +3,154 |
| Brands | 149 | 1,117 | +968 |
| Upstream model/profile IDs | 201 | 3,369 | +3,168 |
| Categories | 39 | 40 | 1 |

“Models” means distinct retained upstream catalog/profile IDs, **not** independently verified commercial model compatibility. Brand names are normalized for counting. Intact remote profiles retain shared buttons where needed; there are 41,658 distinct signal payloads. Standalone universal signals are deduplicated against all retained complete remotes and one another. Less universal duplication explains why supplementary single-signal files fell from 2,600 to 1,555 while complete coverage grew substantially. Full brand/model rows and before/after presence are supplied in `growth.tsv`; `growth.json` includes the identities and totals.

| Category | v1.0 profiles | v1.1 profiles | v1.1 commands |
|---|---:|---:|---:|
| ACs | 327 | 324 | 576 |
| Air_Purifiers | 2 | 12 | 90 |
| Audio | 645 | 813 | 8801 |
| Blu-Ray | 1 | 1 | 56 |
| Blu_Ray_DVD | 256 | 120 | 120 |
| CCTV | 1 | 1 | 30 |
| CD_Players | 8 | 8 | 246 |
| Cameras | 2 | 23 | 183 |
| Car_Multimedia | 2 | 2 | 51 |
| Clocks | 2 | 2 | 57 |
| Computers | 1 | 1 | 6 |
| Consoles | 1 | 1 | 6 |
| Converters | 2 | 2 | 98 |
| DVB-T | 3 | 3 | 90 |
| DVD_Players | 1 | 647 | 22644 |
| Digital_Signs | 12 | 6 | 26 |
| Fans | 379 | 373 | 2053 |
| Fireplaces | 3 | 3 | 11 |
| Handicap_Ceiling_Lifts | 1 | 1 | 4 |
| Head_Units | 1 | 1 | 21 |
| Heaters | 4 | 4 | 20 |
| Humidifiers | 1 | 1 | 7 |
| KVMs | 1 | 1 | 6 |
| LED_Lighting | 315 | 303 | 504 |
| MiniDisc | 1 | 1 | 36 |
| Miscellaneous | 8 | 8 | 68 |
| Multimedia | 2 | 2 | 17 |
| Picture_Frames | 1 | 1 | 12 |
| Projectors | 183 | 367 | 6979 |
| Set_Top_Boxes | 0 | 140 | 3957 |
| Streaming_Devices | 4 | 4 | 81 |
| SuperSonic | 1 | 1 | 16 |
| TV_Tuner | 1 | 1 | 46 |
| TVs | 612 | 1729 | 51804 |
| Touchscreen_Displays | 3 | 3 | 101 |
| Toys | 8 | 8 | 133 |
| VCR | 1 | 1 | 60 |
| Vacuum_Cleaners | 3 | 3 | 22 |
| Videoconferencing | 1 | 1 | 26 |
| Whiteboards | 1 | 1 | 14 |

## Sources and licenses

| Imported source | Pinned commit | Retained files | License |
|---|---|---:|---|
| [Official Flipper Devices IRDB](https://github.com/flipperdevices/IRDB) | `f7b15366521cc81ba11b341538f0097bddbb748b` | 3,169 | MIT, original copyright and permission text included |
| [Lucaslhm/Flipper-IRDB](https://github.com/Lucaslhm/Flipper-IRDB) | `677dcea60a8bcfb4071062bbb6bf518768505628` | 200 | CC0-1.0, pre-policy paths/blobs excluded |
| [MeowKit supplementary data](https://github.com/mingolucky/meowkit-s3-firmware) | `53fa0943a092580bf490d4095456696d83eaad8c` | 1,555 | GPL-3.0, original sources and NOTICE included |

Import UTC: `2026-12-23T14:57:36.161675+00:00`. Original `.ir` paths and SHA256 hashes are recorded for every output in `provenance.tsv`. Complete remotes remain byte-exact, with SD paths sanitized only. Universal dictionaries are converted to compatible individual signal profiles; original GPL data, required copyright/NOTICE, license and conversion source remain in the pack. Third-party licenses remain separate.

The expandable source register also records the pinned reviews of Cardputer Ultimate Remote, Bruce (ESP32/Cardputer), The-Flipper-Files and Koontzie ESP32 IR Remote. These are **not imported**: separate downstream IRDB permission, unconfirmed third-party data provenance, or derived/duplicate data makes a direct rights-qualified original preferable. No general permission is inferred from a firmware software license, and no probonopd/irdb data is imported automatically. Current-source commits were checked; the existing CC0 boundary and MeowKit GPL evidence were reused.

## Checks and limitations

Real unchanged .75 parser validation PASS; every shipped file has 1–128 supported commands and respects path, carrier, RAW duration and size limits. ZIP CRC, entry hashes and unique destination paths PASS. 392 candidate profiles failed parser/protocol/key-limit requirements and 1,894 duplicate profile candidates were excluded; exact per-path reasons are supplied. No partial remote is presented as complete. Some retained upstream remotes contain just one command (15 such catalog profiles); complete means the intact upstream file, not a promise of every appliance function.

Individual appliances were not retested for this data release. Search remains the existing 32-profile-per-explicit-start operation, with Pause/STOP. Filter by type/brand/model before searching. No hardware connection, firmware change, build, flash, flash backup, personal-SD operation or modification of old releases was performed for V1.1.

ZIP SHA256: `5e954b8844f1152688f8d1f1c883e93bae388814a240401a1125a6cc4aaca40e`. Size: 4,337,449 bytes.

## Manual maintenance

The existing project tool is `analysis_tools/update_pussyir_datapack.py`; source pins, source decisions and the target parser lock are in `analysis_tools/pussyir_databases.json`. The ZIP includes their source copies plus the host parser adapter. Maintainers need the matching PussyIR parser project and existing host C++ compiler; ordinary SD installation needs neither Python nor a compiler.

```text
python analysis_tools/update_pussyir_datapack.py --go --version <new-data-version> --refresh
```

No background updates. Without `--refresh`, source pins remain fixed. New remotes sources are enabled explicitly in the register after rights/format review. Each run verifies upstream blob identities, imports complete remotes before supplemental signals, deduplicates, validates exact outputs and refuses overwriting an existing version. Data versions are independent of firmware; a changed parser-format contract requires review rather than an automatic firmware build. Existing PussyKit Sweep remains the place for future database/source/protocol changes; its automation is unchanged.
