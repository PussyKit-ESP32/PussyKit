# Local updater dependencies — publication held

Browser bundle: esptool-js 0.7.0 (Apache-2.0), @noble/hashes 1.8.0 (MIT), plus locked pako and atob-lite dependencies. Original dependency licenses are retained in `licenses/` next to this file. Bundle generated from `tools/web-updater/vendor-entry.mjs` with esbuild 0.25.12; exact resolved versions and registry integrity values are in that directory's package-lock.json. esbuild is a build tool, not a browser runtime dependency.

Sources: https://github.com/espressif/esptool-js and https://github.com/paulmillr/noble-hashes. esptool-js supplies its RAM-loader support as part of the dependency; no PussyKit app BIN, private flash dump or firmware source archive is bundled here.

This local inclusion does not lift PussyKit's publication hold or grant rights to the separate firmware. Existing ESP Web Tools installer design remains the integration reference; its stock install button is not executed.
