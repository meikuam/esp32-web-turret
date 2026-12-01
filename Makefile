# ============================================================
#  ESP32 Web Turret — сборка/загрузка через arduino-cli
#
#  Библиотеки (AsyncTCP, ESPAsyncWebServer) вендорены в
#  firmware/turret/lib. arduino-cli 1.x не видит lib/ в каталоге
#  скетча, поэтому make перед сборкой сам «ставит» их в каталог
#  пользовательских библиотек (stage-libs). downloads.arduino.cc
#  для этого НЕ нужен.
#
#  Серво-управление — встроенный 50 Гц LEDC-драйвер (без библиотеки).
#
#  Быстрый старт:
#    make setup      # первый раз: конфиг arduino-cli + index + core esp32
#    make build      # компиляция (авто-стагинг библиотек)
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

# Каталог пользовательских библиотек arduino-cli
# (можно переопределить: make build LIBS_DIR=...)
LIBS_DIR        ?= $(HOME)/Arduino/libraries
VENDOR_LIBS     := $(wildcard $(SKETCH)/lib/*)

.PHONY: all setup index core update stage-libs build flash monitor info clean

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

# ------------------------------------------------ libs ----
# Ставит вендоренные библиотеки из firmware/turret/lib в каталог
# пользовательских библиотек arduino-cli (arduino-cli не детектит
# lib/ в каталоге скетча). Идемпотентно: заменяет старые копии.
stage-libs:
	@mkdir -p $(LIBS_DIR)
	@for lib in $(VENDOR_LIBS); do \
	  dst="$(LIBS_DIR)/$$(basename $$lib)"; \
	  rm -rf "$$dst"; \
	  cp -r "$$lib" "$$dst"; \
	  echo "staged: $$dst"; \
	done

# ------------------------------------------------ build ----
build: stage-libs
	$(ARDUINO_CLI) compile --fqbn $(FQBN) --output-dir $(BUILD_DIR) $(SKETCH)

# ------------------------------------------------ flash ----
flash: stage-libs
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
