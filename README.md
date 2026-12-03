# ISOBUS монитор за редова сеялка (ESP32-S3)

Монитор за пневматична редова сеялка за пролетници (царевица, слънчоглед): следи сензорите за семена във всеки ред,
смята **гъстота, пропуски и дублажи**, вдига **аларми с номера на реда** и показва всичко на ISOBUS терминал (VT) –
AgIsoVirtualTerminal или терминала на трактора. Скоростта идва от ISOBUS (AgOpenGPS Task Controller).

*ISOBUS seed monitor for row planters: ESP32-S3, AgIsoStack++, VT + TC-SC + DM1, KiCad hardware. Documentation in Bulgarian.*

![Основен екран (преглед на пула с примерни данни)](docs/screen_main.png)

| Папка | Съдържание |
|---|---|
| [`firmware/`](firmware) | Фърмуер (ESP-IDF 5.4, C++) – виж [firmware/README.md](firmware/README.md) |
| [`isobus-seed-monitor/`](isobus-seed-monitor) | Платка (KiCad 10): захранване 12 V, CAN/ISOBUS (MCP2562), гнезда за ESP32-S3-DevKitC-1 N16R8, аналогови входове |
| [`docs/`](docs) | Изгледи на екраните и на схемата |

## Възможности (версия 0.1.0)

* 6 реда (настройка 1–24; платката има 8 входа за семена, повече – с разширение).
* За всеки ред: гъстота (семена/дка) в последните ~50 m, растения/дка, пропуски %, дублажи %, единични %.
* Аларми: ≥ X пропуска в последните N семена, „няма семе“, няма скорост, нисък вакуум, спрял вал на дисковете (и като DM1).
* Task Controller: по една секция на ред – алармите следят само включените редове, картата на покритието показва реално засятото.
* Симулация без сензори и без трактор – за проба на терминала.

| Таблица | Аларма | 24 реда |
|---|---|---|
| ![](docs/screen_table.png) | ![](docs/screen_alarm.png) | ![](docs/screen_24_rows.png) |

## Състояние

* Фърмуерът се компилира с ESP-IDF 5.4.5; VT пуловете минават проверката на структурата; тестовете на логиката се пускат в GitHub Actions.
* Предстои: входовете за сензорите за семена (след измерване на сигнала им), платката (PCB), проба на стенд и на полето.

## Бърз старт

```powershell
cd firmware
powershell -ExecutionPolicy Bypass -File tools\build.ps1             # Windows, ESP-IDF в C:\Espressif
```

```bash
cd firmware && bash tools/setup_agisostack.sh && idf.py set-target esp32s3 build   # Linux
```

## Лиценз

[MIT](LICENSE). ISOBUS стекът [AgIsoStack++](https://github.com/Open-Agriculture/AgIsoStack-plus-plus) е също MIT и се изтегля отделно.

Ползвате на собствена отговорност – проверете всяка функция на място, преди работа на полето.
