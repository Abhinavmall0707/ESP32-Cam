// stream_server.cpp
// A dedicated esp_http_server instance on port 81. esp_http_server runs handlers on a
// single task, so while one viewer is streaming no second stream can start: extra
// connections simply wait in the TCP backlog until the first viewer leaves. That is the
// "one primary client" rule, enforced by construction, and it protects the camera.
#include "stream_server.h"
#include "camera_manager.h"
#include "esp_http_server.h"
#include <lwip/sockets.h>
#include <lwip/tcp.h>

namespace LiveStream {

static httpd_handle_t s_server = nullptr;
static volatile bool s_active = false;
static volatile uint32_t s_frames = 0;

bool active() { return s_active; }
uint32_t frames() { return s_frames; }

static const char* CT_STREAM = "multipart/x-mixed-replace;boundary=frame";
// The dashboard parser reads Content-Length from the ~160 bytes before each JPEG,
// so keep this header short.
static const char* PART_FMT = "\r\n--frame\r\nContent-Type: image/jpeg\r\nContent-Length: %u\r\n\r\n";

static esp_err_t streamHandler(httpd_req_t* req) {
  if (!Cam::ready()) {
    httpd_resp_set_status(req, "503 Service Unavailable");
    httpd_resp_set_type(req, "text/plain");
    httpd_resp_set_hdr(req, "Access-Control-Allow-Origin", "*");
    return httpd_resp_send(req, "camera not ready", HTTPD_RESP_USE_STRLEN);
  }

  httpd_resp_set_type(req, CT_STREAM);
  httpd_resp_set_hdr(req, "Access-Control-Allow-Origin", "*");
  httpd_resp_set_hdr(req, "Cache-Control", "no-store");

  int fd = httpd_req_to_sockfd(req);
  int one = 1;
  setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &one, sizeof(one));   // send each frame immediately

  s_active = true;
  Serial.println("[stream] viewer connected");
  esp_err_t res = ESP_OK;
  uint8_t grabFails = 0;
  char hdr[96];

  while (res == ESP_OK) {
    if (!Cam::lock(1000)) { vTaskDelay(pdMS_TO_TICKS(10)); continue; }
    camera_fb_t* fb = esp_camera_fb_get();
    if (!fb) {
      Cam::unlock();
      if (++grabFails > 20) { Serial.println("[stream] camera stopped delivering frames"); res = ESP_FAIL; break; }
      vTaskDelay(pdMS_TO_TICKS(30));
      continue;
    }
    grabFails = 0;

    if (fb->format != PIXFORMAT_JPEG) {
      esp_camera_fb_return(fb);
      Cam::unlock();
      res = ESP_FAIL;
      break;
    }
    int n = snprintf(hdr, sizeof(hdr), PART_FMT, (unsigned)fb->len);
    res = httpd_resp_send_chunk(req, hdr, n);
    if (res == ESP_OK) res = httpd_resp_send_chunk(req, (const char*)fb->buf, fb->len);
    esp_camera_fb_return(fb);
    Cam::unlock();                       // let /control and /capture in between frames
    if (res == ESP_OK) s_frames = s_frames + 1;
    vTaskDelay(pdMS_TO_TICKS(2));
  }

  s_active = false;
  Serial.println("[stream] viewer left");
  return res;                            // non-OK makes the server close the socket
}

bool begin() {
  httpd_config_t cfg = HTTPD_DEFAULT_CONFIG();
  cfg.server_port = 81;
  cfg.ctrl_port = 32769;                 // must differ from the port-80 server's control port
  cfg.max_open_sockets = 3;
  cfg.stack_size = 6144;
  cfg.send_wait_timeout = 4;             // seconds: drop a viewer that stops reading
  cfg.recv_wait_timeout = 4;
  cfg.lru_purge_enable = true;

  if (httpd_start(&s_server, &cfg) != ESP_OK) {
    Serial.println("[stream] httpd_start failed");
    return false;
  }
  httpd_uri_t u = {};
  u.uri = "/stream";
  u.method = HTTP_GET;
  u.handler = streamHandler;
  httpd_register_uri_handler(s_server, &u);
  Serial.println("[stream] listening on :81/stream");
  return true;
}

}  // namespace LiveStream
