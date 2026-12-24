# Community statistics & privacy

## Separate measurements, never added together
**GitHub firmware downloads** sum published app-only PussyKit BIN asset download counts. **SD Data Pack downloads** sum published PussyIR ZIP counts. Stars come from GitHub. Boot components, source/relink archives, checksums and Windows downloads are excluded. Asset IDs prevent pagination duplicates. These are requests, not unique people or completed installations; packaging and verification downloads may be included.

**Website firmware requests** and **website SD Pack requests** count consented clicks to the corresponding published GitHub assets. Links go directly to GitHub: registration failure cannot block downloads. A request does not prove a completed transfer. Direct GitHub downloads and people declining measurement contribute no country events. Installer images served from Pages do not create GitHub-download events.

**Successful browser installations** count only the existing installer's completion after write/readback and matching firmware/runtime verification. Simulated, failed and unfinished paths emit nothing. This is a browser-reported result, not independent server-side hardware attestation. No download/pageview is treated as installation success. No firmware telemetry is used.

## Countries and start date
The map uses the Cloudflare country code for these three event types, shown separately per country. Countries reached is the union with at least one measured event; unknown country ZZ is excluded. It is not a count of people, devices or geographical GitHub downloads. Website visits are not measured.

Collection starts **24 December 2026 UTC**; the dashboard displays the database's precise start time. No historical country data is reconstructed. New live counters may genuinely be zero. If unavailable, country/installation measurements say **Not measured**, never an invented zero. GitHub has a dated fallback snapshot; country counters do not.

## Optional consent and privacy
Measurement is **off by default**. The unchecked control at the foot of each page enables it for that page only. Nothing is saved in cookies, localStorage or other preference storage. Refreshing alone sends no event. Unchecking stops subsequent registration. Downloads and installation do not require consent.

The collector stores country-level event counters, not IP addresses, names, browser fingerprints, user agents, device IDs, file contents or firmware settings. It records no pageviews. Temporary hashes of random one-use registration capabilities prevent replay. They are not tied to users/devices and expire after 24 hours (daily cleanup: deletion within 48 hours). The stored hash has no associated country, event or download URL. Validation counters are isolated and never included in public statistics.

Cloudflare necessarily processes incoming connections and derives country from the connection IP address. PussyKit does not store that address; this does not assert that infrastructure providers never process or retain operational data under their own policies. Worker invocation logging and Logpush are disabled. See [Cloudflare privacy](https://www.cloudflare.com/privacypolicy/) and [GitHub privacy](https://docs.github.com/en/site-policy/privacy-policies/github-general-privacy-statement).

Explicit optional consent is used rather than assuming a blanket analytics exemption; see [CNIL audience-measurement guidance](https://www.cnil.fr/fr/node/677). Country aggregates cannot identify an individual's records, so there is no individual history to retrieve/delete. Privacy questions can be raised in project Discussions without posting personal information.

## Integrity and availability
Only three event types and official actually published release assets are accepted. Five-minute signed capabilities, one-use replay protection, country/global rate limits and a strict daily budget limit abuse. There is no public database administration/reset endpoint. Browser double-clicks and repeated completion callbacks are suppressed; a consumed capability is never recounted. Failed registration is not automatically retried.

These are anonymous opt-in aggregate estimates. Origin checks and rate limits cannot guarantee distinct humans or prevent all deliberate manipulation. Do not interpret counts as audited adoption. The collector stores no browser secret or privileged API credential. Outages, limits and declined consent produce undercounting, not download/installation failures. Visible dashboards refresh every 15 minutes; Cloudflare responses may cache 60 seconds. GitHub fallback refreshes at deployment and every six hours.

## Credits and provider limits
PussyKit implements its own statistics; no MarauderInstaller collector code, event stream or namespace was copied. The map uses [Natural Earth public-domain data](https://www.naturalearthdata.com/about/terms-of-use/) by Tom Patterson, Nathaniel Vaughn Kelso and contributors.

The service uses Workers/D1 Free; no paid plan is required. [Workers limits](https://developers.cloudflare.com/workers/platform/pricing/) and [D1 limits](https://developers.cloudflare.com/d1/platform/pricing/) apply. Reaching a limit disables measurement; downloads and installer remain independent.
