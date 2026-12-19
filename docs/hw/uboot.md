# U-Boot aries и booter на телефоне — инструкция владельцу (M0.5.5, M4)

Статус: **собрано, на телефоне не запускалось.** QEMU для S5PV210 нет — первая проверка будет
на телефоне. Решения — D-011.

## Что прошивается и куда

| Файл | Куда | Хеш (sha256) |
|---|---|---|
| `local/flash/u-boot.bin` (429 584 байт, v5) | раздел **KERNEL** (тот же, куда CM7 кладёт `boot.img`) | `146b65a938ba24e69a26c36ecee216da3d14922995966f6a14440e13f4b204b6` (v5, booter на 0x30800000, D-012) |
| `local/flash/sdcard/galaxys/booter.bin` | **файл** на microSD (FAT32), не прошивка | см. `local/flash/SHA256SUMS` |
| `local/flash/cm7-boot.img` | возврат к CM7: снова в KERNEL | `8fd5c310d4b587a6f8e823c78cc29adac7cb40e330c6a06f38d4c9ef45bbdd4d` |

На SD сейчас лежит **dry-run** booter: проходит всю подготовку (ядро, DeviceTree, boot_args),
печатает всё на экран и в RAM-лог и **останавливается перед прыжком в ядро**. Боевой
(`local/flash/booter-full.bin`) кладём вместо него после успешного dry-run.

## Чем наша сборка U-Boot безопаснее стоковой aries

Стоковый U-Boot aries рассчитан на свою UBI-разметку: его пункт меню по умолчанию (Fastboot,
через 20 с) делает `ubi part ubi` на области `0x2380000–0x1EB00000`, а там у CM7 лежат
system/cache/datadata/**EFS**/radio; он хранит env в OneNAND (`saveenv` по `0x1940000`) и имеет
пункты «Update u-boot» / «Update SPL». У нас (`tools/uboot/`, `tools/build-uboot.sh`):
- env только в RAM (`ENV_IS_NOWHERE`), команд OneNAND/UBI/mtdparts/fastboot/DFU/thor нет вообще;
- меню из 5 пунктов, ни один не пишет во внутреннюю память:
  1. **XNU boot** — `galaxys/booter.bin` с microSD → `0x30800000`, `go` (D-012);
  2. **XNU probe** — дампы регистров экрана/тактирования/таймера/VIC в `galaxys/*.bin` на microSD;
  3. **Dump RAM log** — `0x34F00000` (1 МиБ) → `galaxys/xnulog.bin`;
  4. **microSD — USB Mass Storage** — карта видна на ПК как флешка;
  5. **Reboot**.
- сборка проверяет, что опасных опций и строк стокового меню в образе нет.

Пишет U-Boot только на microSD (FAT), и только в пунктах 2–3.

## ⚠ Перед прошивкой

- Прошивается **только KERNEL**. Никогда не трогать SPL/PBL/SBL (`--PRIMARY_BOOT`, `--SECONDARY_BOOT`,
  `--IBL+PBL`, `--SBL`), `--EFS`, `--PARAM`, не ставить галочку re-partition, не шить PIT.
- Бэкап EFS уже снят (`docs/hw/backup.md`) — убедитесь, что копия лежит вне телефона.
- Пока стоит U-Boot, CM7 не загрузится, а recovery по кнопкам не откроется (у U-Boot своя
  комбинация). Download mode (Vol− + Home + Power) остаётся — он в SBL, U-Boot его не касается.
- Батарея заряжена > 50 %, кабель не дёргать во время прошивки.

## Шаги

1. microSD (до 32 ГБ) отформатировать в FAT32, создать каталог `galaxys`, скопировать туда
   `local/flash/sdcard/galaxys/booter.bin`. Вставить карту в телефон.
2. Выключить телефон, войти в Download mode: **Vol− + Home + Power**, подключить USB.
3. Проверить связь (ничего не пишет):
   ```powershell
   heimdall detect
   ```
4. **Это запись во внутреннюю память телефона (раздел KERNEL).**
   ```powershell
   heimdall flash --KERNEL local\flash\u-boot.bin --no-reboot
   ```
   Дождаться «Upload successful», затем перезагрузить телефон долгим Power (или батарея на 2 с).
