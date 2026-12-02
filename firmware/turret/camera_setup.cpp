#include "camera_setup.h"
#include "config.h"

static bool  camReady = false;
static int   curFps   = CAM_DEFAULT_FPS;
static uint8_t curQuality = CAM_DEFAULT_QUALITY;

bool cameraIsReady() { return camReady; }

bool cameraBegin() {
  if (camReady) return true;   // идемпотентна: повторный вызов безопасен (lazy-инит)

  camera_config_t cfg;
  cfg.ledc_channel = LEDC_CHANNEL_0;
  cfg.ledc_timer   = LEDC_TIMER_0;

  cfg.pin_d0    = CAM_D0_PIN;
  cfg.pin_d1    = CAM_D1_PIN;
  cfg.pin_d2    = CAM_D2_PIN;
  cfg.pin_d3    = CAM_D3_PIN;
  cfg.pin_d4    = CAM_D4_PIN;
  cfg.pin_d5    = CAM_D5_PIN;
  cfg.pin_d6    = CAM_D6_PIN;
  cfg.pin_d7    = CAM_D7_PIN;
  cfg.pin_xclk  = CAM_XCLK_PIN;
  cfg.pin_pclk  = CAM_PCLK_PIN;
  cfg.pin_vsync = CAM_VSYNC_PIN;
  cfg.pin_href  = CAM_HREF_PIN;
  cfg.pin_sscb_sda = CAM_SDA_PIN;
  cfg.pin_sscb_scl = CAM_SCL_PIN;
  cfg.pin_pwdn  = CAM_PWDN_PIN;
  cfg.pin_reset = CAM_RESET_PIN;

  cfg.xclk_freq_hz = CAM_XCLK_HZ;
  cfg.pixel_format = PIXFORMAT_JPEG;
  cfg.jpeg_quality = CAM_DEFAULT_QUALITY;

  if (psramFound()) {
    // SVGA — максимум, которого требует UI (VGA/SVGA-переключатель):
    // буферы под этот размер покрывают и VGA- и SVGA-кадры.
    // UXGA-буфер + VGA-кадры на этой плате вешают DMA — проверено, не использовать.
    cfg.frame_size  = FRAMESIZE_SVGA;
    cfg.fb_location = CAMERA_FB_IN_PSRAM;
    cfg.fb_count    = 2;
    cfg.grab_mode   = CAMERA_GRAB_LATEST;
    Serial.println("[camera] PSRAM found — frame buffers in PSRAM (x2)");
  } else {
    cfg.frame_size  = FRAMESIZE_VGA;   // DRAM мал: максимум VGA (SVGA в UI отключится)
    cfg.fb_location = CAMERA_FB_IN_DRAM;
    cfg.fb_count    = 1;
    Serial.println("[camera] no PSRAM — frame buffer in DRAM (x1)");
  }

  esp_err_t err = esp_camera_init(&cfg);
  if (err != ESP_OK) {
    Serial.printf("[camera] init FAILED: 0x%x\n", err);
    return false;
  }

  // Рабочий размер потока — VGA; буферы уже под SVGA (см. выше)
  sensor_t *s = esp_camera_sensor_get();
  if (s) s->set_framesize(s, FRAMESIZE_VGA);

  camReady = true;
  curFps = CAM_DEFAULT_FPS;
  curQuality = CAM_DEFAULT_QUALITY;
  Serial.printf("[camera] ready: 640x480 q%d, %d fps\n", curQuality, curFps);
  return true;
}

bool cameraSetQuality(uint8_t q) {
  if (q < 4) q = 4;
  if (q > 63) q = 63;
  sensor_t *s = esp_camera_sensor_get();
  if (!s) return false;
  int r = s->set_quality(s, q);
  if (r == 0) curQuality = q;
  return r == 0;
}

bool cameraSetFps(int fps) {
  if (fps < 5) fps = 5;
  if (fps > 30) fps = 30;
  curFps = fps;
  return true;
}

bool cameraSetFrameSize(bool svga) {
  framesize_t want = svga ? FRAMESIZE_SVGA : FRAMESIZE_VGA;
  if (want == FRAMESIZE_SVGA && !psramFound()) {
    Serial.println("[camera] SVGA denied: no PSRAM");
    return false;
  }
  sensor_t *s = esp_camera_sensor_get();
  if (!s) return false;
  int r = s->set_framesize(s, want);
  if (r == 0) {
    Serial.printf("[camera] framesize -> %s\n", svga ? "800x600" : "640x480");
  }
  return r == 0;
}

uint32_t cameraFrameIntervalMs() {
  return 1000UL / curFps;
}

// Таблица размеров (esp32-camera: размер — по enum framesize_t, X/Y нет)
static const struct { framesize_t fs; int w; int h; } kFrameSizes[] = {
  { FRAMESIZE_QVGA, 320, 240 },
  { FRAMESIZE_HVGA, 480, 320 },
  { FRAMESIZE_VGA,  640, 480 },
  { FRAMESIZE_SVGA, 800, 600 },
  { FRAMESIZE_XGA,  1024, 768 },
  { FRAMESIZE_HD,   1280, 720 },
  { FRAMESIZE_UXGA, 1600, 1200 },
  { FRAMESIZE_FHD,  1920, 1080 },
};

void cameraStats(int &width, int &height, uint8_t &quality) {
  sensor_t *s = esp_camera_sensor_get();
  if (!s) {
    width = 0;
    height = 0;
    quality = 0;
    return;
  }
  quality = s->status.quality;
  curQuality = quality;
  width = 0;
  height = 0;
  for (const auto &e : kFrameSizes) {
    if (e.fs == s->status.framesize) {
      width = e.w;
      height = e.h;
      break;
    }
  }
}
