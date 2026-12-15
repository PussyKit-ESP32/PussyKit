/**
 * @file  firmware_update.h
 * @brief Firmware update — a SYSTEM MODULE (not an app).
 *
 * Online and SD updates remain unavailable until verified PussyKit packages
 * exist. USB download mode requires explicit confirmation.
 * Reached from Settings ▸ System ▸ Update, never from the app grid: the
 * settings button calls firmware_update_request(); the launcher notices the
 * pending request in its GUI loop and runs the blocking full-screen takeover.
 *
 * This deliberately does NOT depend on Mooncake / AppAbility — it is core
 * system functionality (and the recovery path when the app grid is unavailable).
 */
#pragma once

#ifdef __cplusplus
extern "C" {
#endif

/* Settings UI → request the updater. Cheap; just sets a flag. */
void firmware_update_request(void);

/* Launcher → returns 1 (and clears the flag) if an update was requested. */
int firmware_update_take_pending(void);

/* Authenticated USB Dev owns session validation; these never expose a shell. */
int firmware_download_prepare(unsigned session,const char* nonce);
int firmware_download_commit(unsigned session,const char* nonce);
int firmware_download_pending(void);
int firmware_download_waiting_ack(void);
void firmware_download_ack_sent(void);
void firmware_download_cancel_pending(void);
void firmware_download_cancel(void);
const char* firmware_download_status(void);
/* Normal launcher thread only. true means skip ordinary app/input work. */
int firmware_download_tick(void);

#ifdef __cplusplus
}

class DEVICES;
/* Launcher → run the blocking updater takeover (policy menu + confirmed USB flow), then
 * return. Renders via LovyanGFX and reads the buttons directly, so LVGL should
 * be paused around the call (same as running a full-screen app). */
void firmware_update_run(DEVICES* dev);
#endif
