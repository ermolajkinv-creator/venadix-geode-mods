#!/usr/bin/bash
# Runs inside the verified CachyOS SquashFS with a private writable overlay.
set -Eeuo pipefail

# arch-chroot gives each invocation a fresh tmpfs at /tmp. The GRUB input and
# output must survive crossing between the bootstrap and the installed tree.
build_loader() (
    local folder guest
    folder=$(mktemp -d -- "$target/var/tmp/winter-grub.XXXXXXXX")
    trap 'rm -rf -- "$folder"' EXIT
    guest=${folder#"$target"}
    {
        printf 'search --no-floppy --fs-uuid --set=root %s\nlinux /boot/vmlinuz-linux-cachyos root=UUID=%s rw\n' "$rootuuid" "$rootuuid"
        printf 'initrd '
        for img in intel-ucode.img amd-ucode.img; do
            [[ ! -s "$target/boot/$img" ]] || printf '/boot/%s ' "$img"
        done
        printf '/boot/initramfs-linux-cachyos.img\nboot\n'
    } > "$folder/grub.cfg"
    arch-chroot "$target" grub-mkstandalone -O x86_64-efi --locales='' --fonts='' \
        -o "$guest/grubx64.efi" "boot/grub/grub.cfg=$guest/grub.cfg"
    test -s "$folder/grubx64.efi"
    install -m644 "$folder/grubx64.efi" "$stage/loader.efi"
)

enable_services() {
    local rc
    local units=(sddm.service NetworkManager.service nix-daemon.socket)
    if [[ $profile == full ]]; then
        units+=(opt-winter-core.automount opt-winter-miracle.automount)
    fi
    if arch-chroot "$target" /usr/bin/env SYSTEMD_OFFLINE=1 systemctl --no-reload --force enable "${units[@]}"; then
        return 0
    else
        rc=$?
    fi
    # A few ISO/systemd combinations crash while enabling unit files. If the
    # target's native systemctl also crashed, install its known boot links
    # offline, idempotently completing any links created before the crash.
    if [[ $rc != 139 ]]; then
        return "$rc"
    fi
    printf '%s\n' 'systemctl завершился с кодом 139. Настраиваю службы в установленной системе напрямую.' >&2
    arch-chroot "$target" /usr/bin/bash -seu -- "$profile" <<'UNIT_LINKS'
set -o pipefail
config=/etc/systemd/system
link_unit() {
    local unit=$1 name=$2 source=/usr/lib/systemd/system/$1
    if [[ -e "$config/$unit" || -L "$config/$unit" ]]; then
        source=$config/$unit
    fi
    [[ -s "$source" ]] || { printf 'Не найден файл службы %s\n' "$unit" >&2; return 1; }
    local link=$config/$name
    install -d -m755 -- "${link%/*}"
    if [[ -e "$link" && ! -L "$link" ]]; then
        printf 'Путь службы занят: %s\n' "$link" >&2
        return 1
    fi
    ln -sfnT -- "$source" "$link"
}
link_unit sddm.service display-manager.service
link_unit NetworkManager.service multi-user.target.wants/NetworkManager.service
link_unit NetworkManager-dispatcher.service dbus-org.freedesktop.nm-dispatcher.service
link_unit NetworkManager-wait-online.service network-online.target.wants/NetworkManager-wait-online.service
link_unit nix-daemon.socket sockets.target.wants/nix-daemon.socket
if [[ $1 == full ]]; then
    for unit in opt-winter-core.automount opt-winter-miracle.automount; do
        link_unit "$unit" "local-fs.target.wants/$unit"
    done
fi
UNIT_LINKS
}

prepare_system() {
    # Private copies in our overlay; the running distribution's pacman is untouched.
    sed -Ei '/^[[:space:]]*SigLevel[[:space:]]*=[[:space:]]*Optional TrustAll/c\SigLevel = Required DatabaseOptional' /etc/pacman.conf
    rm -f /var/lib/pacman/db.lck
    pacman-key --init
    pacman-key --populate archlinux cachyos
    base=(base linux-cachyos linux-firmware mkinitcpio grub efibootmgr e2fsprogs dosfstools
          archlinux-keyring cachyos-keyring cachyos-mirrorlist sudo networkmanager sddm
          gnome-session gnome-shell gnome-control-center nautilus gnome-terminal xdg-desktop-portal-gnome gnome-keyring kdialog wine waydroid zenity unzip firefox flatpak xdg-user-dirs
          pipewire pipewire-pulse wireplumber mesa vulkan-intel vulkan-radeon
          amd-ucode intel-ucode python python-gobject gtk3 python-pillow kitty
          llama-cpp ggml-vulkan nix fastfetch gamemode lib32-gamemode pacman-contrib pkgfile
          fakeroot namcap binutils bubblewrap gawk)
    if [[ $profile == full ]]; then
        install -Dm644 "$payload/root/usr/local/share/winteros/trinity.asc" /usr/local/share/winteros/trinity.asc
        /usr/bin/bash "$payload/root/usr/local/lib/winteros/enable-trinity"
        mapfile -t extras < "$payload/root/usr/local/share/winteros/packages.txt"
        base+=("${extras[@]}")
    fi
    # Fail while the previous OS still occupies / if signatures, network, or disk space fail.
    pacstrap -P "$target" "${base[@]}"
    cp -a "$payload/root/." "$target/"
    cp -a "$stage/root/." "$target/"
    install -d "$target/usr/local/share/winteros/media"
    cp -a "$payload/media/." "$target/usr/local/share/winteros/media/"
    printf 'UUID=%s / ext4 defaults 0 1\nUUID=%s /boot/efi vfat umask=0077,noauto 0 2\n' "$rootuuid" "$espuuid" > "$target/etc/fstab"
    mkdir -p "$target/boot/efi"
    printf 'winteros\n' > "$target/etc/hostname"
    printf '127.0.0.1 localhost\n::1 localhost\n127.0.1.1 winteros.localdomain winteros\n' > "$target/etc/hosts"
    sed -i -E 's/^#(ru_RU.UTF-8 UTF-8|en_US.UTF-8 UTF-8)$/\1/' "$target/etc/locale.gen"
    printf 'LANG=ru_RU.UTF-8\n' > "$target/etc/locale.conf"
    ln -sfn /run/NetworkManager/resolv.conf "$target/etc/resolv.conf"
    arch-chroot "$target" locale-gen
    arch-chroot "$target" useradd -m -G wheel -s /bin/bash "$username"
    printf 'Задай пароль нового пользователя %s. При вводе символы скрыты.\n' "$username"
    arch-chroot "$target" passwd "$username"
    install -d -m750 "$target/etc/sudoers.d"
    printf '%%wheel ALL=(ALL:ALL) ALL\n' > "$target/etc/sudoers.d/10-winter-wheel"
    chmod 440 "$target/etc/sudoers.d/10-winter-wheel"
    arch-chroot "$target" visudo -c
    arch-chroot "$target" /usr/local/lib/winteros/nix-setup
    arch-chroot "$target" /usr/local/lib/winteros/apply-branding
}

provision() {
    export LANG=C.UTF-8
    local target=/mnt payload=/winter stage=/winter-stage
    local profile=$1 username=$2 rootuuid=$3 espuuid=$4
    case "${5:-}" in
        '') prepare_system ;;
        --resume-services) ;;
        *) printf 'Неизвестный режим установки: %s\n' "$5" >&2; return 2 ;;
    esac
    enable_services
    install -d "$target/var/lib/sddm"
    arch-chroot "$target" /usr/local/lib/winteros/preselect-session /usr/share/wayland-sessions/gnome.desktop
    # Force an initramfs build for the installed kernel and verify the actual boot files.
    arch-chroot "$target" mkinitcpio -P
    test -s "$target/boot/vmlinuz-linux-cachyos"
    test -s "$target/boot/initramfs-linux-cachyos.img"
    test -x "$target/usr/local/bin/winter-ai"
    test -x "$target/usr/local/bin/winterl"
    test -x "$target/usr/local/bin/winterctrl"
    test -f "$target/usr/share/applications/winter-nyarch.desktop"
    test -s "$target/usr/local/share/winteros/media/nyarchassistant.flatpak"
    test -s "$target/usr/local/share/winteros/media/qwen2.5-0.5b-instruct-q4_k_m.gguf"
    build_loader
}

if [[ ${BASH_SOURCE[0]} == "$0" ]]; then
    provision "$@"
fi
