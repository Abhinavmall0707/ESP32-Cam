// esp32-cam.ino - AI Thinker ESP32-CAM standalone camera appliance.
// Board in Arduino IDE: "AI Thinker ESP32-CAM" (Arduino-ESP32 core 3.x).
#include "camera_manager.h"
#include "wifi_manager.h"
#include "web_server.h"
#include "stream_server.h"

void setup() {
  Serial.begin(115200);
  delay(300);
  Serial.println("\n=== ESP32-CAM appliance ===");

  Cam::flashBegin();                 // PWM for the flash LED (before anything can leave GPIO 4 floating)
  WifiMgr::begin();                  // AP + captive DNS: comes up even if the camera is dead
  Cam::begin();                      // a failure is logged and reported in /status, not fatal
  Web::begin();                      // dashboard + API on :80
  LiveStream::begin();                   // MJPEG on :81

  Serial.println("Ready. Join Wi-Fi \"" AP_SSID "\" and open http://192.168.4.1");
}

void loop() {
  // Separate timers: a failing Wi-Fi retry must never delay the camera retry, or the reverse.
  static uint32_t lastWifiRetry = 0, lastCameraRetry = 0, lastLog = 0;
  const uint32_t now = millis();

  if (!WifiMgr::up() && now - lastWifiRetry > 10000) {        // AP failed at boot: keep trying
    lastWifiRetry = now;
    WifiMgr::begin();
  }
  if (!Cam::ready() && now - lastCameraRetry > 15000) {       // camera failed at boot: keep trying
    lastCameraRetry = now;
    Cam::begin();
  }
  if (now - lastLog > 30000) {
    lastLog = now;
    Serial.printf("[diag] up %lus, heap %u, psram free %u, clients %d, stream %s\n",
                  (unsigned long)(now / 1000), (unsigned)ESP.getFreeHeap(), (unsigned)ESP.getFreePsram(),
                  WifiMgr::clients(), LiveStream::active() ? "on" : "off");
  }
  delay(500);
}
