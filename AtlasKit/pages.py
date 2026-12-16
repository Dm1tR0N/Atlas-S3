from pathlib import Path
import sys
import array
import tempfile
import pymupdf
from PIL import Image, ImageOps

def pages(path):
    if path.suffix.lower() == ".pdf":
        with pymupdf.open(path) as doc:
            for page in doc:
                k = min(480/page.rect.width, 300/page.rect.height)
                pic = page.get_pixmap(matrix=pymupdf.Matrix(k,k), colorspace=pymupdf.csRGB, alpha=False)
                yield Image.frombytes("RGB", (pic.width,pic.height), pic.samples)
    else:
        with Image.open(path) as img:
            yield ImageOps.exif_transpose(img).convert("RGB")

def convert(path):
    target = Path(str(path)+".atp")
    if target.exists():
        raise FileExistsError(target)
    with tempfile.NamedTemporaryFile(dir=path.parent,delete=False) as out:
        temp = Path(out.name)
        try:
            out.write(b"ATP1")
            for img in pages(path):
                page = ImageOps.pad(img,(480,300),color="white")
                buf = array.array("H", (((r>>3)<<11)|((g>>2)<<5)|(b>>3) for r,g,b in page.getdata()))
                if sys.byteorder == "big":
                    buf.byteswap()
                out.write(buf.tobytes())
            if out.tell()==4:
                raise ValueError("Empty file")
            out.close()
            temp.rename(target)
            print(target)
        finally:
            out.close()
            temp.unlink(missing_ok=True)

if __name__=="__main__":
    for item in sys.argv[1:]:
        convert(Path(item))
