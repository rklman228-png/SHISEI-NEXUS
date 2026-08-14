# Standoff 2 iOS ESP

Обычный ESP для Standoff 2 iOS. Текущий целевой билд: **0.39.2 (3897)**, Unity **6000.3.5f1**.

## Что уже есть

- полностью vendored исходный код в `source/` — сборка больше не клонирует чужой mod-menu template;
- ImGui + Metal меню поверх игры;
- ESP toggle;
- box ESP + дистанция;
- исключение локального игрока;
- два режима резолва:
  - runtime IL2CPP autoresolver, если IL2CPP exports доступны;
  - проверенный iOS 0.39.2 static fallback с RVA из decrypted App Store build;
- fallback отслеживает `PlayerController` через `PlayerController.Update` и Dobby;
- диагностический `Documents/so2_esp_resolved.json`;
- отдельная сборка маленького raw `SO2ESP.dylib` для LiveContainer.

Aimbot пока не добавлен.

## Проверенная база 0.39.2

Использовалась decrypted App Store IPA:

- bundle id: `com.axlebolt.standoff2`;
- version: `0.39.2`;
- build: `3897`;
- main executable `cryptid 0`;
- `UnityFramework` `cryptid 0`;
- UnityFramework UUID: `22AB9EC2-794C-3081-9845-89CEA4B568BC`;
- `global-metadata.dat` присутствует;
- metadata version 39;
- Unity version `6000.3.5f1`.

Анализ сделан текущим Cpp2IL/LibCpp2IL, потому что старый Il2CppDumper не поддерживает metadata v39.

## Сборка

Единственный оставленный workflow: `.github/workflows/build-livecontainer-tweak.yml`.

Он собирает **ровно один** arm64 dylib, проверяет его через `file`/`otool` и падает, если обнаружит `/var/jb` или Substrate dependency.

Результат: `SO2ESP-LiveContainer` artifact с `SO2ESP.dylib` и небольшим ZIP.

Полной сборки/перепаковки Standoff IPA в репозитории больше нет.

## LiveContainer

1. Один раз импортировать Standoff 2 0.39.2 IPA в LiveContainer.
2. В разделе Tweaks создать папку, например `SO2ESP`.
3. Импортировать в неё `SO2ESP.dylib`.
4. В настройках Standoff выбрать эту tweak folder и оставить TweakLoader включённым.
5. Запустить Standoff.
6. В меню включить `ESP`.

Меню показывается после загрузки. Двойной тап **3 пальцами** — показать меню; двойной тап **2 пальцами** — скрыть.

### JIT

Сначала можно попробовать обычный запуск. Если runtime IL2CPP resolver доступен, статический hook не нужен.

Если в строке Resolver появляется `0.39.2 static hook failed - relaunch Standoff with JIT`, перезапусти Standoff из LiveContainer **с JIT**. Static fallback использует DobbyHook для `PlayerController.Update`.

## Структура

- `source/` — полный self-contained исходный код;
- `source/Esp/SO2ESP.mm` — Standoff-specific resolver/ESP;
- `source/ImGuiDrawView.mm` — меню и Metal rendering;
- `source/Makefile` — чистая arm64 LiveContainer сборка;
- `.github/workflows/build-livecontainer-tweak.yml` — единственный CI build.

Upstream UI base был зафиксирован на `silentninjabee/iOS-ImGui-ModMenu-Template` commit `4dc0286ec5aaee7cbcd1209c86fc9842e4c54812`; его исходники уже находятся внутри `source/` вместе с лицензией.
