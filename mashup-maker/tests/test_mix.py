"""Usage: python test_mix.py /path/to/render-test"""
import array
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import unittest
import wave

RENDER = str(Path(sys.argv.pop(1)).resolve())
RATE = 44100


def write(path, signal, rate=RATE, channels=2):
    with wave.open(str(path), "wb") as wav:
        wav.setparams((channels, 2, rate, 0, "NONE", "not compressed"))
        wav.writeframes(array.array("h", signal).tobytes())


def read(path):
    with wave.open(str(path), "rb") as wav:
        assert (wav.getnchannels(), wav.getframerate(), wav.getsampwidth()) == (2, RATE, 2)
        pcm = array.array("h")
        pcm.frombytes(wav.readframes(wav.getnframes()))
        return pcm


class MixTests(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.dir = Path(tmp.name)
        self.a, self.b, self.out = [self.dir / name for name in ("a.wav", "b.wav", "out.wav")]
        write(self.a, [4000, -2000] * (RATE // 2))
        write(self.b, [8000, 4000] * (RATE // 4) + [2000, 4000] * (RATE // 4))

    def mix(self, offset=0, gains=(.5, .5), start=0, length=0):
        subprocess.run([RENDER, self.a, self.b, self.out, *map(str, (*gains, offset, start, length))], check=True)
        return read(self.out)

    def test_delay_and_gain(self):
        old_a = self.a.read_bytes()
        song = self.mix(offset=250, gains=(.5, .25))
        self.assertEqual(len(song), 2 * round(RATE * .75))
        for frame, expected in [(100, [2000,-1000]), (12000,[4000,0]), (23000,[500,1000])]:
            for value, actual in zip(expected, song[2*frame:2*frame+2]):
                self.assertAlmostEqual(value, actual, delta=2)
        self.assertEqual(old_a, self.a.read_bytes())

    def test_advance_preview_and_gaps(self):
        entire = self.mix(offset=-250, gains=(0, 1))
        self.assertAlmostEqual(entire[200], 2000, delta=2)
        self.assertEqual(entire[-100:],array.array('h',[0])*100)
        preview = self.mix(offset=-250, gains=(0,1), start=100, length=120)
        self.assertEqual(preview, entire[2*4410:2*(4410+5292)])
        delayed = self.mix(offset=1000)
        self.assertEqual(delayed[2*30000], 0)
        self.assertNotEqual(delayed[2*48000], 0)
        silent = self.mix(offset=-1000, gains=(0, 1))
        self.assertFalse(any(silent))

    def test_second_song_at_twenty_seconds_of_level(self):
        # Subsuming Vortex seeks 106.5 s into the exported file on entry.
        # A low sample rate keeps the fixture small; the export is 44.1 kHz.
        write(self.a, [4000] * (8000 * 132), rate=8000, channels=1)
        write(self.b, [8000] * (8000 * 8), rate=8000, channels=1)
        def render_from(level_time, length):
            subprocess.run([RENDER, self.a, self.b, self.out, ".5", ".5", "20000",
                            str(level_time), str(length), "106500"], check=True)
        def sample(song, seconds):
            return song[2 * round(seconds * RATE)]
        render_from(0, 0)
        full = read(self.out)
        self.assertAlmostEqual(sample(full, 20.2), sample(full, 126.49), delta=3)
        self.assertGreater(sample(full, 126.51), 2 * sample(full, 126.49))
        render_from(18000, 12000)
        preview = read(self.out)
        for seconds in (.3, 1.99, 2.01, 3, 6):
            self.assertAlmostEqual(sample(preview, seconds), sample(full, 124.5 + seconds), delta=3)

    def test_preview_before_song_time_zero(self):
        subprocess.run([RENDER, self.a, self.b, self.out, "0", "1", "0", "0", "500", "-250"], check=True)
        preview = read(self.out)
        self.assertFalse(any(preview[:2 * (RATE // 4)]))
        self.assertAlmostEqual(preview[2 * (RATE // 4 + 5)], 2000, delta=2)

    def test_auto_match_and_pitch_preserve_time(self):
        import math
        def tone(path, hz, amplitude):
            write(path, [round(amplitude * math.sin(2*math.pi*hz*i/RATE))
                         for i in range(2*RATE)], channels=1)
        tone(self.a, 440, 6000)
        tone(self.b, 440 * 2 ** (3/12), 12000)
        gains = subprocess.check_output([RENDER, "match", self.a, self.b],text=True).split()
        self.assertAlmostEqual(float(gains[0]), 2/3, delta=.02)
        self.assertAlmostEqual(float(gains[1]), 1/3, delta=.02)
        self.assertEqual(gains[2:], ["-3","1"])
        def pitched(start, length):
            subprocess.run([RENDER,self.a,self.b,self.out,"0","1","250",str(start),str(length),"0","-3"],check=True)
            return read(self.out)
        full = pitched(0,0)
        self.assertEqual(len(full), 2 * round(2.25*RATE))
        self.assertFalse(any(full[:2*round(.25*RATE)]))
        for mono in (full[2*RATE:4*RATE:2], pitched(750,1000)[::2]):
            crossings=sum(x<0<=y for x,y in zip(mono,mono[1:]))
            self.assertAlmostEqual(crossings,440,delta=2)
        write(self.b,[0]*RATE,channels=1)
        self.assertNotEqual(subprocess.run([RENDER,"match",self.a,self.b]).returncode,0)

    def test_formats_rates_and_failure(self):
        mono = self.dir / "mono.wav"
        write(mono, [1000]*11025, rate=22050, channels=1)
        self.b = mono
        track = self.mix(gains=(0,1))
        self.assertAlmostEqual(track[5000],track[5001],delta=1)
        self.assertGreater(track[5000], 100)
        if shutil.which("ffmpeg"):
            for ext in ("mp3","flac","ogg"):
                self.b = mono.with_suffix("."+ext)
                subprocess.run(["ffmpeg","-loglevel","error","-i",mono,self.b],check=True)
                converted=self.mix(gains=(0,1))
                self.assertGreater(max(converted),100)
        self.out.unlink()
        bad=subprocess.run([RENDER,self.a,self.dir/"unknown",self.out,"1","1","0","0","0"],capture_output=True)
        self.assertNotEqual(bad.returncode,0)
        self.assertFalse(self.out.exists())


if __name__=="__main__":
    unittest.main()
