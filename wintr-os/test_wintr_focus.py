"""Timer tests use a fake clock and do not load GTK or change session state."""
import unittest
from unittest.mock import Mock

from wintr_focus import Timer, IdleLock, display


class TimeTests(unittest.TestCase):
    def setUp(self):
        self.now = 700
        self.timer = Timer(lambda: self.now)

    def test_delay_and_completion(self):
        t = self.timer
        t.start()
        self.now += 750
        self.assertFalse(t.update())
        self.assertEqual(t.progress, 0.5)
        self.now += 1000
        self.assertTrue(t.update())
        self.assertEqual((t.left,t.state,t.progress), (0,'done',1))
        self.assertFalse(t.update())
        self.assertFalse(t.pause())

    def test_pause_resume_repeat(self):
        t = self.timer
        t.configure('rest', 1)
        t.start()
        self.now += 17.45
        self.assertFalse(t.pause())
        self.now += 5000
        self.assertFalse(t.update())
        self.assertAlmostEqual(t.left,42.55)
        t.start()
        self.now += 43
        self.assertTrue(t.pause())
        self.assertFalse(t.update())
        t.start()
        self.assertEqual(t.left,60)
        self.assertEqual(t.state,'running')

    def test_no_accidental_restart(self):
        t = self.timer
        t.start()
        self.now += 10
        t.start()
        t.update()
        self.assertEqual(t.left,1490)
        with self.assertRaises(RuntimeError):
            t.configure('work', 1)
        t.pause()
        with self.assertRaises(RuntimeError):
            t.configure('rest', 15)
        t.reset()
        self.now += 8000
        self.assertFalse(t.update())
        self.assertEqual(t.left,1500)

    def test_custom_values_per_mode(self):
        t = self.timer
        t.configure('work', 47)
        t.configure('rest')
        self.assertEqual(t.duration,300)
        t.configure('rest', 8)
        t.configure('work')
        self.assertEqual(t.duration,2820)
        t.configure('rest')
        self.assertEqual(t.duration,480)
        for value in (0,-1,181,False,4.2):
            with self.assertRaises(ValueError):
                t.configure('work', value)
        with self.assertRaises(ValueError):
            t.configure('other')

    def test_time_text(self):
        self.assertEqual(display(60.01),'01:01')
        self.assertEqual(display(0.01),'00:01')
        self.assertEqual(display(-1),'00:00')
        self.assertEqual(display(3600),'1:00:00')
        self.assertEqual(display(180*60),'3:00:00')


class IdleGuardTests(unittest.TestCase):
    def test_only_opt_in_while_running(self):
        acquire = Mock(return_value=6)
        release = Mock()
        lock = IdleLock(acquire, release)
        lock.sync(False,True)
        lock.sync(True,False)
        acquire.assert_not_called()
        for _ in range(3):
            self.assertTrue(lock.sync(True,True))
        acquire.assert_called_once_with()
        lock.sync(True,False)
        lock.sync(False,False)
        release.assert_called_once_with(6)
        self.assertFalse(lock.cookie)

    def test_denied_request(self):
        release=Mock()
        lock=IdleLock(lambda: 0, release)
        self.assertFalse(lock.sync(True,True))
        lock.sync(False,False)
        release.assert_not_called()


if __name__ == '__main__':
    unittest.main()
