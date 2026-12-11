"""Recreate a pre-activation 1.0 staging tree where systemctl failed."""
import contextlib
import os
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch

import setup
from transaction import AREA

SOURCE = Path(__file__).resolve().parents[1]
ROOT = {'uuid': '12340000-0001-4cca-8154-123400005678', 'pkname': '/dev/test', 'path': '/dev/test7',
        'partuuid': '56780000-0002-45ab-8c31-567800001234', 'size': 80 * 2**30}
ESP = {'uuid': 'A1B2-C3D4', 'pkname': '/dev/test', 'path': '/dev/test1', 'partuuid': 'efi', 'size': 2 * 2**30}


def payload(name):
    if name == 'provision.sh':
        return (SOURCE/'installer/provision.sh').read_bytes()
    return (SOURCE / name).read_bytes()


class ResumeSetup(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.directory = Path(temp.name)
        self.old = self.directory/'disk'
        self.area = self.old / AREA
        self.new = self.area/'new'
        self.new.mkdir(parents=True)
        self.area.chmod(0o700)
        self.previous = self.area/'previous'
        self.previous.mkdir()
        (self.old/'nyarch-file').write_text('kept')
        (self.area/'building').write_text('WinterOS Setup 1\n')
        for d in ('dev','run','proc','sys','tmp','boot','var/lib/pacman/local','usr/lib','etc/sudoers.d',
                  'usr/local/lib/winteros'):
            (self.new/d).mkdir(parents=True)
        (self.new/'etc/fstab').write_text('UUID=' + ROOT['uuid'] + ' / ext4 defaults 0 1\nUUID='
                                         + ESP['uuid'] + ' /boot/efi vfat umask=0077,noauto 0 2\n')
        (self.new/'etc/group').write_text('wheel:x:998:winteruser\n')
        (self.new/'etc/shadow').write_text('winteruser:$y$test:20700:0:99999:7:::\n')
        (self.new/'etc/passwd').write_text('winteruser:x:1000:1000::/home/winteruser:/bin/bash\n')
        (self.new/'etc/sudoers.d/10-winter-wheel').write_text('%wheel ALL=(ALL:ALL) ALL\n')
        (self.new/'usr/lib/os-release').write_text('NAME=WinterOS\nID=winteros\n')
        for n in ('etc/winteros-release', 'usr/local/lib/winteros/preselect-session'):
            (self.new/n).write_bytes(payload('root/' + n))
        # Nonprivileged CI cannot chown the fixture to root. Keep the dir type/mode
        # conditions and exercise the real root ownership check when running as root.
        if os.getuid():
            from stat import S_IMODE
            self.start(patch.object(setup, 'area_ok', lambda p: p.is_dir() and not p.is_symlink()
                                    and S_IMODE(p.stat().st_mode) == 0o700))

    def start(self, patcher):
        self.addCleanup(patcher.stop)
        return patcher.start()

    def settings(self):
        return setup.staged_settings(self.old, ROOT, payload)

    def test_detects_profile_user_and_efi(self):
        self.assertEqual(self.settings(), (ESP['uuid'], 'winteruser', 'gnome'))
        db = self.new/'var/lib/pacman/local'
        for name in ['xfce4-session-4.20.4-1', 'hyprland-0.58.0-1']:
            (db/name).mkdir()
            (db/name/'desc').touch()
        self.assertEqual(self.settings(), (ESP['uuid'], 'winteruser', 'full'))
        (db/name/'desc').unlink()
        with self.assertRaises(ValueError):
            self.settings()

    def test_declines_wrong_or_unprepared_target(self):
        for path, alternate in [
            (self.new/'etc/fstab', 'UUID=other / ext4 defaults 0 1'),
            (self.area/'building', 'Something else'),
            (self.new/'etc/shadow', 'winteruser:!:20000::::::'),
            (self.new/'usr/lib/os-release', 'ID=arch'),
            (self.new/'usr/local/lib/winteros/preselect-session', '#!/bin/sh\nexit 0'),
        ]:
            with self.subTest(path=path):
                data = path.read_bytes()
                path.write_text(alternate)
                with self.assertRaises(ValueError):
                    self.settings()
                path.write_bytes(data)
        for marker in ('state.json','state.tmp','efi-path','previous/old-file'):
            (self.area/marker).touch()
            with self.assertRaises(ValueError):
                self.settings()
            (self.area/marker).unlink()

    def test_rejects_directory_or_marker_symlinks(self):
        for path in (self.previous, self.new, self.new/'var', self.area/'building'):
            real = path.with_name('hidden')
            path.rename(real)
            path.symlink_to(real)
            with self.assertRaises(ValueError):
                self.settings()
            path.unlink()
            real.rename(path)

    def simulate(self, confirm, available_esp=ESP):
        self.start(patch.object(setup, 'devices', return_value=[ROOT, available_esp]))
        self.start(patch.object(setup, 'available', side_effect=lambda d,k: d['path']==(ROOT if k=='root' else ESP)['path']))
        self.start(patch.object(setup, 'choose', return_value=ROOT))
        medium=self.directory/'iso'
        self.start(patch.object(setup, 'install_medium', return_value=medium))
        self.start(patch.object(setup, 'validate_rows'))
        self.start(patch('builtins.input', return_value=confirm))
        self.work=self.directory/'temporary'
        self.work.mkdir()
        self.start(patch.object(setup.tempfile,'TemporaryDirectory',
                                return_value=contextlib.nullcontext(str(self.work))))
        self.mounts=[]
        def mount(dev, dest, *opts):
            self.mounts.append((dev, str(dest), opts))
            return contextlib.nullcontext(self.old)
        self.start(patch.object(setup, 'mount', side_effect=mount))
        self.stager=self.start(patch.object(setup, 'stage_root', return_value=self.work/'loader.efi'))
        self.finish=self.start(patch.object(setup, 'finish'))
        self.start(patch.object(setup, 'previous_attempt', side_effect=AssertionError('attempted to discard staged data')))

    def test_retry_uses_only_tail_of_provision_and_persists_password(self):
        self.simulate(ROOT['partuuid'], dict(ESP, uuid=ESP['uuid'].lower()))
        original=(self.new/'etc/shadow').read_bytes()
        setup.resume(payload)
        self.assertEqual([x[-1] for x in self.mounts], [('-t','ext4','-o','ro,noload,nosuid,nodev,noexec'),('-t','ext4')])
        self.stager.assert_called_once_with(self.work,self.area,self.directory/'iso',ROOT,dict(ESP, uuid=ESP['uuid'].lower()),'gnome',
                                           'winteruser',payload,resume=True)
        self.finish.assert_called_once_with(self.work,self.old,ROOT,dict(ESP, uuid=ESP['uuid'].lower()),self.work/'loader.efi')
        self.assertEqual((self.new/'etc/shadow').read_bytes(),original)

    def test_resume_uses_fresh_bootstrap_and_bundled_provision_script(self):
        for name in ('upper', 'work', 'stage'):
            (self.area/name).mkdir()
        (self.area/'stage/provision.sh').write_text('previous broken script')
        workspace = self.directory/'work'
        workspace.mkdir()

        @contextlib.contextmanager
        def fake_mount(src, dst, *opts, **kwargs):
            dst.mkdir(parents=True, exist_ok=True)
            yield dst

        with patch.object(setup, 'mount', side_effect=fake_mount), \
                patch.object(setup, 'run') as command, patch.object(setup, 'deploy') as deploy:
            loader = setup.stage_root(workspace, self.area, self.directory/'iso', ROOT, ESP,
                                      'full', 'winteruser', payload, resume=True)
        args = command.call_args.args
        self.assertEqual(args[-5:], ('full','winteruser',ROOT['uuid'],ESP['uuid'],'--resume-services'))
        self.assertIn(workspace/'bootstrap', args)
        self.assertEqual((workspace/'stage/provision.sh').read_bytes(),payload('provision.sh'))
        self.assertEqual(loader, workspace/'stage/loader.efi')
        self.assertEqual((self.area/'stage/provision.sh').read_text(),'previous broken script')
        deploy.assert_not_called()

    def test_finished_resume_keeps_old_files_and_other_efi_entries(self):
        loader = self.directory/'new-loader'
        loader.write_bytes(b'test-loader')
        old_efi = self.directory/'esp'
        (old_efi/'EFI/oldos').mkdir(parents=True)
        (old_efi/'EFI/oldos/boot.efi').write_bytes(b'old-loader')
        with patch.object(setup,'run'), patch.object(setup,'mounted_by_host',return_value=False), \
                patch.object(setup,'mount',return_value=contextlib.nullcontext(old_efi)), \
                patch.object(setup,'boot_registration') as register:
            setup.finish(self.directory,self.old,ROOT,ESP,loader)
        self.assertEqual((self.previous/'nyarch-file').read_text(),'kept')
        self.assertEqual((old_efi/'EFI/oldos/boot.efi').read_bytes(),b'old-loader')
        new_path=Path((self.area/'efi-path').read_text().strip())
        self.assertEqual((old_efi/new_path).read_bytes(),b'test-loader')
        self.assertTrue((self.old/'etc/winteros-release').is_file())
        register.assert_called_once_with(ROOT,ESP,new_path)

    def test_confirmation_required_before_write(self):
        self.simulate('incorrect')
        with self.assertRaises(ValueError):
            setup.resume(payload)
        self.assertEqual(len(self.mounts),1)
        self.stager.assert_not_called()
        self.finish.assert_not_called()

    def test_unrelated_efi_refused(self):
        self.simulate(ROOT['partuuid'], dict(ESP, pkname='/dev/other'))
        with self.assertRaises(ValueError):
            setup.resume(payload)
        self.assertEqual(len(self.mounts),1)
        self.stager.assert_not_called()

    def test_staging_failure_never_commits(self):
        self.simulate(ROOT['partuuid'])
        self.stager.side_effect=OSError('mock initramfs failure')
        with self.assertRaises(OSError):
            setup.resume(payload)
        self.finish.assert_not_called()
        self.assertEqual((self.old/'nyarch-file').read_text(),'kept')
        self.assertFalse(any(self.previous.iterdir()))


if __name__ == '__main__':
    unittest.main()
