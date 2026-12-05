// wifi_manager.h - the camera's own Wi-Fi access point + wildcard captive DNS.
#pragma once
#include <Arduino.h>

// ---- Change these in the firmware whenever you like ----
#define AP_SSID         "ESP32-Cam"
#define AP_PASSWORD     "esp32cam123"   // WPA2 needs 8-63 characters. CHANGE THIS before real use.
#define AP_CHANNEL      6               // 1-13. Pick the least crowded channel around you.
#define AP_MAX_CLIENTS  4               // each client costs RAM; 4 is a sensible ceiling with streaming

namespace WifiMgr {
bool begin();     // start the AP and DNS. Returns false if the AP could not start.
bool up();        // true once the AP is running
int  clients();   // stations currently associated with the AP
}
