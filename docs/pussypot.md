# PussyPot

PussyPot is PussyKit's flagship fictional lab honeypot. Use it only on a private network you own or are authorized to test. It provides HTTP (80) and Telnet (23), not a real operating-system shell.

## Quick Guide

1. Connect MeowKit to your authorized private Wi-Fi LAN. Insert an SD card for configuration and saved history.
2. Open PussyPot and choose Linux Server, IoT, Router, NAS or Custom while STOPPED.
3. Set services and Discord options before START. Physical directions move the visible focus; A selects, B returns. Touch remains available.
4. Press START, use Live Events, Visitors and Sessions to observe bounded activity, then press STOP. Wait for STOPPED before changing configuration.
5. Use History & Export for the existing TXT/CSV/JSON exports. Never publish your personal configuration or logs.

## Discord and /config.txt

Use one central file, /config.txt in the SD root. Keep its other sections and your original copy. No per-app webhook file is required. The webhook is private: never put it in Git, a screenshot or a support post.

    [General]
    webhook-discord=https://discord.com/api/webhooks/WEBHOOK_ID/WEBHOOK_TOKEN

    [PussyPot]
    discord-enabled=true
    discord-summary=false
    discord-interval=15
    minimum-severity=WARNING
    event-triggers=16

Replace the placeholder locally with your own webhook. Set these options while STOPPED. This example enables only Command events; the UI also offers Visitor, Reconnect, Multi-port, Login, Session end and Summary triggers. Use Send test only when deliberately testing your own configured webhook. Settings are loaded from the central SD configuration at initialization/START.

Pending and Sending describe local progress. **Dispatched means the request was transmitted, not that Discord confirmed delivery.** The bounded receive phase is retained, but there is no ACK parser or automatic resend after an uncertain result. Verify receipt in Discord. A revoked webhook or server rejection may not be identifiable from Dispatched alone.

## Technical Details

TLS certificate and time checks remain. Request writes and the receive phase retain their existing bounds; response bytes are discarded rather than logged. Event admission remains bounded and deduplicated locally. This is not a universal exactly-once guarantee.

Public v0.5.1 Beta contains firmware v0.4.74-dev. A single controlled whoami event produced a Command detected notification received by the PO. The unchanged .73 physical/touch controls are retained. STOPPED and Notifications OFF were verified after the test. Other previously recorded profile results remain historical evidence, not new .74 tests.
