// web_server.cpp
// Port 80: GET /  /status  /control  /capture  /xclk, plus the captive-portal redirect.
#include "web_server.h"
#include "camera_manager.h"
#include "stream_server.h"
#include "wifi_manager.h"
#include "dashboard_html.h"
#include "esp_http_server.h"
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>

#define FW_VERSION "1.0.0"

namespace Web {

static httpd_handle_t s_server = nullptr;

// ------------------------------------------------------------------ helpers
static void cors(httpd_req_t* req) { httpd_resp_set_hdr(req, "Access-Control-Allow-Origin", "*"); }

static esp_err_t sendText(httpd_req_t* req, const char* status, const char* text) {
  httpd_resp_set_status(req, status);
  httpd_resp_set_type(req, "text/plain");
  cors(req);
  return httpd_resp_send(req, text, HTTPD_RESP_USE_STRLEN);
}

// Map a Cam::Result to an HTTP status.
static esp_err_t sendResult(httpd_req_t* req, Cam::Result r) {
  using R = Cam::Result;
  switch (r) {
    case R::Ok:          return sendText(req, "200 OK", "ok");
    case R::UnknownVar:  return sendText(req, "404 Not Found", Cam::resultText(r));
    case R::BadValue:    return sendText(req, "400 Bad Request", Cam::resultText(r));
    case R::Unsupported: return sendText(req, "501 Not Implemented", Cam::resultText(r));
    default:             return sendText(req, "503 Service Unavailable", Cam::resultText(r));
  }
}

// Read one query parameter into out. Returns false if missing or too long.
static bool queryParam(httpd_req_t* req, const char* key, char* out, size_t outLen) {
  char q[96];
  if (httpd_req_get_url_query_str(req, q, sizeof(q)) != ESP_OK) return false;
  return httpd_query_key_value(q, key, out, outLen) == ESP_OK;
}

static bool parseLong(const char* s, long& v) {
  if (!s || !*s) return false;
  char* end = nullptr;
  v = strtol(s, &end, 10);
  return end && *end == '\0';
}

// ------------------------------------------------------------------ handlers
static esp_err_t rootHandler(httpd_req_t* req) {
  httpd_resp_set_type(req, "text/html; charset=utf-8");
  httpd_resp_set_hdr(req, "Cache-Control", "no-cache");
  return httpd_resp_send(req, DASHBOARD_HTML, sizeof(DASHBOARD_HTML) - 1);
}

// Tiny bounded JSON writer: no String objects, no heap.
struct Json {
  char* buf; size_t cap; size_t len = 0; bool first = true;
  Json(char* b, size_t c) : buf(b), cap(c) { buf[0] = 0; }
  void raw(const char* s) { size_t n = strlen(s); if (len + n < cap) { memcpy(buf + len, s, n + 1); len += n; } }
  void kv(const char* k, const char* fmt, ...) __attribute__((format(printf, 3, 4))) {
    if (len + 4 >= cap) return;
    len += snprintf(buf + len, cap - len, "%s\"%s\":", first ? "" : ",", k);
    first = false;
    va_list ap; va_start(ap, fmt);
    int n = vsnprintf(buf + len, cap - len, fmt, ap);
    va_end(ap);
    if (n > 0) len += (size_t)n < cap - len ? (size_t)n : cap - len - 1;
  }
};

static esp_err_t statusHandler(httpd_req_t* req) {
  char out[1280];
  Json j(out, sizeof(out));
  j.raw("{");
  j.kv("fw", "\"%s\"", FW_VERSION);
  j.kv("camera_ok", "%s", Cam::ready() ? "true" : "false");
  j.kv("camera_err", "%d", (int)Cam::lastError());
  j.kv("psram", "%s", Cam::hasPsram() ? "true" : "false");
  j.kv("psram_free", "%u", (unsigned)ESP.getFreePsram());
  j.kv("heap_free", "%u", (unsigned)ESP.getFreeHeap());
  j.kv("heap_min", "%u", (unsigned)ESP.getMinFreeHeap());
  j.kv("clients", "%d", WifiMgr::clients());
  j.kv("uptime_s", "%lu", (unsigned long)(millis() / 1000));
  j.kv("stream_active", "%s", LiveStream::active() ? "true" : "false");
  j.kv("stream_frames", "%lu", (unsigned long)LiveStream::frames());
  j.kv("led_intensity", "%u", (unsigned)Cam::flashDuty());
  j.kv("led_max", "%d", FLASH_MAX_DUTY);

  // Sensor values are only reported when the camera is really up; otherwise they are
  // left out entirely instead of being invented.
  sensor_t* s = Cam::ready() ? esp_camera_sensor_get() : nullptr;
  if (s) {
    const camera_status_t& t = s->status;
    const camera_sensor_info_t* info = esp_camera_sensor_get_info(&s->id);
    j.kv("sensor", "\"%s\"", info ? info->name : "unknown");
    j.kv("pid", "%u", (unsigned)s->id.PID);
    j.kv("xclk", "%d", Cam::xclkMHz());
    j.kv("framesize", "%d", (int)t.framesize);
    j.kv("quality", "%d", (int)t.quality);
    j.kv("brightness", "%d", (int)t.brightness);
    j.kv("contrast", "%d", (int)t.contrast);
    j.kv("saturation", "%d", (int)t.saturation);
    j.kv("special_effect", "%d", (int)t.special_effect);
    j.kv("wb_mode", "%d", (int)t.wb_mode);
    j.kv("awb", "%d", (int)t.awb);
    j.kv("awb_gain", "%d", (int)t.awb_gain);
    j.kv("aec", "%d", (int)t.aec);
    j.kv("aec2", "%d", (int)t.aec2);
    j.kv("ae_level", "%d", (int)t.ae_level);
    j.kv("aec_value", "%d", (int)t.aec_value);
    j.kv("agc", "%d", (int)t.agc);
    j.kv("agc_gain", "%d", (int)t.agc_gain);
    j.kv("gainceiling", "%d", (int)t.gainceiling);
    j.kv("bpc", "%d", (int)t.bpc);
    j.kv("wpc", "%d", (int)t.wpc);
    j.kv("raw_gma", "%d", (int)t.raw_gma);
    j.kv("lenc", "%d", (int)t.lenc);
    j.kv("hmirror", "%d", (int)t.hmirror);
    j.kv("vflip", "%d", (int)t.vflip);
  }
  j.raw("}");

  httpd_resp_set_type(req, "application/json");
  httpd_resp_set_hdr(req, "Cache-Control", "no-store");
  cors(req);
  return httpd_resp_send(req, out, j.len);
}

static esp_err_t controlHandler(httpd_req_t* req) {
  char var[24], val[16];
  long v;
  if (!queryParam(req, "var", var, sizeof(var)) || !queryParam(req, "val", val, sizeof(val)) || !parseLong(val, v))
    return sendText(req, "400 Bad Request", "need ?var=<name>&val=<integer>");
  Cam::Result r = Cam::setControl(var, v);
  if (r != Cam::Result::Ok) Serial.printf("[ctl] %s=%s rejected: %s\n", var, val, Cam::resultText(r));
  return sendResult(req, r);
}

static esp_err_t xclkHandler(httpd_req_t* req) {
  char val[16];
  long v;
  if (!queryParam(req, "xclk", val, sizeof(val)) || !parseLong(val, v))
    return sendText(req, "400 Bad Request", "need ?xclk=<10-20>");
  if (LiveStream::active())
    return sendText(req, "409 Conflict", "stop the stream before changing the camera clock");
  return sendResult(req, Cam::setXclk((int)v));
}

static esp_err_t captureHandler(httpd_req_t* req) {
  if (!Cam::ready()) return sendText(req, "503 Service Unavailable", "camera not ready");
  if (!Cam::lock(2500)) return sendText(req, "503 Service Unavailable", "camera busy, try again");
  camera_fb_t* fb = esp_camera_fb_get();
  Cam::unlock();                         // we own fb now; others may use the sensor again
  if (!fb) return sendText(req, "503 Service Unavailable", "no frame available");

  httpd_resp_set_type(req, "image/jpeg");
  httpd_resp_set_hdr(req, "Content-Disposition", "inline; filename=capture.jpg");
  httpd_resp_set_hdr(req, "Cache-Control", "no-store");
  cors(req);
  esp_err_t res = fb->format == PIXFORMAT_JPEG
                    ? httpd_resp_send(req, (const char*)fb->buf, fb->len)   // sets Content-Length
                    : sendText(req, "500 Internal Server Error", "unexpected pixel format");
  esp_camera_fb_return(fb);
  return res;
}

static esp_err_t noContent(httpd_req_t* req) {
  httpd_resp_set_status(req, "204 No Content");
  return httpd_resp_send(req, nullptr, 0);
}

// Anything unknown (captive-portal probes from Android, iOS, Windows, ...) is sent to the
// dashboard by IP address, which always works whatever name the client asked for.
static esp_err_t notFoundHandler(httpd_req_t* req, httpd_err_code_t) {
  httpd_resp_set_status(req, "302 Found");
  httpd_resp_set_hdr(req, "Location", "http://192.168.4.1/");
  httpd_resp_set_hdr(req, "Cache-Control", "no-store");
  httpd_resp_send(req, "Redirecting to http://192.168.4.1/", HTTPD_RESP_USE_STRLEN);
  return ESP_OK;
}

static void reg(const char* uri, esp_err_t (*h)(httpd_req_t*)) {
  httpd_uri_t u = {};
  u.uri = uri;
  u.method = HTTP_GET;
  u.handler = h;
  if (httpd_register_uri_handler(s_server, &u) != ESP_OK) Serial.printf("[web] could not register %s\n", uri);
}

bool begin() {
  httpd_config_t cfg = HTTPD_DEFAULT_CONFIG();
  cfg.server_port = 80;
  cfg.ctrl_port = 32768;
  cfg.max_open_sockets = 4;              // lwIP only has ~10 sockets in total; the stream and DNS need some
  cfg.stack_size = 8192;
  cfg.lru_purge_enable = true;           // recycle idle connections instead of refusing new ones
  cfg.send_wait_timeout = 5;
  cfg.recv_wait_timeout = 5;

  if (httpd_start(&s_server, &cfg) != ESP_OK) {
    Serial.println("[web] httpd_start failed");
    return false;
  }
  reg("/", rootHandler);
  reg("/status", statusHandler);
  reg("/control", controlHandler);
  reg("/capture", captureHandler);
  reg("/xclk", xclkHandler);
  reg("/favicon.ico", noContent);
  httpd_register_err_handler(s_server, HTTPD_404_NOT_FOUND, notFoundHandler);
  Serial.println("[web] dashboard on :80");
  return true;
}

}  // namespace Web
