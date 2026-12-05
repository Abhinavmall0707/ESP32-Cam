// wifi_manager.cpp
#include "wifi_manager.h"
#include <WiFi.h>
#include <DNSServer.h>

namespace WifiMgr {

static DNSServer s_dns;
static bool s_up = false;
static bool s_dnsTaskStarted = false;

// DNS answers every name with 192.168.4.1 so phones land on the dashboard.
// It runs in its own small task so it never waits on the web servers.
static void dnsTask(void*) {
  for (;;) {
    s_dns.processNextRequest();
    vTaskDelay(pdMS_TO_TICKS(5));
  }
}

static void onWifiEvent(arduino_event_id_t event, arduino_event_info_t info) {
  switch (event) {
    case ARDUINO_EVENT_WIFI_AP_STACONNECTED:
      Serial.printf("[wifi] client joined (%d connected)\n", WiFi.softAPgetStationNum());
      break;
    case ARDUINO_EVENT_WIFI_AP_STADISCONNECTED:
      Serial.printf("[wifi] client left (%d connected)\n", WiFi.softAPgetStationNum());
      break;
    default: break;
  }
}

bool begin() {
  if (s_up) return true;
  WiFi.persistent(false);               // don't wear the flash with Wi-Fi settings
  WiFi.mode(WIFI_AP);
  WiFi.onEvent(onWifiEvent);

  const IPAddress ip(192, 168, 4, 1), mask(255, 255, 255, 0);
  if (!WiFi.softAPConfig(ip, ip, mask)) Serial.println("[wifi] softAPConfig failed");
  if (!WiFi.softAP(AP_SSID, AP_PASSWORD, AP_CHANNEL, 0, AP_MAX_CLIENTS)) {
    Serial.println("[wifi] softAP failed (password must be 8-63 characters)");
    return false;
  }
  WiFi.setSleep(false);                 // no modem sleep: lower latency for the stream

  s_dns.setTTL(60);
  s_dns.setErrorReplyCode(DNSReplyCode::NoError);
  s_dns.start(53, "*", ip);
  if (!s_dnsTaskStarted) {
    s_dnsTaskStarted = xTaskCreatePinnedToCore(dnsTask, "dns", 3072, nullptr, 1, nullptr, 0) == pdPASS;
    if (!s_dnsTaskStarted) Serial.println("[wifi] could not start DNS task");
  }

  s_up = true;
  Serial.printf("[wifi] AP \"%s\" up, http://%s\n", AP_SSID, WiFi.softAPIP().toString().c_str());
  return true;
}

bool up() { return s_up; }
int clients() { return WiFi.softAPgetStationNum(); }

}  // namespace WifiMgr
