# Сборка: arduino-cli + Makefile

Инструкция для Linux/macOS (Windows — аналогично, см. разделы в конце).

## 1. Установка arduino-cli

### Linux (официальный скрипт)

```bash
curl -fsSL https://raw.githubusercontent.com/arduino/arduino-cli/master/install.sh | sh
```

Скрипт ставит бинарь (по умолчанию `~/.local/bin`, либо `$INSTALL_DIR`),
проверка:

```bash
arduino-cli version
```

Если «не найдена» — добавить каталог в `PATH` (для `zsh`):

```bash
echo 'export PATH="$HOME/.local/bin:$PATH"' >> ~/.zshrc && source ~/.zshrc
```

### Linux (AUR / apt — опционально)

```bash
# Arch (AUR, нужен git+AUR-хелпер)
yay -S arduino-cli

# Debian/Ubuntu — пакет в репозитории может быть старым:
sudo apt install arduino-cli
```

### macOS

```bash
brew install arduino-cli
```

### Windows

```powershell
winget install ArduinoCLI
# или: choco install arduino-cli
```

## 2. Конфигурация + обновление index

Один раз (или через `make setup`):

```bash
# 2.1. Создать конфиг и добавить репозиторий ESP32 (arduino-esp32 core)
arduino-cli config init --additional-url https://espressif.github.io/arduino-esp32/package_esp32_index.json

# 2.2. Обновить индексы пакетов (то, что вы и просили — "update index")
arduino-cli core update-index
arduino-cli lib update-index

# 2.3. Установить ядро esp32
arduino-cli core install esp32:esp32
```

> Все эти шаги выполняет `make setup` (см. ниже).

### Внешние библиотеки не нужны

Веб-сервер — `esp_http_server` и камера — `esp32-camera` входят в core `esp32:esp32`;
управление серво — встроенный 50 Гц LEDC-драйвер. `arduino-cli lib install`
и доступ к `downloads.arduino.cc` **не нужны** — только core (устанавливает
`make setup`).

## 3. Сборка / загрузка / монитор (Makefile)

В корне репозитория:

| Команда | Что делает |
|---|---|
| `make setup` | конфиг + index + core (первый раз) |
| `make index` | **обновить индексы** пакетов (package index) |
| `make update` | обновить установленное ядро `esp32:esp32` до последней версии |
| `make core` | (пере)установить ядро |
| `make build` | **компиляция** (`arduino-cli compile --fqbn esp32:esp32:esp32cam`) |
| `make flash` | **загрузка** на плату (`arduino-cli upload`) |
| `make monitor` | **серийный монитор** 115200 |
| `make info` | версии, board list, core list, lib list |
| `make clean` | удалить `firmware/build/` |

Переопределения переменных:

```bash
make build FQBN=esp32:esp32:esp32cam          # FQBN (по умолчанию AI Thinker ESP32-CAM)
make flash PORT=/dev/ttyACM0                  # порт COM/tty
make flash PORT=COM5                          # Windows
make monitor MONITOR_BAUD=921600              # скорость монитора
```

## 4. Полный цикл (пример)

```bash
make setup     # 1 раз
make build     # компиляция → firmware/build/
make flash     # загрузка (PORT=... при необходимости)
make monitor   # лог: [servo] init, [wifi]..., [camera]..., [http] server ready
```

## 5. Диагностика

```bash
make info                      # что установлено, какая плата видна
arduino-cli debug info --fqbn esp32:esp32:esp32cam   # (опционально)
```

### Если порт не виден

- Linux: `ls /dev/ttyUSB* /dev/ttyACM*`; права: `sudo usermod -aG dialout $USER` (перелогин).
- При загрузке на AI-Thinker — **удерживать кнопку BOOT** (bootloader mode).
- Если `ESP32-CAM` определяется как `ttyACM0` (USB-serial CDC), а не `ttyUSB0`
  (FTDI) — `make flash PORT=/dev/ttyACM0`.

### Если «no matching packages found» / «core not found»

1. `arduino-cli config show` — проверить, что в `additional_url` есть
   `https://espressif.github.io/arduino-esp32/package_esp32_index.json`.
2. `make index` — обновить индексы.
3. `make core` — переустановить ядро.

### Если ядро/библиотеки core не найдены

- `arduino-cli core list` — установлен ли core `esp32:esp32`;
- `make index` — обновить индексы; `make core` — переустановить ядро.
- Внешние библиотеки проекту не нужны; `esp_http_server` и `esp32-camera`
  входят в core.

## 6. CI (опционально)

Makefile можно вызвать из GitHub Actions:

```yaml
- uses: arduino/setup-arduino-cli@v1
  with:
    version: latest
- run: make setup && make build
```
