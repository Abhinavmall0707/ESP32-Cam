// camera_manager.cpp
#include "camera_manager.h"
#include "camera_pins.h"
#include <string.h>
#include <stdlib.h>

// The dashboard hard-codes these framesize numbers. If a different Arduino-ESP32
// version renumbers the enum, fail the build instead of silently selecting the
// wrong resolution.
static_assert(FRAMESIZE_QVGA == 6 && FRAMESIZE_VGA == 10 && FRAMESIZE_SVGA == 11 &&
              FRAMESIZE_HD == 13 && FRAMESIZE_UXGA == 15,
              "framesize enum differs from the dashboard values - update dashboard options");

// LEDC allocation (checked against core 3.3.0 and esp32-camera commit 2368d94):
//  - The camera driver generates XCLK in LEDC_LOW_SPEED_MODE (target/xclk.c), using the
//    timer/channel given in camera_config_t. Timer 0 / channel 0 is the same default
//    Espressif's CameraWebServer example uses.
//  - Arduino's ledcAttach() for the flash LED takes channel 0 of its *group 0*, which on the
//    classic ESP32 is LEDC_HIGH_SPEED_MODE (esp32-hal-ledc.c). That is a different hardware
//    group from the camera clock, so the two do not share a timer or channel.
// If you ever add more LEDC users, keep them out of the low-speed group (channels 8-15 in
// Arduino numbering) or move the camera to another timer/channel here.
#define CAM_LEDC_TIMER    LEDC_TIMER_0
#define CAM_LEDC_CHANNEL  LEDC_CHANNEL_0

