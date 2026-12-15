#pragma once
class DEVICES;
// Play the complete original WAV once, outside the UI task.
bool pk_play_boot_sound(DEVICES*);
// Cancel/join before another app can acquire codec or microphone clocks.
void pk_stop_boot_sound();
