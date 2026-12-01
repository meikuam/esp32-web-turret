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
// ПОДСВЕТКА: GPIO 13 — внешний белый LED (+резистор 2..3 кОм → GND), см. WIRING.md.
// ВАЖНО: onboard-LED AI-Thinker ESP32-CAM сидит на GPIO 4, а GPIO 4 = UART0 TX
// (консоль/загрузка). Ставить LIGHT_LED_PIN 4 нельзя — прошивка отключит консоль.
// (если всё же нужен onboard-LED: LIGHT_LED_PIN 4 → консоль после старта прошивки умрёт)
#define LIGHT_LED_PIN   4
// 0/1/2/3/4/12/16/26/27/32/34..39 — НЕ использовать (docs/DESIGN.md §4.3)

// ---------- Серво ----------
#define SERVO_MIN_DEG  0
#define SERVO_MAX_DEG  180
#define PAN_HOME_DEG   90
#define TILT_HOME_DEG  60

#define EASING_STEP_PCT     20   // % оставшегося расстояния за шаг (плавный ход)
#define EASING_INTERVAL_MS  50   // период шага, мс
// После дохождения до цели сервы удерживают позицию это время, затем
// сигнал гасится (duty 0) — сервы разжимаются и не держатся постоянно.
#define SERVO_RELEASE_HOLD_MS 500

// PWM серво: новый LEDC API arduino-esp32 3.x (ledcAttachChannel/ledcWrite).
// Каналы на таймере 1 — камера занимает таймер 0 (camera_config_t.ledc_timer).
#define SERVO_PWM_FREQ   50     // Гц
#define SERVO_PWM_RES    13     // бит (1 тик = 20000/8192 мкс при 50 Гц)
#define SERVO_PAN_LEDCH   4
#define SERVO_TILT_LEDCH  5
// Диапазон сигнала для 0..180° (мкс). Стандартный безопасный — 1000..2000;
// для полного механического хода SG90 можно расширить до 544..2400.
#define SERVO_MIN_US  1000
#define SERVO_MAX_US  2000

// ---------- Подсветка (внешний LED на GPIO 13; см. примечание выше) ----------
#define LIGHT_PWM_CHANNEL 6     // таймер 1 (камера — таймер 0)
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

// Дефолт — намеренно плохое качество (мелкие кадры, стабильный стрим через прокси).
// Поднять можно слайдером «Качество» в UI (4..63, меньше — лучше).
#define CAM_DEFAULT_QUALITY 20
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
