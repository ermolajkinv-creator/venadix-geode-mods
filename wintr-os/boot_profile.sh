#!/usr/bin/bash
# Optional, machine-specific early module settings for an installed Wintr OS.
set -euo pipefail
export PATH=/usr/bin
export LC_ALL=C
die() { echo "$*" >&2; exit 1; }
absent() { [[ ! -e "$1" && ! -L "$1" ]]; }
contains() { [[ -f "$1" && ! -L "$1" ]] && printf '%s\n' "$2" | cmp -s - "$1"; }
[[ $EUID != 0 ]] && grep -qx 'ID=wintr' /etc/os-release && [[ ! -e /run/archiso/bootmnt/winter/WINTR ]] ||
    die 'Запускай из обычной учётной записи в установленной Wintr OS.'
dir=/etc/modules-load.d
v=$dir/00-wintr-vfat.conf
z=$dir/zfs.conf
bak=$dir/zfs.conf.wintr-r3-backup
[[ ! -L "$dir" && $(stat -c %u "$dir") = 0 && ! -w "$dir" ]] || die 'Нестандартный каталог настроек.'
case "${1:---check}" in
  --remove)
    contains "$v" vfat && absent "$z" && contains "$bak" zfs || die 'Профиль изменён или отсутствует.'
    echo 'Восстановление исходной загрузки модулей Wintr.'
    /usr/bin/sudo /usr/bin/mv -n -- "$bak" "$z"
    absent "$bak" && contains "$z" zfs || die 'Не удалось вернуть zfs.conf.'
    /usr/bin/sudo /usr/bin/rm -- "$v"
    echo 'Готово. Исходные настройки вступят в силу при следующем запуске.'
    exit 0 ;;
  --install|--check) ;;
  *) die 'Параметры --check, --install или --remove' ;;
esac
[[ $(findmnt -no FSTYPE /) = btrfs && $(findmnt -no FSTYPE /boot/efi) = vfat ]] || die 'Другая схема разделов.'
[[ -f $(modinfo -F filename vfat) ]] || die 'Нет отдельного модуля vfat для этого ядра.'
contains "$z" zfs && absent "$v" && absent "$bak" || die 'Настройки модулей уже изменены.'
if pacman -Qqo "$z" >/dev/null 2>&1; then die 'Файлом управляет пакет.'; fi
pools=$(zpool list -H -o name) || die 'Не удалось проверить пулы ZFS.'
devices=$(lsblk -nr -o FSTYPE) || die 'Не удалось проверить разделы.'
[[ -z $pools && $devices != *zfs* ]] && absent /etc/zfs/zpool.cache || die 'Обнаружена конфигурация ZFS.'
if grep -Eq '^[^#].*[[:space:]]zfs([[:space:]]|$)' /etc/fstab; then die 'ZFS присутствует в fstab.'; fi
units=$(systemctl list-unit-files 'zfs*' --no-legend --no-pager) || die 'Не удалось проверить службы ZFS.'
if awk '$2 ~ /^enabled/ {found=1} END {exit !found}' <<< "$units"; then die 'Включены службы ZFS.'; fi
echo 'Wintr OS · ранний запуск VFAT, загрузка ZFS по требованию.'
echo 'Копия настроек ZFS останется в /etc/modules-load.d/zfs.conf.wintr-r3-backup'
echo 'Меню выбора ОС и разделы диска останутся без изменений.'
[[ ${1:-} = --install ]] || exit 0
/usr/bin/sudo -v
contains "$z" zfs && absent "$v" && absent "$bak" || die 'Настройки поменялись во время проверки.'
printf 'vfat\n' | /usr/bin/sudo /usr/bin/tee "$v" >/dev/null
if ! /usr/bin/sudo /usr/bin/mv -n -- "$z" "$bak" || ! absent "$z"; then
    contains "$v" vfat && /usr/bin/sudo /usr/bin/rm -- "$v"
    die 'Не удалось сохранить копию zfs.conf.'
fi
contains "$v" vfat && contains "$bak" zfs || die 'Проверь файлы в /etc/modules-load.d.'
echo 'Готово. Настройки вступят в силу при следующей загрузке Wintr.'
