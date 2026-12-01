# ESP32 Web Turret

Веб-камера на ESP32-CAM с управлением поворотом (pan/tilt) прямо из браузера.

- 📹 Live-видео — MJPEG-поток по HTTP (`http://<host>:81/stream`) — плавный стрим 640×480
- 🎮 Два сервопривода 9g: **pan** (влево-вправо) и **tilt** (вверх-вниз), плавное движение (easing)
- 🕹️ Управление из браузера: стрелки (зажать → вращение), слайдеры, пресеты
- 🔆 **Подсветка** — белый LED на GPIO 13 (кнопка «Включить» + слайдер яркости)
- 📶 Wi-Fi STA с fallback в AP-режим, mDNS (`turret.local`), OTA-обновления

## Состав проекта

| Файл | Назначение |
|---|---|
| [`docs/DESIGN.md`](docs/DESIGN.md) | Дизайн-документ: архитектура, пины, API, риски |
| [`docs/WIRING.md`](docs/WIRING.md) | Подключение: питание, сервы, защита от brownout |
| [`firmware/turret/`](firmware/turret/) | Прошивка (Arduino sketch) |

## Аппаратная часть

| Компонент | Примечание |
|---|---|
| AI-Thinker ESP32-CAM (OV2640) | board «AI Thinker ESP32-CAM» в Arduino IDE |
| 2 × micro servo 9g (SG90) | pan + tilt |
| БП 5V ≥ 2A | **отдельный rail**, общий GND с ESP32-CAM (см. WIRING.md) |

**Пины:** pan = **GPIO 14**, tilt = **GPIO 15**, подсветка = **GPIO 13** (внешний белый LED).
Полная таблица — в [`docs/DESIGN.md` §4.3](docs/DESIGN.md).

## Прошивка

### 1. Настройка Arduino IDE

1. Поставить адрес для ESP32 в «Дополнительные места для загрузки плат»
   (`https://espressif.github.io/arduino-esp32/package_esp32_index.json`) и установить
   плату **ESP32**.
2. Поставить плату: **AI Thinker ESP32-CAM**.
3. Внешние библиотеки **не нужны**: веб — `esp_http_server` (входит в core),
   камера — `esp32-camera` (в core), серво — встроенный 50 Гц LEDC-драйвер.

### 2. Конфигурация

Открыть [`firmware/turret/config.h`](firmware/turret/config.h) и заполнить:

```cpp
#define WIFI_SSID     "YOUR_WIFI_SSID"
#define WIFI_PASSWORD "YOUR_WIFI_PASSWORD"
```

### 3. Сборка и загрузка

- Sketchbook → `firmware/turret` (открыть `turret.ino`);
- Настройки → «Серийный монитор»: 115200;
- **Записать (Upload)**. Если не определяется порт:
  - держать кнопку **BOOT** при загрузке (bootloader mode);
  - при ошибках SPI/boot — отключить сервы (см. WIRING.md §4).

### 4. Подключение

- IP из монитора серийного порта (или `arp -a` в домашней сети);
- либо [`http://turret.local`](http://turret.local);
- если Wi-Fi не зашёл — AP-режим: сеть **`turret-ap`** (пароль `turret123`),
  адрес `http://192.168.4.1`.

## API (кратко)

| Метод | Описание |
|---|---|
| `GET /` | веб-интерфейс |
| `GET /api/state` | текущие углы pan/tilt + подсветка |
| `GET /api/config` | IP, FW, PSRAM, разрешение |
| `GET /api/pan?deg=0..180` | абсолютный угол pan |
| `GET /api/tilt?deg=0..180` | абсолютный угол tilt |
| `GET /api/move?dx=±N&dy=±N` | относительный шаг (стрелки) |
| `GET /api/speed?deg=1..10` | размер шага для `/api/move` |
| `GET /api/preset?name=center\|top\|bottom\|left\|right` | пресеты |
| `GET /api/light?on=0\|1` / `?val=0..255` | **подсветка** (вкл/выкл, яркость) |
| `GET /api/quality?val=4..63` | JPEG-качество (меньше — лучше) |
| `GET /api/fps?val=5..30` | FPS |
| `GET /api/size?svga=0\|1` | 640×480 / 800×600 (нужен PSRAM) |
| `GET /api/reboot` | перезагрузка |

Видео: `http://<host>:81/stream` (MJPEG, `multipart/x-mixed-replace`).

## Известные ограничения (v1)

- SD-карта не используется (пины 13/14/15 — её линии; при вставке карты — менять пин-аут);
- позиция серво не сохраняется после перезагрузки (возврат в центр);
- буферы кадров выделяются под SVGA (максимум UI): UXGA-буферы + VGA-кадры на этой
  плате вешают DMA-стек (проверено), поэтому разрешение выше SVGA не используется.