namespace Cam {

static SemaphoreHandle_t s_mutex = nullptr;
static bool        s_ready = false;
static esp_err_t   s_err = ESP_FAIL;
static bool        s_psram = false;
static int         s_xclk = 20;
static uint8_t     s_flash = 0;
static bool        s_flashReady = false;

bool ready() { return s_ready; }
esp_err_t lastError() { return s_err; }
bool hasPsram() { return s_psram; }
int  xclkMHz() { return s_xclk; }
uint8_t flashDuty() { return s_flash; }

bool lock(uint32_t timeoutMs) {
  if (!s_mutex) return false;
  return xSemaphoreTake(s_mutex, pdMS_TO_TICKS(timeoutMs)) == pdTRUE;
}
void unlock() { if (s_mutex) xSemaphoreGive(s_mutex); }

void flashBegin() {
  if (s_flashReady) return;
  s_flashReady = ledcAttach(FLASH_LED_PIN, 5000, 8);   // 5 kHz, 8-bit duty
  if (s_flashReady) ledcWrite(FLASH_LED_PIN, 0);
  else Serial.println("[flash] ledcAttach failed");
}

static void setFlash(uint8_t duty) {
  if (duty > FLASH_MAX_DUTY) duty = FLASH_MAX_DUTY;
  if (s_flashReady) ledcWrite(FLASH_LED_PIN, duty);
  s_flash = duty;
}

bool begin() {
  if (!s_mutex) s_mutex = xSemaphoreCreateMutex();
  if (s_ready) return true;
  if (!lock(1000)) return false;

  s_psram = psramFound();

  camera_config_t c = {};
  c.ledc_channel = CAM_LEDC_CHANNEL;
  c.ledc_timer   = CAM_LEDC_TIMER;
  c.pin_d0 = Y2_GPIO_NUM;  c.pin_d1 = Y3_GPIO_NUM;  c.pin_d2 = Y4_GPIO_NUM;  c.pin_d3 = Y5_GPIO_NUM;
  c.pin_d4 = Y6_GPIO_NUM;  c.pin_d5 = Y7_GPIO_NUM;  c.pin_d6 = Y8_GPIO_NUM;  c.pin_d7 = Y9_GPIO_NUM;
  c.pin_xclk = XCLK_GPIO_NUM;  c.pin_pclk = PCLK_GPIO_NUM;
  c.pin_vsync = VSYNC_GPIO_NUM; c.pin_href = HREF_GPIO_NUM;
  c.pin_sccb_sda = SIOD_GPIO_NUM; c.pin_sccb_scl = SIOC_GPIO_NUM;
  c.pin_pwdn = PWDN_GPIO_NUM;  c.pin_reset = RESET_GPIO_NUM;
  c.xclk_freq_hz = 20000000;
  c.pixel_format = PIXFORMAT_JPEG;
  c.jpeg_quality = 10;

  if (s_psram) {
    // Frame buffers are sized for the frame size given here, so start at the largest
    // size the dashboard offers (UXGA) and drop to SVGA straight after init.
    c.frame_size  = FRAMESIZE_UXGA;
    c.fb_count    = 2;
    c.fb_location = CAMERA_FB_IN_PSRAM;
    c.grab_mode   = CAMERA_GRAB_LATEST;
  } else {
    c.frame_size  = FRAMESIZE_SVGA;
    c.fb_count    = 1;
    c.fb_location = CAMERA_FB_IN_DRAM;
    c.grab_mode   = CAMERA_GRAB_WHEN_EMPTY;
  }

  s_err = esp_camera_init(&c);
  if (s_err != ESP_OK) {
    Serial.printf("[cam] init failed: 0x%x (check ribbon cable, power, and the PSRAM setting)\n", s_err);
    s_ready = false;
    unlock();
    return false;
  }

  sensor_t* s = esp_camera_sensor_get();
  if (s) {
    if (s->id.PID != OV2640_PID)
      Serial.printf("[cam] warning: sensor PID 0x%x is not an OV2640\n", s->id.PID);
    s->set_framesize(s, FRAMESIZE_SVGA);
    s->set_quality(s, 10);
  }
  s_xclk = 20;
  s_ready = true;
  Serial.printf("[cam] ready, PID 0x%x, PSRAM %s\n", s ? s->id.PID : 0, s_psram ? "yes" : "NO");
  unlock();
  return true;
}

// ---------------------------------------------------------------- dispatcher
typedef int (*Setter)(sensor_t*, int);

// The setter is a member of sensor_t, so it is looked up per call (see pick()).
enum Id : uint8_t {
  C_QUALITY, C_BRIGHTNESS, C_CONTRAST, C_SATURATION, C_EFFECT, C_WBMODE, C_AWB, C_AWBGAIN,
  C_AEC, C_AEC2, C_AELEVEL, C_AECVALUE, C_AGC, C_AGCGAIN, C_GAINCEILING, C_BPC, C_WPC,
  C_RAWGMA, C_LENC, C_HMIRROR, C_VFLIP
};
struct Entry { const char* name; Id id; int minV; int maxV; };
static const Entry TABLE[] = {
  {"quality",        C_QUALITY,     4, 30},
  {"brightness",     C_BRIGHTNESS, -2, 2},
  {"contrast",       C_CONTRAST,   -2, 2},
  {"saturation",     C_SATURATION, -2, 2},
  {"special_effect", C_EFFECT,      0, 6},
  {"wb_mode",        C_WBMODE,      0, 4},
  {"awb",            C_AWB,         0, 1},
  {"awb_gain",       C_AWBGAIN,     0, 1},
  {"aec",            C_AEC,         0, 1},
  {"aec2",           C_AEC2,        0, 1},
  {"ae_level",       C_AELEVEL,    -2, 2},
  {"aec_value",      C_AECVALUE,    0, 1200},
  {"agc",            C_AGC,         0, 1},
  {"agc_gain",       C_AGCGAIN,     0, 30},
  {"gainceiling",    C_GAINCEILING, 0, 6},
  {"bpc",            C_BPC,         0, 1},
  {"wpc",            C_WPC,         0, 1},
  {"raw_gma",        C_RAWGMA,      0, 1},
  {"lenc",           C_LENC,        0, 1},
  {"hmirror",        C_HMIRROR,     0, 1},
  {"vflip",          C_VFLIP,       0, 1},
};

static Setter pick(sensor_t* s, Id id) {
  switch (id) {
    case C_QUALITY:    return s->set_quality;
    case C_BRIGHTNESS: return s->set_brightness;
    case C_CONTRAST:   return s->set_contrast;
    case C_SATURATION: return s->set_saturation;
    case C_EFFECT:     return s->set_special_effect;
    case C_WBMODE:     return s->set_wb_mode;
    case C_AWB:        return s->set_whitebal;
    case C_AWBGAIN:    return s->set_awb_gain;
    case C_AEC:        return s->set_exposure_ctrl;
    case C_AEC2:       return s->set_aec2;
    case C_AELEVEL:    return s->set_ae_level;
    case C_AECVALUE:   return s->set_aec_value;
    case C_AGC:        return s->set_gain_ctrl;
    case C_AGCGAIN:    return s->set_agc_gain;
    case C_BPC:        return s->set_bpc;
    case C_WPC:        return s->set_wpc;
    case C_RAWGMA:     return s->set_raw_gma;
    case C_LENC:       return s->set_lenc;
    case C_HMIRROR:    return s->set_hmirror;
    case C_VFLIP:      return s->set_vflip;
    default:           return nullptr;
  }
}

static bool framesizeAllowed(long v) {
  switch (v) {
    case FRAMESIZE_QVGA: case FRAMESIZE_VGA: case FRAMESIZE_SVGA: return true;
    case FRAMESIZE_HD:   case FRAMESIZE_UXGA: return s_psram;   // big JPEG buffers need PSRAM
    default: return false;
  }
}

Result setControl(const char* name, long value) {
  // Flash does not need the camera, so it keeps working for diagnostics.
  if (strcmp(name, "led_intensity") == 0) {
    if (value < 0 || value > FLASH_MAX_DUTY) return Result::BadValue;
    setFlash((uint8_t)value);
    return Result::Ok;
  }

  const Entry* e = nullptr;
  bool isFramesize = strcmp(name, "framesize") == 0;
  if (!isFramesize) {
    for (const Entry& t : TABLE) if (strcmp(t.name, name) == 0) { e = &t; break; }
    if (!e) return Result::UnknownVar;
  }
  if (isFramesize ? !framesizeAllowed(value) : (value < e->minV || value > e->maxV))
    return Result::BadValue;
  if (!s_ready) return Result::NotReady;
  if (!lock(2500)) return Result::Busy;

  Result r = Result::Ok;
  sensor_t* s = esp_camera_sensor_get();
  if (!s) r = Result::NotReady;
  else if (isFramesize) {
    r = s->set_framesize(s, (framesize_t)value) == 0 ? Result::Ok : Result::Unsupported;
  } else if (e->id == C_GAINCEILING) {
    r = (s->set_gainceiling && s->set_gainceiling(s, (gainceiling_t)value) == 0) ? Result::Ok : Result::Unsupported;
  } else {
    Setter fn = pick(s, e->id);
    r = (fn && fn(s, (int)value) == 0) ? Result::Ok : Result::Unsupported;
  }
  unlock();
  return r;
}

Result setXclk(int mhz) {
  if (mhz < 10 || mhz > 20) return Result::BadValue;
  if (!s_ready) return Result::NotReady;
  if (!lock(2500)) return Result::Busy;
  Result r = Result::Unsupported;
  sensor_t* s = esp_camera_sensor_get();
  if (s && s->set_xclk && s->set_xclk(s, CAM_LEDC_TIMER, mhz) == 0) { s_xclk = mhz; r = Result::Ok; }
  unlock();
  return r;
}

const char* resultText(Result r) {
  switch (r) {
    case Result::Ok:          return "ok";
    case Result::NotReady:    return "camera not ready";
    case Result::UnknownVar:  return "unknown control";
    case Result::BadValue:    return "value missing, invalid, or not allowed on this board";
    case Result::Unsupported: return "not supported by this sensor";
    case Result::Busy:        return "camera busy, try again";
  }
  return "error";
}

}  // namespace Cam
