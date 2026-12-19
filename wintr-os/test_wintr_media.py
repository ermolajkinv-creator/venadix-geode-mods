"""Synthetic Wintr media tests. No network, permanent files or user media."""
from pathlib import Path
import shutil
import subprocess
import tempfile
import threading
import unittest
from unittest.mock import patch
import wave

from PIL import Image, PdfParser

import wintr_media as m


class Media(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        self.stop = threading.Event()
        self.saved = []

    def photo(self, name='test.png', width=100):
        p = self.root / name
        with Image.new('RGBA',(width, 50),(128,32,12,120)) as picture:
            picture.save(p, 'PNG')
        return p

    def go(self, mode, *files, progress=lambda *_: None):
        m.convert(mode,files,self.stop,progress,self.saved)
        return self.saved

    def test_names_and_existing_outputs(self):
        p = self.photo('-x $(printf test);%.png')
        data = p.read_bytes()
        occupied = p.with_suffix('.webp')
        occupied.write_bytes(b'old')
        dest, = self.go('--webp',p)
        self.assertEqual(dest.name,p.stem+' (2).webp')
        self.assertEqual(occupied.read_bytes(),b'old')
        self.assertEqual(p.read_bytes(),data)
        with Image.open(dest) as result:
            self.assertEqual(result.format,'WEBP')
            self.assertEqual(result.mode,'RGBA')

    def test_pdf_order(self):
        files = [self.photo(name,width) for name,width in [('z.png',100),('a.png',50),('b.png',150)]]
        pdf, = self.go('--pdf',*files)
        self.assertEqual(pdf,files[0].with_suffix('.pdf'))
        with PdfParser.PdfParser(buf=pdf.read_bytes()) as doc:
            widths = [doc.read_indirect(ref)[b'MediaBox'][2] for ref in doc.pages]
        self.assertEqual(widths, [40,20,60])

    def test_cancel_no_partial_document(self):
        inputs = [self.photo('a.png'),self.photo('b.png')]
        with self.assertRaises(m.Cancelled):
            self.go('--pdf', *inputs, progress=lambda i,*_: self.stop.set() if i else None)
        self.assertCountEqual(self.root.iterdir(),inputs)
        self.assertFalse(self.saved)

    def test_rejects_bad_image_and_symlink(self):
        p = self.photo()
        bad = self.root/'bad.jpg'
        bad.write_bytes(b'not an image')
        link = self.root/'link.png'
        link.symlink_to(p)
        for arg in (bad,link,self.root):
            with self.assertRaises(ValueError):
                self.go('--pdf', p, arg)
        self.assertCountEqual(self.root.iterdir(),[p,bad,link])

    def test_size_limits(self):
        p = self.photo()
        with patch.object(m,'MAX_PIXELS',1), self.assertRaises(ValueError):
            self.go('--webp',p)
        with self.assertRaises(ValueError):
            self.go('--pdf',*[p]*65)
        with p.open('r+b') as stream:
            stream.truncate(97*m.MIB)
        with self.assertRaises(ValueError):
            self.go('--webp',p)
        self.assertCountEqual(self.root.iterdir(),[p])

    def test_mp3_local_descriptors_only(self):
        cmd = m.mp3_command(23)
        self.assertEqual(cmd[cmd.index('-i')+1], 'fd:')
        self.assertEqual(cmd[cmd.index('-protocol_whitelist')+1], 'fd')
        formats = set(cmd[cmd.index('-format_whitelist')+1].split(','))
        self.assertFalse(formats.intersection(('hls','concat','dash','sdp','image2','webm_dash_manifest')))
        self.assertEqual(cmd[-1], 'pipe:1')

    @unittest.skipUnless(shutil.which('ffmpeg'), 'ffmpeg required')
    def test_playlist_masquerading_as_audio(self):
        inp = self.root/'music.mp4'
        inp.write_text('#EXTM3U\n#EXT-X-TARGETDURATION:5\n#EXTINF:5,\nhttps://invalid.invalid/x.ts\n')
        with self.assertRaises(ValueError):
            self.go('--mp3',inp)
        self.assertCountEqual(self.root.iterdir(),[inp])

    @unittest.skipUnless(shutil.which('ffmpeg'), 'ffmpeg required')
    def test_real_wave_and_video(self):
        wav = self.root/'audio.wav'
        with wave.open(str(wav),'wb') as stream:
            stream.setparams((1,2,16000,0,'NONE',''))
            stream.writeframes(bytes(32000))
        video = self.root/'-video.mp4'
        subprocess.run(['/usr/bin/ffmpeg','-nostdin','-v','error','-f','lavfi','-i',
                        'color=size=32x32:duration=1','-i',str(wav),'-c:v','mpeg4',
                        '-c:a','aac',str(video)],check=True)
        for p in self.go('--mp3',wav,video):
            self.assertGreater(p.stat().st_size,128)
            self.assertTrue(p.read_bytes().startswith(b'ID3'))
        self.assertEqual(len(self.saved),2)


if __name__ == '__main__':
    unittest.main()
