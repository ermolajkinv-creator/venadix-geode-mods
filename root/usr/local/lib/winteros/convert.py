"""Local media conversion using the WinterOS FFmpeg and Pillow packages."""
from pathlib import Path
import os
import re
import subprocess
import tempfile
from PIL import Image, ImageOps

FORMATS = {
    "pdf": ("Собрать фотографии в PDF", ".pdf"),
    "video": ("Уменьшить видео для отправки", ".mp4"),
    "audio": ("Извлечь звук из видео в MP3", ".mp3"),
    "clean": ("Сохранить фото без метаданных", ".jpg"),
}

def pixels(source, max_side=None):
    with Image.open(source) as image:
        if max_side:
            image.draft("RGB",(max_side,max_side))
        rotated=ImageOps.exif_transpose(image)
        if max_side: rotated.thumbnail((max_side,max_side),Image.Resampling.LANCZOS)
        rgba=rotated.convert("RGBA")
        # A new canvas also removes EXIF, XMP, GPS and other inherited metadata.
        result=Image.new("RGB",rgba.size,"white")
        result.paste(rgba,mask=rgba.getchannel("A"))
        return result

def convert(kind, files, dest):
    if not files: raise ValueError("Выберите исходные файлы.")
    ext=FORMATS[kind][1]
    if dest.suffix.lower()!=ext: raise ValueError(f"Имя результата должно заканчиваться на {ext}.")
    if any(f.resolve()==dest.resolve() or (dest.exists() and os.path.samefile(f,dest)) for f in files):
        raise ValueError("Выберите для результата другой файл.")
    with tempfile.NamedTemporaryFile(dir=dest.parent,suffix=ext,delete=False) as out: tmp=Path(out.name)
    try:
        if kind=="pdf":
            def order(file):
                return [int(part) if part.isdigit() else part for part in re.split(r"(\d+)",str(file).casefold())]
            for i,file in enumerate(sorted(files,key=order)):
                with pixels(file,2400) as page:
                    page.save(tmp,format="PDF",append=i>0,resolution=180,title=dest.stem)
        elif kind=="clean":
            with pixels(files[0]) as picture: picture.save(tmp,format="JPEG",quality=95)
        else:
            args=["ffmpeg","-nostdin","-hide_banner","-loglevel","error","-y","-i",str(files[0].resolve())]
            if kind=="video":
                args+=["-map","0:v:0","-map","0:a:0?","-vf","scale=w='min(iw,1280)':h='min(ih,1280)':force_original_aspect_ratio=decrease:force_divisible_by=2",
                       "-c:v","libx264","-preset","fast","-crf","26","-pix_fmt","yuv420p","-c:a","aac","-b:a","96k","-movflags","+faststart"]
            else: args+=["-map","0:a:0","-vn","-c:a","libmp3lame","-q:a","3"]
            p=subprocess.run([*args,"-map_metadata","-1",str(tmp)],stdin=subprocess.DEVNULL,stderr=subprocess.PIPE,text=True,errors="replace")
            if p.returncode: raise ValueError(p.stderr.strip()[-1800:] or "Ошибка FFmpeg.")
        os.replace(tmp,dest)
    finally:
        tmp.unlink(missing_ok=True)
    return f"Готово: {dest}\nРазмер: {dest.stat().st_size/2**20:.2f} МиБ"
