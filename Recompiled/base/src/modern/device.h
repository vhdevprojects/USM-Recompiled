#pragma once

// Lost Direct3D device: focus change in fullscreen, lock screen, standby, change of the desktop resolution.
// Settings: usm_modern.ini, section [Render], DeviceRecovery and DeviceTestKey.
extern void modern_device_patch(bool borderless);
