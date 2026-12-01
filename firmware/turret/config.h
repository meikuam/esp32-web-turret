#pragma once
// ============================================================
//  ESP32 Web Turret — основные настройки
//  Пины: AI-Thinker ESP32-CAM (см. docs/DESIGN.md §4.3)
// ============================================================

// ---------- Версия ----------
#define FW_VERSION "0.1.0"

// ---------- Wi-Fi ----------
#define WIFI_SSID     "YOUR_WIFI_SSID"      // ← заполнить!
#define WIFI_PASSWORD "YOUR_WIFI_PASSWORD"  // ← заполнить!
#define AP_SSID       "turret-ap"           // fallback, если STA не подключился
#define AP_PASSWORD   "turret123"
#define MDNS_HOST     "turret"              // http://turret.local/
#define ENABLE_OTA    1                     // OTA-обновления (ArduinoOTA, порт 3232)

// ---------- Пины ----------
#define SERVO_PAN_PIN   14  // pan (влево-вправо)
#define SERVO_TILT_PIN  15  // tilt (вверх-вниз)
#define LIGHT_LED_PIN   4   // onboard белый LED (подсветка)
// GPIO 13 — резерв. 0/1/3/12/16/26/27 — НЕ использовать (docs/DESIGN.md §4.3)

// ---------- Серво ----------
#define SERVO_MIN_DEG  0
#define SERVO_MAX_DEG  180
#define PAN_HOME_DEG   90
#define TILT_HOME_DEG  60

#define EASING_STEP_PCT     20   // % оставшегося расстояния за шаг (плавный ход)
#define EASING_INTERVAL_MS  50   // период шага, мс

// ---------- Подсветка (onboard LED, GPIO 4) ----------
#define LIGHT_PWM_CHANNEL 4
#define LIGHT_PWM_FREQ    1000   // Гц
#define LIGHT_PWM_RES     8      // бит
#define LIGHT_DEFAULT_VAL 200    // яркость при включении (0..255)

// ---------- Камера (AI-Thinker, OV2640) ----------
#define CAM_PWDN_PIN   32
#define CAM_RESET_PIN  -1
#define CAM_XCLK_PIN   0
#define CAM_SDA_PIN    26
#define CAM_SCL_PIN    27
#define CAM_D0_PIN     5
#define CAM_D1_PIN     18
#define CAM_D2_PIN     19
#define CAM_D3_PIN     21
#define CAM_D4_PIN     36
#define CAM_D5_PIN     39
#define CAM_D6_PIN     34
#define CAM_D7_PIN     35
#define CAM_VSYNC_PIN  25
#define CAM_HREF_PIN   23
#define CAM_PCLK_PIN   22
#define CAM_XCLK_HZ    20000000

#define CAM_DEFAULT_QUALITY 12  // 4..63, меньше — лучше качество/больше трафик
#define CAM_DEFAULT_FPS     25  // 5..30 (лимит на сервере)

// ---------- Пресеты ----------
struct PresetDef { const char *name; int pan; int tilt; };
static const PresetDef PRESETS[] = {
  {"center", PAN_HOME_DEG, TILT_HOME_DEG},
  {"top",    PAN_HOME_DEG, 10},
  {"bottom", PAN_HOME_DEG, 170},
  {"left",   10,  TILT_HOME_DEG},
  {"right",  170, TILT_HOME_DEG},
};
#define PRESET_COUNT (sizeof(PRESETS) / sizeof(PRESETS[0]))
