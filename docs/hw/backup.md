# Бэкап EFS/IMEI и состояния телефона (GT-I9000, CyanogenMod 7.2)

> **Выполнено 2026-12-19** — см. `backup-hashes.txt` и раздел «Фактически» в конце.

Зачем: раздел EFS (IMEI, калибровка радио, `nv_data.bin`) уникален для телефона. Наша прошивка
(U-Boot в раздел KERNEL) его не трогает, но если что-то пойдёт не так, без бэкапа IMEI не вернуть.
Всё ниже только **читает** телефон; ничего не прошивается и не стирается.

## Что сделать владельцу (один раз)
1. Настройки → О телефоне → 7 раз нажать «Номер сборки», если «Для разработчиков» скрыто
   (в CM 7.2 обычно уже видно: Настройки → Приложения → Разработка).
2. Включить **Отладка по USB**.
3. Настройки → CyanogenMod → (Производительность/Приложения) → **Root-доступ: «Приложения и ADB»**
   (в CM 7.2 пункт может называться «Root access»). Приложение Superuser должно разрешить adb.
4. Подключить телефон кабелем к ПК. На экране телефона может появиться запрос — разрешить.
5. Сказать агенту «подключил».

## Что делает агент (команды, только чтение)
```powershell
adb devices
adb shell su -c "id"
adb shell su -c "mount" > docs/hw/logs/cm72-mount.txt
adb shell su -c "cat /proc/partitions" > docs/hw/logs/cm72-partitions.txt
adb shell su -c "cat /proc/mtd" > docs/hw/logs/cm72-mtd.txt
adb shell getprop > docs/hw/logs/cm72-getprop.txt
```
Затем по выводу `mount` найти устройство, на котором смонтирован `/efs` (на i9000 обычно
`/dev/block/stl3`), и снять образ и архив (на внутреннюю память — microSD не нужна):
```powershell
adb shell su -c "dd if=/dev/block/stl3 of=/sdcard/efs-stl3.img bs=4096"
adb shell su -c "tar czf /sdcard/efs-files.tgz /efs"
adb pull /sdcard/efs-stl3.img local/backup/
adb pull /sdcard/efs-files.tgz local/backup/
```
Дополнительно (тоже только чтение): образы разделов загрузчиков/ядра для возврата — по таблице
из `/proc/mtd` или `/proc/partitions` (`boot`, `recovery`, при MTD-раскладке CM7 — `mtdblock*`).

Хеши `sha256` всех файлов → `docs/hw/backup-hashes.txt` (в git — только хеши). Сами образы —
`local/backup/` (в `.gitignore`); владельцу рекомендуется скопировать их ещё в одно место.

## Чего не делаем
- Никаких `dd of=/dev/block/...` (запись), `heimdall flash`, `erase` — только по отдельному решению.
- Не трогаем IBL/PBL/SBL и не шьём SPL.

## Фактически (2026-12-19)
- `adb shell` в CM 7.2 сразу root (uid=0); `su -c "..."` без вложенных кавычек зависает — не нужен.
- Раскладка **MTD** (galaxysmtd): `/efs` = yaffs2 на `mtdblock4` (12.8 МБ). Сырое чтение
  `mtdblock0/4` даёт I/O error после нескольких КБ, `nanddump /dev/mtd/mtd4` читает не тот объём
  (остановлен на 2 ГБ) — **сырые образы не снимаются; бэкап — файловый** (`tar /efs`, `/radio`),
  этого достаточно для восстановления IMEI (`nv_data.bin`, `.nv_data.bak`).
- Логи: `docs/hw/logs/cm72-system.txt`, `cm72-getprop.txt`.
