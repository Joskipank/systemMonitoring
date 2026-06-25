# SysMon — мониторинг системы

Кроссплатформенная утилита мониторинга нагрузки на C++17: собирает метрики
**ЦП / ОЗУ / диска** в реальном времени, ведёт **журнал событий**, строит
**отчёты** (текст / JSON / CSV / HTML) и поднимает **веб-интерфейс** с живыми
графиками. Без внешних зависимостей — нужен только компилятор C++ и CMake.

Работает на **Linux** (чтение `/proc`, `statvfs`) и **Windows** (WinAPI:
`GetSystemTimes`, `GlobalMemoryStatusEx`, `GetDiskFreeSpaceEx`). Веб-сервер
встроенный, на сокетах (POSIX / Winsock), без сторонних HTTP-библиотек.

---

## Возможности

- Сбор метрик в отдельном потоке с заданным интервалом.
- Механизм **сигналов/слотов** (`Signal<Args...>`) — модули слабо связаны:
  поток сбора лишь «излучает» сигнал нового снимка, а журнал, буфер и веб-слой
  подписываются на него.
- Потокобезопасный кольцевой буфер истории метрик.
- Журнал в простом текстовом формате, пригодном для последующего разбора.
- Аналитика журнала: min / avg / p95 / max по каждой метрике, подсчёт пиков,
  выборка последних предупреждений и ошибок.
- Экспорт отчёта в text / JSON / CSV / HTML.
- Веб-панель: живой график на `<canvas>`, показания по ядрам, журнал с
  фильтрами, вкладка отчёта. Всё на чистом JS, без CDN.

---

## Архитектура

Проект разбит на три части, которые собираются в одну библиотеку `sysmon`
и два приложения.

```
        ┌──────────────────────── ЯДРО (Dev1) ────────────────────────┐
        │  SystemCollector ──► Monitor(поток сбора) ──► MetricBuffer    │
        │                          │  Signal<MetricSample>             │
        │                          ▼                                   │
        │                       Logger (слот) ──► журнал .log          │
        └───────────────────────────┬──────────────────────────────────┘
                                     │  читает журнал
        ┌──────────────── АНАЛИТИКА (Dev2) ───────────────┐
        │  LogParser ─► LogAnalyzer ─► ReportGenerator     │
        │              (статистика, пики)  (text/json/csv/html)
        └───────────────────────────┬─────────────────────┘
                                     │  отдаёт JSON / отчёт
        ┌──────────────── ИНТЕРФЕЙС (Dev3) ───────────────┐
        │  HttpServer (потоки) ─► ApiRouter ─► REST API    │
        │                         apps/frontend (HTML/JS)  │
        └──────────────────────────────────────────────────┘
```

### Распределение работ

| Часть | Зона ответственности | Расположение |
|-------|----------------------|--------------|
| **Dev1 — Ядро** | сбор метрик, многопоточный `Monitor`, сигналы/слоты, буфер, журнал | `include/sysmon/core`, `source/core` |
| **Dev2 — Аналитика** | разбор журнала, статистика, генерация отчётов | `include/sysmon/analytics`, `source/analytics` |
| **Dev3 — Интерфейс** | HTTP-сервер, REST API, веб-панель | `apps/backend`, `apps/frontend` |
| Интеграция | сборка всего вместе, CLI | `apps/standalone`, `all` |

> Весь код, кроме веб-фронтенда, написан на C++. Фронтенд (`apps/frontend`)
> — это HTML/CSS/JS, который отдаётся встроенным сервером.

---

## Структура репозитория

```
systemMonitoring/
├── include/sysmon/
│   ├── core/        Signal, Metrics, ICollector, SystemCollector,
│   │                MetricBuffer, Logger, Monitor
│   └── analytics/   LogEntry, LogParser, Statistics, LogAnalyzer, ReportGenerator
├── source/
│   ├── core/        реализация ядра (+ SystemCollector_linux/_windows)
│   └── analytics/   реализация аналитики
├── apps/
│   ├── backend/     HTTP-сервер на C++ (HttpServer, ApiRouter, main)
│   ├── frontend/    веб-панель (index.html, style.css, app.js)
│   └── standalone/  CLI-утилита (сбор + анализ)
├── all/             super-build (собирает библиотеку + все приложения)
├── data/sample.log  пример журнала для демонстрации аналитики
└── CMakeLists.txt   корневой проект
```

---

## Сборка

Нужны: компилятор C++17 (GCC / Clang / MSVC) и CMake ≥ 3.16.

```bash
cmake -S all -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
```

Бинарники появятся в `build/sysmon/apps/standalone/` и
`build/sysmon/apps/backend/` (на Windows — в подпапке `Release/`).

### Windows (Visual Studio)

```powershell
cmake -S all -B build
cmake --build build --config Release
```

---

## Запуск

### Веб-интерфейс

```bash
./build/sysmon/apps/backend/sysmon-server --port 8080 --interval 1000 --web apps/frontend
```

Откройте <http://localhost:8080>. Параметры:

| Опция | Назначение | По умолчанию |
|-------|-----------|--------------|
| `--host` | адрес прослушивания | `0.0.0.0` |
| `--port` | порт | `8080` |
| `--interval` | интервал опроса, мс | `1000` |
| `--log` | путь к журналу | `sysmon.log` |
| `--web` | каталог фронтенда | `apps/frontend` |

REST API: `/api/metrics`, `/api/history?n=`, `/api/logs?n=`, `/api/report`,
`/api/report.txt`, `/api/export.csv`.

### CLI

Собрать метрики 10 секунд и напечатать отчёт:

```bash
./build/sysmon/apps/standalone/sysmon-cli --duration 10 --interval 1000
```

Разобрать готовый журнал (без сбора метрик):

```bash
./build/sysmon/apps/standalone/sysmon-cli --analyze data/sample.log --format text
# --format также принимает json | csv | html
```

---

## Формат журнала

Одна строка — один снимок, легко парсится:

```
2026-06-20T14:00:00Z [INFO] cpu=10.6 mem=41.6 disk=70.1 msg=tick
```

Поля: метка времени UTC (ISO-8601), уровень (`INFO`/`WARN`/`ERROR`), загрузка
ЦП, ОЗУ и диска в процентах, текст сообщения.

---

## Лицензия

MIT — см. [LICENSE](LICENSE).
