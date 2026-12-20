"""Profile transactions and rule syntax, using temporary files and a simulated mouse."""
import ast
from copy import deepcopy
import os
from pathlib import Path
import shutil
import stat
import subprocess
import tempfile
import unittest
from unittest.mock import patch

import wintr_mouse_access as access
import wintr_mouse_profiles as profiles


class Mouse:
    def __init__(self):
        self.settings = dict(state='ok',message='',dpi=1200,choices=[400,800,1200,1600,4000],
                             mapped=dict(back='forward',forward='back',middle='middle',dpi='dpi'),
                             buttons={'back':['back','forward'],'forward':['forward','back'],
                                      'middle':['middle','dpi'],'dpi':['middle','dpi']})
        self.calls = []
        self.failure = False

    def probe(self):
        return deepcopy(self.settings)

    def apply(self,dpi,buttons):
        self.calls.append((dpi,buttons.copy()))
        if self.failure:
            return dict(state='error',message='No acknowledgement')
        self.settings['dpi'] = dpi
        self.settings['mapped'].update(buttons)
        return self.probe()


class Profiles(unittest.TestCase):
    def setUp(self):
        self.root = Path(self.enterContext(tempfile.TemporaryDirectory()))
        self.enterContext(patch.multiple(profiles,HERE=self.root,CONFIG=self.root,
            STATE=self.root/'wintr/mouse.json',PLUGIN=self.root/'libinput/plugins/test.lua',
            AUTOSTART=self.root/'autostart/test.desktop'))
        (self.root/'wintr_mouse.lua').write_bytes(b'-- test template\n')
        self.hw = Mouse()
        self.original = self.hw.probe()
        self.files = (profiles.PLUGIN,profiles.AUTOSTART,profiles.STATE)

    def snapshot(self):
        return [profiles.read(f) for f in self.files]

    def test_original_and_work_are_independent(self):
        cfg = profiles.initial(self.hw.probe(),True)
        saved = dict(dpi=1200,buttons=self.original['mapped'])
        self.assertEqual(cfg['original'],saved)
        self.assertEqual(cfg['profiles']['work'],saved)
        self.assertTrue(cfg['bolt'])
        cfg['profiles']['work']['buttons']['back']='middle'
        self.assertEqual(cfg['original'],saved)
        self.assertEqual(cfg['profiles']['game']['buttons'],profiles.IDENTITY)
        self.assertEqual(profiles.initial(dict(state='offline'),True),profiles.defaults())

    def test_partial_original_configuration(self):
        self.hw.settings['mapped'] = {'back':'forward'}
        initial = profiles.initial(self.hw.probe(),False)
        self.assertEqual(initial['original']['buttons'],dict(profiles.IDENTITY,back='forward'))
        self.assertIsNone(profiles.initial(dict(state='ok',dpi=None),False)['original'])

    def test_work_game_roundtrip_and_autostart(self):
        cfg = profiles.initial(self.hw.probe(),True)
        cfg['restore'] = True
        result,changed = profiles.apply(cfg,self.hw)
        self.assertTrue(changed)
        self.assertEqual(result['dpi'],1200)
        self.assertIn(b'local bolt = true',profiles.PLUGIN.read_bytes())
        self.assertIn(b' --restore',profiles.AUTOSTART.read_bytes())
        for p in self.files:
            self.assertEqual(stat.S_IMODE(p.stat().st_mode),0o600)
        prior = profiles.load()
        cfg.update(active='game',restore=False)
        _,changed = profiles.apply(cfg,self.hw,expected=prior)
        self.assertFalse(changed)
        self.assertEqual(self.hw.calls[-1],(800,profiles.IDENTITY))
        self.assertFalse(profiles.AUTOSTART.exists())
        self.assertEqual(profiles.load()['active'],'game')
        prior = profiles.load()
        cfg['active']='work'
        profiles.apply(cfg,self.hw,expected=prior)
        self.assertEqual(self.hw.calls[-1],(1200,self.original['mapped']))
        self.assertEqual(profiles.load()['original'],cfg['original'])

    def test_capture_before_first_write_and_login_no_persistence(self):
        cfg = profiles.defaults()
        cfg.update(active='game',restore=True)
        profiles.apply(cfg,self.hw)
        saved = profiles.load()
        self.assertEqual(saved['original'],dict(dpi=1200,buttons=self.original['mapped']))
        self.assertIsNone(cfg['original'])
        old = self.snapshot()
        self.hw.settings['dpi']=1600
        result, changed = profiles.apply(saved,self.hw,expected=saved,login=True)
        self.assertEqual(result['dpi'],800)
        self.assertFalse(changed)
        self.assertEqual(self.snapshot(),old)

    def test_dpi_limits_and_hardware_choices(self):
        for dpi in (True,399,4001,'800',800.0,1555):
            cfg = profiles.defaults()
            cfg['profiles']['work']['dpi']=dpi
            with self.subTest(dpi=dpi), self.assertRaises(ValueError):
                profiles.apply(cfg,self.hw)
        self.assertFalse(self.hw.calls)
        self.assertEqual(self.snapshot(),[None]*3)
        for dpi in (400,4000):
            self.assertEqual(profiles.validate_profile(dict(dpi=dpi,buttons=profiles.IDENTITY))['dpi'],dpi)

    def test_unsupported_buttons_and_lua_input(self):
        for name,action in (('back','dpi'),('middle','back'),('dpi','forward'),
                            ('forward',"back'\nerror('bad')"),('missing','back')):
            cfg = profiles.defaults()
            cfg['profiles']['work']['buttons'][name]=action
            with self.subTest(name=name,action=action),self.assertRaises(ValueError):
                profiles.apply(cfg,self.hw)
        self.assertEqual(self.hw.calls,[])
        self.assertEqual(self.snapshot(),[None]*3)

    def test_software_middle_click_and_hardware_targets(self):
        cfg = profiles.defaults()
        cfg.update(active='custom',smooth=False)
        cfg['profiles']['custom']['buttons'].update(back='middle',forward='back',middle='dpi')
        profiles.apply(cfg,self.hw)
        self.assertEqual(self.hw.calls[-1],(1600,dict(profiles.IDENTITY,middle='dpi')))
        lua = profiles.PLUGIN.read_text()
        self.assertIn("local back = 'middle'",lua)
        self.assertIn("local forward = 'back'",lua)
        self.assertIn('local smooth = false',lua)
        self.assertEqual(profiles.hardware_buttons(profiles.preset('work'),{}),{})

    def test_hardware_errors_do_not_commit(self):
        cfg=profiles.defaults()
        self.hw.settings.update(state='offline',message='Offline')
        with self.assertRaisesRegex(ValueError,'Offline'):
            profiles.apply(cfg,self.hw)
        self.assertFalse(self.hw.calls)
        self.hw.settings['state']='ok'
        self.hw.failure=True
        with self.assertRaisesRegex(ValueError,'No acknowledgement'):
            profiles.apply(cfg,self.hw)
        self.assertEqual(self.snapshot(),[None]*3)

    def test_existing_foreign_files(self):
        for path in self.files:
            with self.subTest(path=path.name):
                path.parent.mkdir(parents=True,exist_ok=True)
                path.write_bytes(b'local changes')
                with self.assertRaises(ValueError):
                    profiles.apply(profiles.defaults(),self.hw)
                self.assertEqual(path.read_bytes(),b'local changes')
                path.unlink()
        self.assertFalse(self.hw.calls)

    def test_stale_settings_and_concurrent_lock(self):
        cfg=profiles.defaults()
        profiles.apply(cfg,self.hw)
        stale=profiles.load()
        newer=deepcopy(stale)
        newer['active']='game'
        profiles.apply(newer,self.hw,expected=stale)
        with self.assertRaises(ValueError):
            profiles.apply(stale,self.hw,expected=stale)
        with profiles.locked(), self.assertRaises(BlockingIOError):
            profiles.apply(newer,self.hw,expected=newer)
        self.assertEqual(len(self.hw.calls),2)
        self.assertEqual(profiles.load(),newer)

    def test_detach_preserves_edits_and_saved_profiles(self):
        cfg=profiles.defaults()
        cfg['restore']=True
        profiles.apply(cfg,self.hw)
        state=profiles.STATE.read_bytes()
        original=profiles.PLUGIN.read_bytes()
        profiles.PLUGIN.write_bytes(b'edited')
        with self.assertRaises(ValueError):
            profiles.prepare(profiles.load())
        profiles.detach()
        self.assertEqual(profiles.PLUGIN.read_bytes(),b'edited')
        self.assertFalse(profiles.AUTOSTART.exists())
        profiles.PLUGIN.write_bytes(original)
        profiles.detach()
        profiles.detach()
        self.assertFalse(profiles.PLUGIN.exists())
        self.assertEqual(profiles.STATE.read_bytes(),state)

    def test_symlink_and_oversized_state(self):
        profiles.STATE.parent.mkdir()
        target=self.root/'other-user-file'
        target.write_bytes(b'{}')
        profiles.STATE.symlink_to(target)
        with self.assertRaises(ValueError):
            profiles.apply(profiles.defaults(),self.hw)
        self.assertEqual(target.read_bytes(),b'{}')
        profiles.STATE.unlink()
        profiles.STATE.write_bytes(bytes(131073))
        with self.assertRaises(ValueError):
            profiles.load()
        self.assertFalse(self.hw.calls)

    def test_rollback_restores_hardware_plugin_autostart_and_state(self):
        cfg=profiles.initial(self.hw.probe(),True)
        cfg['restore']=True
        profiles.apply(cfg,self.hw)
        old=self.snapshot()
        previous=profiles.load()
        cfg.update(active='game',restore=False,smooth=False)
        write=profiles._write
        def fail_final(path,payload,before):
            if path==profiles.STATE:
                raise OSError('disk full')
            write(path,payload,before)
        with patch.object(profiles,'_write',side_effect=fail_final),self.assertRaisesRegex(OSError,'disk full'):
            profiles.apply(cfg,self.hw,expected=previous)
        self.assertEqual(self.snapshot(),old)
        self.assertEqual(self.hw.probe(),self.original)
        self.assertEqual(self.hw.calls[-2:],[(800,profiles.IDENTITY),(1200,self.original['mapped'])])


