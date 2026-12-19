#!/usr/bin/python3 -I
"""Run the user dashboard with Wintr OS 1.0's installed GTK control center."""
import argparse
from pathlib import Path
import sys

SYSTEM = Path('/usr/local/lib/winteros')  # Wintr OS 1.0 keeps this ABI path.
HERE = Path(__file__).resolve().parent
sys.path[:0] = [str(HERE), str(SYSTEM)]

from center import Center, Gtk
from gi.repository import GLib
from wintr_dashboard import attach


def build(section='monitor'):
    if GLib.get_application_name() != 'WintrCtrl':
        GLib.set_application_name('WintrCtrl')
    GLib.set_prgname('WintrCtrl')
    win = Center()
    win.set_title('WintrCtrl')
    attach(win, section)
    return win


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description='Центр управления Wintr OS')
    parser.add_argument('--overview', choices=['monitor','disks','updates','apps','quick'], default='monitor')
    args = parser.parse_args()
    window = build(args.overview)
    window.show_all()
    Gtk.main()
