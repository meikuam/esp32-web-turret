# ============================================================
#  ESP32 Web Turret — сборка/загрузка через arduino-cli
#
#  Внешние библиотеки НЕ нужны: веб — `esp_http_server` (входит в
#  core), камера — `esp32-camera` (в core), серво — встроенный
#  50 Гц LEDC-драйвер. Нужен только core esp32:esp32.
#
#  Быстрый старт:
#    make setup      # первый раз: конфиг arduino-cli + index + core esp32
#    make build      # компиляция
#    make flash      # загрузка (PORT=/dev/ttyUSB0 по умолчанию)
#    make monitor    # серийный монитор 115200
#
#  Переопределения (примеры):
#    make flash PORT=/dev/ttyACM0
#    make flash PORT=COM5            # Windows
#    make monitor MONITOR_BAUD=921600
#    make build ARDUINO_CLI=/path/to/arduino-cli
#
#  Документация: docs/BUILD.md
# ============================================================

# arduino-cli: из PATH, иначе локальный bin/arduino-cli в корне репозитория
ARDUINO_CLI     ?= $(shell command -v arduino-cli 2>/dev/null || echo bin/arduino-cli)
FQBN            ?= esp32:esp32:esp32cam          # AI Thinker ESP32-CAM
SKETCH          := firmware/turret
BUILD_DIR       := firmware/build
PORT            ?= /dev/ttyUSB0
MONITOR_BAUD    ?= 115200
CORE            := esp32:esp32
ESP32_INDEX_URL := https://espressif.github.io/arduino-esp32/package_esp32_index.json
ADDITIONAL      ?= --additional-urls $(ESP32_INDEX_URL)

.PHONY: all setup index core update build flash monitor info clean

all: setup build

# ------------------------------------------------ setup ----
# Первый запуск: конфиг arduino-cli + index + core esp32
setup:
	-$(ARDUINO_CLI) config show >/dev/null 2>&1 || $(ARDUINO_CLI) config init
	$(MAKE) index
	$(ARDUINO_CLI) core install $(ADDITIONAL) $(CORE)

# ------------------------------------------------ index ----
# Обновить индекс пакетов плат (package index)
index:
	$(ARDUINO_CLI) core update-index $(ADDITIONAL)

# Ядро esp32:esp32 — (пере)установка
core:
	$(ARDUINO_CLI) core install $(ADDITIONAL) $(CORE)

# Ядро esp32:esp32 — обновление до последней версии из index
update:
	$(ARDUINO_CLI) core update $(ADDITIONAL)

# ------------------------------------------------ build ----
build:
	$(ARDUINO_CLI) compile --fqbn $(FQBN) --output-dir $(BUILD_DIR) $(SKETCH)

# ------------------------------------------------ flash ----
flash:
	$(ARDUINO_CLI) upload --fqbn $(FQBN) --port $(PORT) $(SKETCH)

# ------------------------------------------------ monitor --
monitor:
	$(ARDUINO_CLI) monitor --port $(PORT) --baud $(MONITOR_BAUD) --config-passthrough

# ------------------------------------------------ info -----
info:
	$(ARDUINO_CLI) version
	$(ARDUINO_CLI) board list
	$(ARDUINO_CLI) core list
	$(ARDUINO_CLI) lib list

# ------------------------------------------------ clean ----
clean:
	rm -rf $(BUILD_DIR)