class Permissions(unittest.TestCase):
    def test_only_generate_commands(self):
        # Inspect the command arguments and parse the embedded text without executing it.
        with patch.object(access.subprocess,'run',side_effect=AssertionError('unexpected command')):
            for revoke in (True,False):
                argv=access.command(revoke)
                self.assertNotIn('--shell',argv)
                self.assertIn('--property=ProtectHome=yes',argv)
                self.assertIn('--property=NoNewPrivileges=yes',argv)
                self.assertEqual(argv[-4:-1],['/usr/bin/python3','-I','-c'])
                code=ast.parse(argv[-1])
                constants={x.targets[0].id:ast.literal_eval(x.value) for x in code.body[:3]}
                self.assertEqual(constants['action'],'revoke' if revoke else 'grant')
                self.assertEqual(constants['content'],access.TEXT.encode())
                self.assertEqual(constants['path'],str(access.RULE))

    @unittest.skipUnless(shutil.which('udevadm'),'requires udevadm verify')
    def test_verify_temporary_rule(self):
        self.assertIn('SUBSYSTEM!="hidraw"',access.TEXT)
        self.assertIn('0005:046D:B02C.',access.TEXT)
        self.assertIn('0003:046D:C548.',access.TEXT)
        self.assertIn('"02"',access.TEXT)
        self.assertIn('TAG+="uaccess"',access.TEXT)
        self.assertNotIn('MODE=',access.TEXT)
        with tempfile.TemporaryDirectory() as td:
            path=Path(td)/'etc/udev/rules.d'/access.RULE.name
            path.parent.mkdir(parents=True)
            path.write_text(access.TEXT)
            p=subprocess.run(['/usr/bin/udevadm','verify','--resolve-names=never','--root',td,
                              '/etc/udev/rules.d/'+path.name],timeout=10,capture_output=True,text=True,
                              env=dict(os.environ,LC_ALL='C'))
            self.assertEqual(p.returncode,0,p.stderr or p.stdout)


if __name__ == '__main__':
    unittest.main()
