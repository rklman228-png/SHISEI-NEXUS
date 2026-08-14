# Standoff 2 iOS ESP

Текущий этап: обычный ESP без aimbot.

## Есть сейчас

- ImGui + Metal меню поверх игры;
- переключатель ESP;
- box ESP + дистанция;
- исключение локального игрока через PhotonView, когда метод доступен;
- runtime IL2CPP resolver вместо жёстких Standoff 2 RVA;
- поиск полей по типу, поэтому простое смещение полей после обновления не требует ручной замены offset;
- диагностический файл `Documents/so2_esp_resolved.json`.

Меню открыто при старте UI. Жесты базового шаблона: двойной тап тремя пальцами — показать, двойной тап двумя — скрыть.

## Сборка IPA

Workflow `.github/workflows/build-injected-ipa.yml` запускается только вручную и требует прямую ссылку на **decrypted iOS Standoff 2 IPA**. На push он не стартует. Для workflow включена одна concurrency-группа с `cancel-in-progress: true`, поэтому две IPA одновременно не собираются. Результат — ровно один `Standoff2-ESP-unsigned.ipa` artifact.

Шифрованная IPA из App Store не подходит как база для dylib injection. Используй decrypted IPA, которую имеешь право модифицировать.

## JIT

В первом ESP нет `DobbyHook` или runtime code patch: Dobby используется только как запасной symbol resolver. Поэтому модифицированную IPA сначала пробуй **без JIT**. JIT понадобится, если позже добавим hook/patch-механику или если конкретная среда загрузки этого потребует.

## Установка

1. Actions → `Build Standoff 2 ESP IPA` → Run workflow.
2. Вставить прямую ссылку на decrypted Standoff 2 IPA той же версии.
3. Дождаться единственного artifact `Standoff2-ESP-unsigned`.
4. Скачать IPA и установить через свой sideload/signing инструмент.
5. Запустить игру. В меню включить `ESP`; строка `Resolver` показывает состояние авто-резолва.

Upstream build base: `silentninjabee/iOS-ImGui-ModMenu-Template`, pinned commit `4dc0286ec5aaee7cbcd1209c86fc9842e4c54812`.
Mach-O injection tool: `tyilo/insert_dylib`, pinned commit `eb7278162af8fcc372e7f2946a2dee6a386b17d8`.