5. Меню U-Boot: **Power + Home** при включении (у Galaxy S). Перемещение — громкость, выбор — Power
   (если не так — сфотографируйте экран, разберёмся). Без кнопок U-Boot сам идёт по distro boot
   с microSD (карта без `extlinux.conf` — ничего не произойдёт, останется в консоли).
6. Пункт **XNU probe** → затем **microSD — USB Mass Storage** → на ПК забрать из `galaxys/`
   файлы `fimd.bin clock.bin pwm.bin vic0.bin` → положить в `docs/hw/logs/`.
7. Пункт **XNU boot** (dry-run): на экране текст booter'а и цветные полосы внизу:
   синяя (booter запустился) → зелёная (ядро разложено) → жёлтая (DeviceTree и boot_args) →
   фиолетовая (dry-run, стоп). Красная — panic booter'а. Сфотографировать экран.
8. Перезагрузка (долгий Power) → меню → **Dump RAM log** → USB Mass Storage → забрать
   `galaxys/xnulog.bin` (проверяем, переживает ли RAM перезагрузку; начинается с `GSLG`).

Если экран после «XNU boot» чёрный — значит booter не узнал состояние экрана и не трогал его
(текст всё равно в RAM-логе, шаг 8).

## Кнопки меню (2026-12-19)

В U-Boot v1–v3 кнопки не работали: автоопределение выбирало плату «aries» без gpio-keys. С v4
(патч 0003, принудительно galaxys) кнопки работают: громкость — перемещение, Power — выбор.

### Автосохранение (с v2)

На телефоне владельца меню не реагирует на кнопки; по таймауту (20 с) выполняется первый пункт
«XNU boot». Поэтому с v2 этот пункт сам, до запуска booter: показывает `coninfo` (список устройств
ввода, 5 с — можно сфотографировать), сохраняет **в корень карты** прошлый RAM-лог `galaxys-xnulog-prev.bin`
(если пережил сброс), дампы `galaxys-{fimd,clock,pwm}.bin` (VIC и GPIO читает booter: U-Boot на чтении VIC0 падает)
(fatwrite U-Boot 2018.09 не пишет в подкаталоги), печатает выбранный DT платы.
Всё пишется только на microSD. Карту читать на ПК (кард-ридер), USB Mass Storage без кнопок
недоступен.

## Возврат к CM7

Download mode → **запись в KERNEL**:
```powershell
heimdall flash --KERNEL local\flash\cm7-boot.img
```
Данные CM7 при этом не затрагиваются (U-Boot их не трогал).

## microSD с iOS 6 (M6, D-014)

Образ: `local\flash\sdcard-ios6\galaxys-sd-ios6.img` (2,28 ГБ; хеши в `SHA256SUMS` рядом).
Разделы: 1 — FAT32 `GALAXYS` (`galaxys\booter.bin` — корень на карте, `galaxys\booter-ramdisk.bin` —
старая загрузка Darwin из ramdisk), 2 — HFS+ корень iOS, 3 — HFS+ `/private/var`.

> ⚠ Запись образа **стирает всю microSD**. Сначала скопируйте с карты нужные файлы.
> В программе записи проверьте, что выбран именно картридер с microSD (≈32 ГБ), а не другой диск.
> Во внутреннюю память телефона ничего не пишется; U-Boot в разделе KERNEL остаётся прежним.

1. Записать образ на карту: balenaEtcher (Flash from file) или Rufus (режим DD-образа).
2. Windows покажет только диск `GALAXYS`; на предложения отформатировать другие разделы — **отказаться**.
3. Карту в телефон → меню U-Boot → **XNU boot**. Экран: строки `[galaxys-sd]`, `BSD root: disk0s2`,
   монтирование `/` и `/private/var`, дальше запуск служб iOS (приглашения `login:` у iOS нет).
4. Через 3–5 минут: зажать Power → U-Boot → **Dump RAM log** → прислать `galaxys-xnulog.bin` и фото экрана.

Вернуть загрузку из ramdisk: на диске `GALAXYS` переименовать `galaxys\booter.bin` → `booter-sdroot.bin`,
`galaxys\booter-ramdisk.bin` → `booter.bin`.
