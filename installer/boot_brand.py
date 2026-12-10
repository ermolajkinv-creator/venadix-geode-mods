"""Rebrand visible loader text and artwork without modifying boot commands."""
import re

EXTRA_CONFIGS = (
    '/boot/syslinux/archiso_head.cfg',
    '/boot/syslinux/archiso_sys.cfg',
    '/boot/syslinux/archiso_pxe-linux.cfg',
)
SPLASH_PATHS = ('/boot/grub/splash.png', '/boot/syslinux/splash.png')

_GRUB_MENU = re.compile(r'''^(\s*menuentry\s+)(["'])(.*?)\2''', re.MULTILINE)
# Covers the original CachyOS ISO and the mixed "WinterOS 0.1.3 / CachyOS" heading.
_GRUB_BASE = re.compile(
    r'(?:\s*/\s*CachyOS|\bCachyOS)(?:\s+\$(?:CACHYOS_VERSION|\{CACHYOS_VERSION\}))?',
    re.IGNORECASE,
)
_GRUB_SPLASH = '''# WinterOS boot artwork
if [ -n "$gfxmode" -a -f /boot/grub/splash.png ]; then
    if insmod png; then
        if insmod gfxterm_background; then
            background_image --mode stretch /boot/grub/splash.png
        fi
    fi
fi
'''


def brand_menu(iso_path, original):
    """Update GRUB menu titles or Syslinux UI strings, preserving internal names."""
    if iso_path in ('/boot/grub/grub.cfg', '/boot/grub/loopback.cfg'):
        def title(match):
            prefix, quote, caption = match.groups()
            caption = _GRUB_BASE.sub(lambda m: '' if '/' in m[0] else 'WinterOS', caption)
            return prefix + quote + caption + quote

        text = _GRUB_MENU.sub(title, original)
        if '# WinterOS boot artwork' not in text:
            # Do not switch terminals here. A loopback host may have selected serial.
            text = re.sub(r'(?m)^([ \t]*menuentry\s)', lambda m: _GRUB_SPLASH + '\n' + m[1],
                          text, count=1)
        return text

    if iso_path == '/boot/syslinux/archiso_sys.cfg':
        # The local media include defines LABEL cos64. PXE has its own entries.
        return re.sub(r'(?im)^([ \t]*DEFAULT[ \t]+)arch64(?=[ \t\r]*$)',
                      r'\g<1>cos64', original)

    lines = []
    in_help = False
    for line in original.splitlines(keepends=True):
        directive = line.strip().upper()
        if directive == 'TEXT HELP':
            in_help = True
        elif directive == 'ENDTEXT':
            in_help = False
        elif in_help or re.match(r'^MENU\s+(TITLE|LABEL)\s', directive):
            line = re.sub(r'\bCachyOS\b', 'WinterOS', line, flags=re.IGNORECASE)
        lines.append(line)
    return ''.join(lines)
