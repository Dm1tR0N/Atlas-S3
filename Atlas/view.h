#pragma once
#include <esp_app_format.h>
#include <esp_heap_caps.h>
#include <esp_ota_ops.h>
#include <mbedtls/sha256.h>
#include <miniz.h>
String body, viewTitle, opened;
int scrollY = 0, pages = 0, page = 0, zoom = 1, panX = 0, panY = 0;
bool imageView = false;
uint16_t pixels[160 * 100];
String suffix(String s) {
  s.toLowerCase();
  return s.substring(s.lastIndexOf('.') + 1);
}
String leaf(String p) { return p.substring(p.lastIndexOf('/') + 1); }
uint32_t le(const uint8_t *p, int n = 4) {
  uint32_t v = 0;
  while (n)
    v = (v << 8) | p[--n];
  return v;
}
struct Buffer {
  uint8_t *p = nullptr;
  size_t len = 0;
  ~Buffer() { free(p); }
  bool alloc(size_t n) {
    free(p);
    p = nullptr;
    len = 0;
    if (!n || n > 1150000)
      return false;
    p = (uint8_t *)heap_caps_malloc(n + 1, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!p && n < 32769)
      p = (uint8_t *)malloc(n + 1);
    if (!p)
      return false;
    p[n] = 0;
    len = n;
    return true;
  }
  bool read(const String &path, size_t cap, bool truncate = false) {
    FILE *f = fopen(path.c_str(), "rb");
    if (!f)
      return false;
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    rewind(f);
    bool ok = n > 0 && (truncate || n <= cap) && alloc(min(size_t(n), cap)) &&
              fread(p, 1, len, f) == len;
    fclose(f);
    return ok;
  }
};
void appendText(const String &s) {
  if (body.length() + s.length() < 47000)
    body += s;
}
void xmlText(String s) {
  s.replace("&lt;", "<");
  s.replace("&gt;", ">");
  s.replace("&quot;", "\"");
  s.replace("&apos;", "'");
  s.replace("&amp;", "&");
  appendText(s);
}
String between(const char *a, const char *b) {
  String t;
  if (a && b && b > a)
    t.concat(a, min(int(b - a), 2048));
  return t;
}
struct Archive {
  FILE *f = nullptr;
  long directory = 0, end = 0;
  int count = 0;
  ~Archive() {
    if (f)
      fclose(f);
  }
  bool open(const String &path) {
    f = fopen(path.c_str(), "rb");
    if (!f)
      return false;
    fseek(f, 0, SEEK_END);
    end = ftell(f);
    uint8_t tail[256];
    int n = min(256L, end);
    if (n < 22 || fseek(f, end - n, SEEK_SET) || fread(tail, 1, n, f) != n)
      return false;
    for (int j = n - 22; j >= 0; j--)
      if (le(tail + j) == 0x06054b50) {
        directory = le(tail + j + 16);
        count = le(tail + j + 10, 2);
        return directory >= 0 && directory < end && count <= 1200;
      }
    return false;
  }
  bool get(String name, Buffer &out) {
    uint8_t h[46];
    if (fseek(f, directory, SEEK_SET))
      return false;
    for (int i = 0; i < count; i++) {
      if (fread(h, 1, 46, f) != 46 || le(h) != 0x02014b50)
        return false;
      int n = le(h + 28, 2), skip = le(h + 30, 2) + le(h + 32, 2);
      if (n != name.length() || n >= 100) {
        if (fseek(f, n + skip, SEEK_CUR))
          return false;
        continue;
      }
      char file[101] = {};
      if (fread(file, 1, n, f) != n)
        return false;
      if (name != file) {
        if (fseek(f, skip, SEEK_CUR))
          return false;
        continue;
      }
      size_t packed = le(h + 20), size = le(h + 24);
      int method = le(h + 10, 2);
      if ((h[8] & 1) || size > 520000 || packed > 520000 || !out.alloc(size) ||
          fseek(f, le(h + 42), SEEK_SET) || fread(h, 1, 30, f) != 30 ||
          le(h) != 0x04034b50)
        return false;
      if (fseek(f, le(h + 26, 2) + le(h + 28, 2), SEEK_CUR))
        return false;
      if (!method)
        return packed == size && fread(out.p, 1, size, f) == size;
      Buffer data;
      if (method != 8 || !data.alloc(packed) ||
          fread(data.p, 1, packed, f) != packed)
        return false;
      return tinfl_decompress_mem_to_mem(out.p, size, data.p, packed, 0) ==
             size;
    }
    return false;
  }
};
void office(const String &path, String ext) {
  Archive zip;
  if (!zip.open(path))
    return;
  Buffer b;
  if (ext == "xlsx") {
    String *shared = new (std::nothrow) String[512];
    if (!shared)
      return;
    int used = 0;
    if (zip.get("xl/sharedStrings.xml", b)) {
      const char *q = (char *)b.p;
      while (used < 512 && (q = strstr(q, "<si"))) {
        auto stop = strstr(q, "</si>");
        if (!stop)
          break;
        while ((q = strstr(q, "<t")) && q < stop) {
          auto a = strchr(q, '>');
          auto z = strstr(q, "</t>");
          if (!a || !z || z > stop)
            break;
          shared[used] += between(a + 1, z);
          q = z + 4;
        }
        used++;
        q = stop + 5;
      }
    }
    for (int j = 1; j <= 16 && body.length() < 44000; j++) {
      if (!zip.get("xl/worksheets/sheet" + String(j) + ".xml", b))
        break;
      appendText("\n[ ЛИСТ " + String(j) + " ]\n");
      const char *q = (char *)b.p;
      while ((q = strstr(q, "<c ")) && body.length() < 44000) {
        auto a = strchr(q, '>');
        if (!a)
          break;
        String tag = between(q, a);
        q = a + 1;
        if (a[-1] == '/')
          continue;
        auto stop = strstr(q, "</c>");
        if (!stop)
          break;
        String block = between(q, stop);
        q = stop + 4;
        int pos = block.indexOf("<v>");
        if (pos < 0)
          pos = block.indexOf("<t>");
        if (pos < 0)
          continue;
        String value = block.substring(pos + 3, block.indexOf('<', pos + 3));
        if (tag.indexOf("t=\"s\"") >= 0) {
          int k = value.toInt();
          value = k >= 0 && k < used ? shared[k] : "...";
        }
        int r = tag.indexOf(" r=\"");
        if (r >= 0)
          appendText(tag.substring(r + 4, tag.indexOf('"', r + 4)) + " ");
        xmlText(value);
        appendText("\n");
      }
    }
    delete[] shared;
    return;
  }
  bool doc = ext == "docx";
  for (int j = 1; j < 65 && body.length() < 44000; j++) {
    if (!zip.get(doc ? String("word/document.xml")
                     : "ppt/slides/slide" + String(j) + ".xml",
                 b))
      break;
    if (!doc)
      appendText("\n[ " + String(j) + " ]\n");
    const char *q = (char *)b.p;
    while ((q = strchr(q, '<')) && body.length() < 44000) {
      if (!strncmp(q, doc ? "<w:t" : "<a:t", 4) &&
          (q[4] == '>' || q[4] == ' ')) {
        auto a = strchr(q, '>');
        if (!a)
          break;
        auto z = strchr(a + 1, '<');
        if (!z)
          break;
        xmlText(between(a + 1, z));
        q = z;
      } else {
        if (!strncmp(q, doc ? "</w:p>" : "</a:p>", 6))
          appendText("\n");
        q++;
      }
    }
    if (doc)
      break;
  }
}
int iw, ih, sw, sh;
void fitImage(int w, int h) {
  iw = w;
  ih = h;
  float scale = min(160.f / w, 100.f / h);
  sw = max(1, int(scale * w));
  sh = max(1, int(scale * h));
  memset(pixels, 0, sizeof pixels);
}
void pixelAt(int x, int y, uint16_t c) {
  int a = (x * sw + iw - 1) / iw, b = (y * sh + ih - 1) / ih;
  int ax = ((x + 1) * sw + iw - 1) / iw, by = ((y + 1) * sh + ih - 1) / ih;
  for (int j = b; j < by && j < sh; j++)
    for (int i = a; i < ax && i < sw; i++)
      pixels[(j + (100 - sh) / 2) * 160 + i + (160 - sw) / 2] = c;
}
int jpegBlock(JPEGDRAW *d) {
  for (int y = 0; y < d->iHeight && y + d->y < ih; y++)
    for (int x = 0; x < d->iWidth && x + d->x < iw; x++)
      pixelAt(x + d->x, y + d->y, d->pPixels[y * d->iWidth + x]);
  return 1;
}
PNG *pngReader;
uint16_t pngRow[640];
int pngBlock(PNGDRAW *d) {
  pngReader->getLineAsRGB565(d, pngRow, PNG_RGB565_LITTLE_ENDIAN, 0);
  for (int x = 0; x < iw; x++)
    pixelAt(x, d->y, pngRow[x]);
  return 1;
}
bool imageFile(String path, String ext) {
  Buffer b;
  if (!b.read(path, 1100000))
    return false;
  bool ok = false;
  if (ext == "bmp" && b.len >= 54 && le(b.p, 2) == 0x4d42 &&
      le(b.p + 28, 2) == 24 && !le(b.p + 30)) {
    unsigned w = le(b.p + 18), h = le(b.p + 22), off = le(b.p + 10),
             stride = (w * 3 + 3) & ~3;
    if (!w || !h || w > 4096 || h > 4096 || off > b.len ||
        stride * h > b.len - off)
      return false;
    fitImage(w, h);
    for (int y = 0; y < ih; y++)
      for (int x = 0; x < iw; x++) {
        auto p = b.p + off + stride * (ih - 1 - y) + 3 * x;
        pixelAt(x, y, ((p[2] & 248) << 8) | ((p[1] & 252) << 3) | (p[0] >> 3));
      }
    return true;
  }
  if (ext == "png") {
    pngReader = new (std::nothrow) PNG;
    if (!pngReader)
      return false;
    if (pngReader->openRAM(b.p, b.len, pngBlock) == PNG_SUCCESS) {
      int w = pngReader->getWidth(), h = pngReader->getHeight();
      if (w > 0 && h > 0 && w <= 640 && h <= 2500) {
        fitImage(w, h);
        ok = pngReader->decode(nullptr, 0) == PNG_SUCCESS;
      }
      pngReader->close();
    }
    delete pngReader;
  } else if (ext == "jpg" || ext == "jpeg") {
    JPEGDEC *j = new (std::nothrow) JPEGDEC;
    if (!j)
      return false;
    if (j->openRAM(b.p, b.len, jpegBlock)) {
      int w = j->getWidth(), h = j->getHeight();
      if (w > 0 && h > 0 && w <= 4096 && h <= 4096) {
        fitImage(w, h);
        ok = j->decode(0, 0, 0);
      }
      j->close();
    }
    delete j;
  }
  return ok;
}
// Atlas pages: 480 x 300 RGB565 little-endian. Stream only the visible page.
bool pageRead() {
  FILE *f = fopen(opened.c_str(), "rb");
  if (!f)
    return false;
  fseek(f, 0, SEEK_END);
  long n = ftell(f);
  rewind(f);
  char magic[5] = {};
  pages = (n - 4) / 288000;
  if (n < 288004 || (n - 4) % 288000 || fread(magic, 1, 4, f) != 4 ||
      strcmp(magic, "ATP1")) {
    fclose(f);
    pages = 0;
    return false;
  }
  page = constrain(page, 0, pages - 1);
  panX = constrain(panX, 0, 320);
  panY = constrain(panY, 0, 200);
  uint16_t row[480];
  bool ok = true;
  for (int y = 0; y < 100; y++) {
    int stride = zoom == 1 ? 3 : 1;
    long offset = 4 + page * 288000 +
                  960 * (y * stride + (zoom == 1 ? 0 : panY)) +
                  (zoom == 1 ? 0 : panX * 2);
    if (fseek(f, offset, SEEK_SET) ||
        fread(row, 2, 160 * stride, f) != 160 * stride) {
      ok = false;
      break;
    }
    for (int x = 0; x < 160; x++)
      pixels[y * 160 + x] = row[x * stride];
  }
  fclose(f);
  return ok;
}
